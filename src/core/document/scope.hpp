#pragma once
#include <algorithm>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "core/document/document.hpp"

// What can be picked, and where (docs/document-model.md, section 5). Pure functions
// of a document: the selection, the tools and the clipboard all ask them, so the
// rules about groups, hiding and locking are written once.

// ---- visible, locked, editable ----
// Both are inherited: a node is shown only if it and every node above it is visible,
// and it can be edited only if none of them is locked.
inline bool isVisible(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    if (!n)
        return false;
    for (; n; n = findNode(doc, n->parent))
        if (!n->info.visible)
            return false;
    return true;
}
inline bool isLocked(const Document& doc, NodeId id)
{
    for (const Node* n = findNode(doc, id); n; n = findNode(doc, n->parent))
        if (n->info.locked)
            return true;
    return false;
}
// The shapes that are shown (not hidden, nor under a hidden node), in drawing
// order. Painting and export draw these; everything else uses allShapes.
inline std::vector<const Shape*> shownShapes(const Document& doc)
{
    std::vector<const Shape*> out;
    auto visit = [&](auto&& self, NodeId id) -> void
    {
        const Node* n = findNode(doc, id);
        if (!n || !n->info.visible)
            return;
        if (const Shape* s = std::get_if<Shape>(&n->content))
            out.push_back(s);
        for (NodeId c : n->children)
            self(self, c);
    };
    visit(visit, doc.root);
    return out;
}

// A node that exists, is shown and is not locked.
inline bool isEditable(const Document& doc, NodeId id) { return isVisible(doc, id) && !isLocked(doc, id); }

// Whether `id` lies below `ancestor` (a node is not below itself).
inline bool isBelow(const Document& doc, NodeId id, NodeId ancestor)
{
    const Node* n = findNode(doc, id);
    for (n = n ? findNode(doc, n->parent) : nullptr; n; n = findNode(doc, n->parent))
        if (n->id == ancestor)
            return true;
    return false;
}

// A shape the user can pick: it exists, can be edited, and lies inside the isolation
// root when there is one (0: no isolation, anywhere in the document).
inline bool isSelectable(const Document& doc, NodeId shape, NodeId isolationRoot = 0)
{
    if (!findShape(doc, shape) || !isEditable(doc, shape))
        return false;
    return isolationRoot == 0 || isBelow(doc, shape, isolationRoot);
}

// ---- what a click selects ----
// The node a click on `id` selects: climbing from it, the one whose parent is the
// scope. The scope is the isolation root when there is one (a click works on its
// direct children), otherwise the layer (a click works on the outermost group, or
// on a shape that is in no group). 0 when `id` is not a shape or group, or lies
// outside the isolation root.
inline NodeId selectionUnit(const Document& doc, NodeId id, NodeId isolationRoot = 0)
{
    const Node* n = findNode(doc, id);
    if (!n || isRoot(n->content) || isLayer(n->content))
        return 0;
    for (;;)
    {
        const Node* p = findNode(doc, n->parent);
        if (!p)
            return 0;
        if (isolationRoot == 0 ? isLayer(p->content) : p->id == isolationRoot)
            return n->id;
        n = p;
    }
}

// ---- sets of nodes ----
// The nodes `ids` stand for, in drawing order: the shapes and groups among them that
// exist, and none that lies below another of them (a group already holds it). The
// selection may hold such overlaps for a moment (a Shift-click across scopes); this
// is how everything that acts on it sees it.
inline std::vector<NodeId> orderedItems(const Document& doc, const std::vector<NodeId>& ids)
{
    const std::unordered_set<NodeId> wanted(ids.begin(), ids.end());
    std::vector<NodeId> out;
    auto visit = [&](auto&& self, NodeId id) -> void
    {
        const Node* n = findNode(doc, id);
        if (!n)
            return;
        if (wanted.contains(id) && (isShape(n->content) || isGroup(n->content)))
        {
            out.push_back(id);
            return;
        }
        for (NodeId c : n->children)
            self(self, c);
    };
    visit(visit, doc.root);
    return out;
}

// The shapes a node stands for that can be edited, in drawing order: the node itself
// when it is a shape, otherwise the shapes under it. Hidden and locked ones are left
// out, so a group with a locked member can still be moved: the member stays.
inline std::vector<NodeId> editableShapesUnder(const Document& doc, NodeId id)
{
    std::vector<NodeId> out;
    auto collect = [&](const Node& n)
    {
        if (isShape(n.content) && isEditable(doc, n.id))
            out.push_back(n.id);
    };
    walkNodes(doc, id, collect);
    return out;
}

// A copy of the node and what is under it for the clipboard, without ids and without
// the shapes that cannot be edited (and the groups left empty by that). Nothing when
// no shape is left.
inline std::optional<Subtree> toEditableSubtree(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    if (!n)
        return std::nullopt;
    if (isShape(n->content))
        return isEditable(doc, id) ? std::optional<Subtree>(toSubtree(doc, id, false)) : std::nullopt;
    Subtree t;
    t.info = n->info;
    t.content = n->content;
    for (NodeId c : n->children)
        if (auto child = toEditableSubtree(doc, c))
            t.children.push_back(std::move(*child));
    if (t.children.empty())
        return std::nullopt;
    return t;
}

// The groups that would be left with no children once `leaving` (shapes and groups)
// have been taken out of them: the outermost of each chain, in drawing order.
// Whoever moves nodes out of their groups removes these too (a group is never
// empty). `receiving` is a group that something is put into at the same time, so it
// is not empty after all. Layers may be empty and are never listed.
inline std::vector<NodeId> emptiedGroups(const Document& doc, const std::vector<NodeId>& leaving, NodeId receiving = 0)
{
    const std::unordered_set<NodeId> gone(leaving.begin(), leaving.end());
    std::unordered_map<NodeId, bool> memo;
    // Holds nothing once `leaving` is out (or is itself leaving).
    auto empty = [&](auto&& self, NodeId id) -> bool
    {
        const Node* n = findNode(doc, id);
        if (!n || gone.contains(id))
            return true;
        if (isShape(n->content) || id == receiving)
            return false;
        if (const auto it = memo.find(id); it != memo.end())
            return it->second;
        bool all = true;
        for (NodeId c : n->children)
            all = self(self, c) && all;
        return memo[id] = all;
    };
    std::vector<NodeId> out;
    auto collect = [&](auto&& self, NodeId id) -> void
    {
        const Node* n = findNode(doc, id);
        if (!n || gone.contains(id))
            return;
        if (isGroup(n->content) && empty(empty, id))
        {
            out.push_back(id);
            return;
        }
        for (NodeId c : n->children)
            self(self, c);
    };
    collect(collect, doc.root);
    return out;
}
