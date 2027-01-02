#pragma once
#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "core/document/layer_ops.hpp"

// Moving rows of the Layers panel to another place in the tree: drag and drop,
// Merge Down, Flatten and Release to Layers. In the same form as structure_ops.hpp:
// the command that does it as ONE step, or nothing when it cannot be done or
// would change nothing.
namespace structure
{
// Where a dragged row lands, as the panel sees it: above a row means later in the
// drawing order, into a container means on top of what it holds.
enum class DropWhere
{
    Above,
    Into,
    Below,
};

// Moves the layer, or the groups and shapes, next to or into `target`. All or
// nothing: every node must be allowed in the new place (canContain, kMaxDepth),
// and that place must be shown and unlocked. A group left empty goes; a mask
// that leaves its group becomes an ordinary shape.
inline std::unique_ptr<Command> drop(const Document& doc, const std::vector<NodeId>& ids, NodeId target, DropWhere where)
{
    const Node* at = findNode(doc, target);
    if (!at || isRoot(at->content) || ids.empty())
        return nullptr;
    const Node* single = findNode(doc, ids.front());
    std::vector<NodeId> movers;
    if (ids.size() == 1 && single && isLayer(single->content))
        movers = isEditable(doc, single->id) ? ids : std::vector<NodeId>{};
    else
        movers = editableItems(doc, ids);
    const NodeId parent = where == DropWhere::Into ? target : at->parent;
    const Node* to = findNode(doc, parent);
    if (movers.empty() || !to || (!isRoot(to->content) && !isEditable(doc, parent)))
        return nullptr;
    for (NodeId id : movers)
        if (id == target || id == parent || isBelow(doc, parent, id) ||
            !canContain(to->content, findNode(doc, id)->content) ||
            depthOf(doc, parent) + 1 + heightOf(doc, id) > kMaxDepth)
            return nullptr;

    // Play the moves on a copy of the new parent's children to get each index.
    std::vector<NodeId> order = to->children;
    std::vector<MoveNodesCommand::Move> moves;
    std::vector<NodeId> leaving; // those that get another parent
    for (std::size_t i = 0; i < movers.size(); ++i)
    {
        std::erase(order, movers[i]);
        std::size_t index = order.size();
        if (i > 0)
            index = static_cast<std::size_t>(std::find(order.begin(), order.end(), movers[i - 1]) - order.begin()) + 1;
        else if (where != DropWhere::Into)
            index = static_cast<std::size_t>(std::find(order.begin(), order.end(), target) - order.begin()) +
                    (where == DropWhere::Above ? 1u : 0u);
        order.insert(order.begin() + static_cast<std::ptrdiff_t>(index), movers[i]);
        moves.push_back({movers[i], parent, index});
        if (findNode(doc, movers[i])->parent != parent)
            leaving.push_back(movers[i]);
    }
    if (leaving.empty() && order == to->children)
        return nullptr;

    std::vector<std::unique_ptr<Command>> parts;
    parts.push_back(std::make_unique<MoveNodesCommand>(std::move(moves)));
    if (auto marks = setClipping(doc, leaving, 0))
        parts.push_back(std::move(marks));
    if (std::vector<NodeId> empty = emptiedGroups(doc, leaving, isGroup(to->content) ? parent : 0); !empty.empty())
        parts.push_back(std::make_unique<RemoveNodesCommand>(std::move(empty)));
    return std::make_unique<CompositeCommand>(std::move(parts));
}

// The layer Merge Down puts `id` into: the next layer below it among its
// siblings, if both can be edited. 0 when there is none.
inline NodeId mergeTarget(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    if (!n || !isLayer(n->content) || !isEditable(doc, id))
        return 0;
    const std::vector<NodeId>& siblings = findNode(doc, n->parent)->children;
    for (std::size_t i = indexInParent(doc, id); i-- > 0;)
        if (isLayer(findNode(doc, siblings[i])->content))
            return isEditable(doc, siblings[i]) ? siblings[i] : 0;
    return 0;
}

// Puts what the layer `id` holds on top of the layer below it and removes `id`.
// What is hidden or locked inside keeps that state.
inline std::unique_ptr<Command> mergeDown(const Document& doc, NodeId id)
{
    const NodeId into = mergeTarget(doc, id);
    if (into == 0)
        return nullptr;
    const std::size_t top = findNode(doc, into)->children.size();
    std::vector<MoveNodesCommand::Move> moves;
    for (std::size_t i = 0; i < findNode(doc, id)->children.size(); ++i)
        moves.push_back({findNode(doc, id)->children[i], into, top + i});
    std::vector<std::unique_ptr<Command>> parts;
    parts.push_back(std::make_unique<MoveNodesCommand>(std::move(moves)));
    parts.push_back(std::make_unique<RemoveNodesCommand>(std::vector<NodeId>{id}));
    return std::make_unique<CompositeCommand>(std::move(parts));
}

// Brings the objects of every top-level layer that can be edited into `into` (one
// of them), in drawing order, and removes the other layers and the sublayers
// thereby emptied. Hidden and locked layers (templates too) are not touched: a
// hidden or locked top-level layer stays, such a sublayer moves along as it is.
inline std::unique_ptr<Command> flatten(const Document& doc, NodeId into)
{
    const Node* target = findNode(doc, into);
    if (!target || !isLayer(target->content) || target->parent != doc.root || !isEditable(doc, into))
        return nullptr;
    std::vector<NodeId> content, gone;
    auto gather = [&](auto&& self, NodeId layer) -> void
    {
        for (NodeId c : findNode(doc, layer)->children)
        {
            const Node& n = *findNode(doc, c);
            if (!isLayer(n.content) || !n.info.visible || n.info.locked)
            {
                content.push_back(c);
                continue;
            }
            self(self, c);
            if (layer == into) // deeper ones go with the layer that holds them
                gone.push_back(c);
        }
    };
    for (NodeId top : findNode(doc, doc.root)->children)
        if (isEditable(doc, top))
        {
            gather(gather, top);
            if (top != into)
                gone.push_back(top);
        }
    if (gone.empty())
        return nullptr;
    std::vector<MoveNodesCommand::Move> moves;
    for (std::size_t i = 0; i < content.size(); ++i)
        moves.push_back({content[i], into, i});
    std::vector<std::unique_ptr<Command>> parts;
    parts.push_back(std::make_unique<MoveNodesCommand>(std::move(moves)));
    parts.push_back(std::make_unique<RemoveNodesCommand>(std::move(gone)));
    return std::make_unique<CompositeCommand>(std::move(parts));
}

// Puts each group and shape directly in the layer `id` into a new sublayer of its
// own, at the same place in the drawing order. Nothing when there are fewer than
// one, the layer cannot be edited, or the tree would get too deep.
inline std::unique_ptr<Command> releaseToLayers(const Document& doc, NodeId id, NodeId& nextId)
{
    const Node* layer = findNode(doc, id);
    if (!layer || !isLayer(layer->content) || !isEditable(doc, id))
        return nullptr;
    const int first = std::stoi(nextLayerName(doc).substr(6));
    Layer look;
    look.color = layerColorOf(doc, id);
    std::vector<std::unique_ptr<Command>> parts;
    int made = 0;
    for (std::size_t i = 0; i < layer->children.size(); ++i)
    {
        const NodeId child = layer->children[i];
        if (isLayer(findNode(doc, child)->content))
            continue;
        if (depthOf(doc, id) + 2 + heightOf(doc, child) > kMaxDepth)
            return nullptr;
        // The sublayer goes in at the child's place and takes it: the count is as before.
        const NodeId sub = nextId++;
        const NodeInfo info{"Layer " + std::to_string(first + made++)};
        parts.push_back(std::make_unique<InsertNodesCommand>(id, i, std::vector<Subtree>{Subtree{sub, info, look, {}}}));
        parts.push_back(std::make_unique<MoveNodesCommand>(std::vector<MoveNodesCommand::Move>{{child, sub, 0}}));
    }
    if (parts.empty())
        return nullptr;
    return std::make_unique<CompositeCommand>(std::move(parts));
}
} // namespace structure
