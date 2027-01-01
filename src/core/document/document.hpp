#pragma once
#include <algorithm>
#include <cstddef>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "core/document/guide.hpp"
#include "core/document/node.hpp"
#include "core/document/saved_selection.hpp"
#include "core/document/swatches.hpp"

// The part of a document that edits change: the tree of layers, groups and shapes,
// and the artboards. A plain value, so a copy is a snapshot (undo needs none, but
// saving on another thread does). Rules for the tree are in docs/document-model.md;
// validateDocument() (document_check.hpp) checks them.
//
// The table has no order: never loop over `nodes` for anything that depends on
// order, walk the tree.
struct Document
{
    std::unordered_map<NodeId, Node> nodes;
    NodeId root = 0;
    std::vector<Artboard> artboards; // at least one
    std::vector<Guide> guides;       // see guide.hpp
    std::vector<Paint> swatches;     // see swatches.hpp
    std::vector<SavedSelection> savedSelections; // see saved_selection.hpp

    // The first artboard: the only one the app shows for now.
    int width() const { return artboards.empty() ? 0 : artboards.front().width; }
    int height() const { return artboards.empty() ? 0 : artboards.front().height; }

    friend bool operator==(const Document&, const Document&) = default;
};

// ---- finding ----
inline Node* findNode(Document& doc, NodeId id)
{
    const auto it = doc.nodes.find(id);
    return it == doc.nodes.end() ? nullptr : &it->second;
}
inline const Node* findNode(const Document& doc, NodeId id)
{
    const auto it = doc.nodes.find(id);
    return it == doc.nodes.end() ? nullptr : &it->second;
}
// The shape held by the node with this id, or null (also when it is not a shape).
inline Shape* findShape(Document& doc, NodeId id)
{
    Node* n = findNode(doc, id);
    return n ? std::get_if<Shape>(&n->content) : nullptr;
}
inline const Shape* findShape(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    return n ? std::get_if<Shape>(&n->content) : nullptr;
}
// The first layer, where new shapes go for now (0 for a broken document).
inline NodeId firstLayer(const Document& doc)
{
    const Node* r = findNode(doc, doc.root);
    return r && !r->children.empty() ? r->children.front() : 0;
}
// The nearest layer at or above the node (0 when there is none).
inline NodeId layerOf(const Document& doc, NodeId id)
{
    for (const Node* n = findNode(doc, id); n; n = findNode(doc, n->parent))
        if (isLayer(n->content))
            return n->id;
    return 0;
}
// The color of that layer: what its selected objects are outlined in.
inline Rgba8 layerColorOf(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, layerOf(doc, id));
    const Layer* layer = n ? std::get_if<Layer>(&n->content) : nullptr;
    return layer ? layer->color : kLayerColors[0];
}
// Where the node is among its parent's children (0 when it has none).
inline std::size_t indexInParent(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    const Node* p = n ? findNode(doc, n->parent) : nullptr;
    if (!p)
        return 0;
    return static_cast<std::size_t>(std::find(p->children.begin(), p->children.end(), id) - p->children.begin());
}
// Levels below the root: the root is 0, a layer 1.
inline int depthOf(const Document& doc, NodeId id)
{
    int depth = 0;
    for (const Node* n = findNode(doc, id); n && n->parent != 0 && depth <= kMaxDepth + 1; n = findNode(doc, n->parent))
        ++depth;
    return depth;
}
// Levels below the node: 0 for a shape, 1 for a group of shapes.
inline int heightOf(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    if (!n)
        return 0;
    int h = 0;
    for (NodeId c : n->children)
        h = std::max(h, 1 + heightOf(doc, c));
    return h;
}

// ---- walking: the one place the drawing order is written ----
// Calls f(const Node&) for the node and everything under it, depth first, children
// bottom to top: the drawing order (painting follows it, hit testing reverses it).
template <class F>
void walkNodes(const Document& doc, NodeId id, F& f)
{
    const Node* n = findNode(doc, id);
    if (!n)
        return;
    f(*n);
    for (NodeId c : n->children)
        walkNodes(doc, c, f);
}
// The shapes under a node (or the node itself, when it is one), in drawing order.
inline std::vector<const Shape*> shapesUnder(const Document& doc, NodeId id)
{
    std::vector<const Shape*> out;
    auto collect = [&](const Node& n)
    {
        if (const Shape* s = std::get_if<Shape>(&n.content))
            out.push_back(s);
    };
    walkNodes(doc, id, collect);
    return out;
}
inline std::vector<const Shape*> allShapes(const Document& doc) { return shapesUnder(doc, doc.root); }

