#pragma once
#include <algorithm>
#include <memory>
#include <unordered_set>
#include <vector>
#include "core/document/drawing_types.hpp"
#include "core/document/scope.hpp"
#include "core/document/structure_commands.hpp"

// What the structural edits do to a document, as the command that does it (or
// nothing, when there is nothing to do). Pure: the Drawing only has to run the
// command. They take node ids, shapes or groups: a group in the list is one thing
// that moves, groups and arranges as a whole, wherever its shapes are. Ids that are
// not in the document, are hidden or locked, or lie inside another listed node are
// ignored (see orderedItems).
namespace structure
{
// The things these ids stand for that can be edited, in drawing order.
inline std::vector<NodeId> editableItems(const Document& doc, const std::vector<NodeId>& ids)
{
    std::vector<NodeId> out = orderedItems(doc, ids);
    std::erase_if(out, [&](NodeId id) { return !isEditable(doc, id); });
    return out;
}

// Takes the shapes out (those of a listed group too), and the groups left with none
// of their shapes.
inline std::unique_ptr<Command> remove(const Document& doc, const std::vector<NodeId>& ids)
{
    std::unordered_set<NodeId> chosen;
    for (NodeId item : orderedItems(doc, ids))
        for (NodeId shape : editableShapesUnder(doc, item))
            chosen.insert(shape);
    std::vector<NodeId> roots = coverRoots(doc, chosen);
    if (roots.empty())
        return nullptr;
    return std::make_unique<RemoveNodesCommand>(std::move(roots));
}

// Puts the nodes into one new group, `groupId`, placed just above the topmost of
// them, in its parent. Needs two or more, and a depth that stays within kMaxDepth.
// Groups that this empties (the members came out of them) go too.
inline std::unique_ptr<Command> group(const Document& doc, const std::vector<NodeId>& ids, NodeId groupId)
{
    const std::vector<NodeId> items = editableItems(doc, ids);
    if (items.size() < 2)
        return nullptr;
    const Node& top = *findNode(doc, items.back());
    int tallest = 0;
    for (NodeId r : items)
        tallest = std::max(tallest, heightOf(doc, r));
    if (depthOf(doc, top.parent) + 2 + tallest > kMaxDepth)
        return nullptr;
    std::vector<std::unique_ptr<Command>> parts;
    parts.push_back(std::make_unique<InsertNodesCommand>(
        top.parent, indexInParent(doc, top.id) + 1, std::vector<Subtree>{Subtree{groupId, {}, Group{}, {}}}));
    std::vector<MoveNodesCommand::Move> moves;
    for (std::size_t i = 0; i < items.size(); ++i)
        moves.push_back({items[i], groupId, i});
    parts.push_back(std::make_unique<MoveNodesCommand>(std::move(moves)));
    if (std::vector<NodeId> empty = emptiedGroups(doc, items, top.parent); !empty.empty())
        parts.push_back(std::make_unique<RemoveNodesCommand>(std::move(empty)));
    return std::make_unique<CompositeCommand>(std::move(parts));
}

// Dissolves the groups among the nodes: each group's children take its place in its
// parent, one level up. Does nothing for nodes that are not groups.
inline std::unique_ptr<Command> ungroup(const Document& doc, const std::vector<NodeId>& ids)
{
    std::vector<NodeId> groups;
    for (NodeId item : editableItems(doc, ids))
        if (isGroup(findNode(doc, item)->content))
            groups.push_back(item);
    if (groups.empty())
        return nullptr;
    // Top first: taking a group's children out does not move the groups below it.
    std::vector<MoveNodesCommand::Move> moves;
    for (auto it = groups.rbegin(); it != groups.rend(); ++it)
    {
        const Node& g = *findNode(doc, *it);
        const std::size_t at = indexInParent(doc, g.id);
        for (std::size_t i = 0; i < g.children.size(); ++i)
            moves.push_back({g.children[i], g.parent, at + i});
    }
    std::vector<std::unique_ptr<Command>> parts;
    parts.push_back(std::make_unique<MoveNodesCommand>(std::move(moves)));
    parts.push_back(std::make_unique<RemoveNodesCommand>(groups));
    return std::make_unique<CompositeCommand>(std::move(parts));
}

// Moves the nodes in the drawing order, among their siblings.
inline std::unique_ptr<Command> reorder(const Document& doc, const std::vector<NodeId>& ids, ZMove move)
{
    const std::vector<NodeId> items = editableItems(doc, ids);
    std::vector<NodeId> parents; // in order of first appearance
    for (NodeId r : items)
    {
        const NodeId p = findNode(doc, r)->parent;
        if (std::find(parents.begin(), parents.end(), p) == parents.end())
            parents.push_back(p);
    }
    std::vector<std::unique_ptr<Command>> parts;
    for (NodeId p : parents)
    {
        std::unordered_set<NodeId> chosen;
        for (NodeId r : items)
            if (findNode(doc, r)->parent == p)
                chosen.insert(r);
        const std::vector<NodeId>& before = findNode(doc, p)->children;
        std::vector<NodeId> after = arrangedOrder(before, chosen, move);
        if (after != before)
            parts.push_back(std::make_unique<ReorderChildrenCommand>(p, before, std::move(after)));
    }
    if (parts.empty())
        return nullptr;
    if (parts.size() == 1)
        return std::move(parts.front());
    return std::make_unique<CompositeCommand>(std::move(parts));
}
} // namespace structure
