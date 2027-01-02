#pragma once
#include <memory>
#include <utility>
#include <vector>
#include "core/document/compound_shape.hpp"
#include "core/document/structure_ops.hpp"

// Make, change and Expand compound shapes. Like structure_ops.hpp these give the
// command that does it, or nothing when there is nothing to do. Release is
// Ungroup.
namespace structure
{
inline bool isCompoundGroup(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    const Group* g = n ? std::get_if<Group>(&n->content) : nullptr;
    return g && g->compound;
}

// Groups two or more items into a compound in which every member has `op`.
// Refused for clipping masks and for open paths, which have no inside.
inline std::unique_ptr<Command> makeCompoundShape(const Document& doc, const std::vector<NodeId>& ids, NodeId groupId,
                                                  BooleanOp op)
{
    const std::vector<NodeId> items = editableItems(doc, ids);
    for (NodeId item : items)
        for (const Shape* s : shapesUnder(doc, item))
        {
            if (s->clipping)
                return nullptr;
            for (const Path& p : s->subpaths)
                if (!p.closed && !s->text)
                    return nullptr;
        }
    auto grouped = group(doc, items, groupId);
    if (!grouped)
        return nullptr;
    std::vector<std::unique_ptr<Command>> parts;
    parts.push_back(std::move(grouped));
    parts.push_back(std::make_unique<GroupLookCommand>(
        std::vector<GroupLookCommand::Change>{{groupId, Group{}, Group{1.0f, BlendMode::Normal, true, {}}}}));
    for (NodeId item : items)
    {
        const NodeInfo& before = findNode(doc, item)->info;
        NodeInfo after = before;
        after.op = op;
        parts.push_back(std::make_unique<SetNodeInfoCommand>(item, before, after));
    }
    return std::make_unique<CompositeCommand>(std::move(parts));
}

// The members whose operation a choice from the menu changes: all of a listed
// compound's, and listed nodes that are members themselves.
inline std::vector<NodeId> compoundMembers(const Document& doc, const std::vector<NodeId>& ids)
{
    std::vector<NodeId> out;
    for (NodeId item : editableItems(doc, ids))
    {
        const Node& n = *findNode(doc, item);
        if (isCompoundGroup(doc, item))
            out.insert(out.end(), n.children.begin(), n.children.end());
        else if (isCompoundGroup(doc, n.parent))
            out.push_back(item);
        else
            return {}; // something else is selected too
    }
    return out;
}

inline std::unique_ptr<Command> setCompoundOp(const Document& doc, const std::vector<NodeId>& ids, BooleanOp op)
{
    std::vector<std::unique_ptr<Command>> parts;
    for (NodeId id : compoundMembers(doc, ids))
    {
        const NodeInfo& before = findNode(doc, id)->info;
        if (before.op == op)
            continue;
        NodeInfo after = before;
        after.op = op;
        parts.push_back(std::make_unique<SetNodeInfoCommand>(id, before, after));
    }
    if (parts.empty())
        return nullptr;
    return std::make_unique<CompositeCommand>(std::move(parts));
}

// Replaces each listed compound by its result, as a plain shape in its place.
// An empty result, or one the engine cannot build, is left alone. `made` lists
// the new shapes.
inline std::unique_ptr<Command> expandCompounds(const Document& doc, const std::vector<NodeId>& ids, NodeId& next,
                                                std::vector<NodeId>& made)
{
    std::vector<std::unique_ptr<Command>> parts;
    std::vector<NodeId> items = editableItems(doc, ids);
    // Top first, so that the places below stay where they are.
    for (auto it = items.rbegin(); it != items.rend(); ++it)
    {
        const Node& n = *findNode(doc, *it);
        const Shape* result = compoundShapeOf(doc, n);
        if (!result || result->subpaths.empty())
            continue;
        const Group& g = std::get<Group>(n.content);
        Shape shape = *result;
        shape.id = next++;
        shape.style.opacity = std::max(shape.style.opacity * g.opacity, kMinOpacity);
        if (g.blend != BlendMode::Normal)
            shape.style.blend = g.blend;
        NodeInfo info = n.info;
        made.push_back(shape.id);
        parts.push_back(std::make_unique<InsertNodesCommand>(
            n.parent, indexInParent(doc, n.id) + 1, std::vector<Subtree>{Subtree{shape.id, info, std::move(shape), {}}}));
        parts.push_back(std::make_unique<RemoveNodesCommand>(std::vector<NodeId>{*it}));
    }
    if (parts.empty())
        return nullptr;
    return std::make_unique<CompositeCommand>(std::move(parts));
}
} // namespace structure