// ---- subtrees in and out ----
// The node and everything under it as a value. With `keepIds` the ids stay (undo
// puts them back); without, they are 0 so that putting the copy in gives new ones.
inline Subtree toSubtree(const Document& doc, NodeId id, bool keepIds)
{
    Subtree t;
    const Node* n = findNode(doc, id);
    if (!n)
        return t;
    t.id = keepIds ? n->id : 0;
    t.info = n->info;
    t.content = n->content;
    if (!keepIds)
        if (Shape* s = std::get_if<Shape>(&t.content))
            s->id = 0;
    for (NodeId c : n->children)
        t.children.push_back(toSubtree(doc, c, keepIds));
    return t;
}

// Puts the subtree in under `parent`, at `index` among its children. Every id in
// the subtree must be non-zero and not in use; a shape's own id is set to match.
inline void attachSubtree(Document& doc, NodeId parent, std::size_t index, const Subtree& t)
{
    Node n;
    n.id = t.id;
    n.parent = parent;
    n.info = t.info;
    n.content = t.content;
    if (Shape* s = std::get_if<Shape>(&n.content))
        s->id = t.id;
    doc.nodes[t.id] = std::move(n);
    if (Node* p = findNode(doc, parent))
        p->children.insert(p->children.begin() + static_cast<std::ptrdiff_t>(std::min(index, p->children.size())), t.id);
    for (std::size_t i = 0; i < t.children.size(); ++i)
        attachSubtree(doc, t.id, i, t.children[i]);
}

// Takes the node and everything under it out of the document and returns it, with
// its ids, as a subtree.
inline Subtree detachSubtree(Document& doc, NodeId id)
{
    Subtree t = toSubtree(doc, id, true);
    std::vector<NodeId> gone;
    auto collect = [&](const Node& n) { gone.push_back(n.id); };
    walkNodes(doc, id, collect);
    if (const Node* n = findNode(doc, id))
        if (Node* p = findNode(doc, n->parent))
            std::erase(p->children, id);
    for (NodeId g : gone)
        doc.nodes.erase(g);
    return t;
}

// Moves a node under `toParent`, to `toIndex` among that parent's children as they
// are after the node has been taken out of its old place.
inline void moveNode(Document& doc, NodeId id, NodeId toParent, std::size_t toIndex)
{
    Node* n = findNode(doc, id);
    Node* to = findNode(doc, toParent);
    if (!n || !to)
        return;
    if (Node* from = findNode(doc, n->parent))
        std::erase(from->children, id);
    n->parent = toParent;
    to->children.insert(to->children.begin() + static_cast<std::ptrdiff_t>(std::min(toIndex, to->children.size())), id);
}

// ---- covering a set of shapes ----
// The nodes that stand for a set of chosen shapes: each is a chosen shape, or a
// group whose every shape is chosen, and none lies inside another. In drawing
// order. Deleting works on these, so a group whose last shapes go goes with them
// (a group is never empty) and a half-chosen group stays.
inline std::vector<NodeId> coverRoots(const Document& doc, const std::unordered_set<NodeId>& chosen)
{
    std::unordered_map<NodeId, bool> full; // for groups: every shape under it is chosen
    auto count = [&](auto&& self, NodeId id) -> std::pair<std::size_t, std::size_t> // (shapes, chosen)
    {
        const Node* n = findNode(doc, id);
        if (!n)
            return {0, 0};
        if (isShape(n->content))
            return {1, chosen.contains(id) ? 1u : 0u};
        std::pair<std::size_t, std::size_t> sum{0, 0};
        for (NodeId c : n->children)
        {
            const auto r = self(self, c);
            sum.first += r.first;
            sum.second += r.second;
        }
        full[id] = sum.first > 0 && sum.first == sum.second;
        return sum;
    };
    count(count, doc.root);
    std::vector<NodeId> out;
    auto pick = [&](auto&& self, NodeId id) -> void
    {
        const Node* n = findNode(doc, id);
        if (!n)
            return;
        if (isShape(n->content))
        {
            if (chosen.contains(id))
                out.push_back(id);
            return;
        }
        if (isGroup(n->content) && full[id])
        {
            out.push_back(id);
            return;
        }
        for (NodeId c : n->children)
            self(self, c);
    };
    pick(pick, doc.root);
    return out;
}

// A new document: a root, one empty layer and one artboard.
inline Document makeDocument(int width, int height, NodeId rootId = 1, NodeId layerId = 2)
{
    Document d;
    d.root = rootId;
    Node root;
    root.id = rootId;
    root.content = Root{};
    root.children = {layerId};
    Node layer;
    layer.id = layerId;
    layer.parent = rootId;
    layer.info.name = "Layer 1";
    layer.content = Layer{};
    d.nodes[rootId] = std::move(root);
    d.nodes[layerId] = std::move(layer);
    d.artboards.push_back(Artboard{"Artboard 1", 0, 0, width, height});
    return d;
}
