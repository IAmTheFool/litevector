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
// Among these nodes, marks the shape `mask` (0: none) as a mask and unmarks every
// other shape. Nothing when that is how they are.
inline std::unique_ptr<Command> setClipping(const Document& doc, const std::vector<NodeId>& ids, NodeId mask)
{
    std::vector<ModifyShapesCommand::Change> changes;
    for (NodeId id : ids)
        if (const Shape* s = findShape(doc, id); s && s->clipping != (id == mask))
        {
            Shape after = *s;
            after.clipping = id == mask;
            changes.push_back({*s, std::move(after)});
        }
    if (changes.empty())
        return nullptr;
    return std::make_unique<ModifyShapesCommand>(std::move(changes));
}

// Releases the clipping masks of the groups among the nodes, and of any node
// that is itself a mask. The groups stay.
inline std::unique_ptr<Command> releaseClip(const Document& doc, const std::vector<NodeId>& ids)
{
    std::vector<NodeId> shapes;
    for (NodeId id : editableItems(doc, ids))
    {
        const Node& n = *findNode(doc, id);
        if (isShape(n.content))
            shapes.push_back(id);
        else
            shapes.insert(shapes.end(), n.children.begin(), n.children.end());
    }
    return setClipping(doc, shapes, 0);
}

// With `clip` the topmost item, which must then be a shape, becomes the group's
// mask; without it no shape put in the group stays one.
inline std::unique_ptr<Command> group(const Document& doc, const std::vector<NodeId>& ids, NodeId groupId, bool clip = false)
{
    const std::vector<NodeId> items = editableItems(doc, ids);
    if (items.size() < 2)
        return nullptr;
    const Node& top = *findNode(doc, items.back());
    if (clip && !isShape(top.content))
        return nullptr;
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
    if (auto marks = setClipping(doc, items, clip ? top.id : 0))
        parts.push_back(std::move(marks));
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
    std::vector<NodeId> freed;
    for (NodeId g : groups)
        freed.insert(freed.end(), findNode(doc, g)->children.begin(), findNode(doc, g)->children.end());
    if (auto marks = setClipping(doc, freed, 0))
        parts.push_back(std::move(marks));
    return std::make_unique<CompositeCommand>(std::move(parts));
}

// Applies `change(Group&)` to the groups among the nodes. Nothing when none changes.
template <class Change>
std::unique_ptr<Command> changeGroups(const Document& doc, const std::vector<NodeId>& ids, Change change)
{
    std::vector<GroupLookCommand::Change> changes;
    for (NodeId id : editableItems(doc, ids))
        if (const Group* g = std::get_if<Group>(&findNode(doc, id)->content))
        {
            Group after = *g;
            change(after);
            if (!(after == *g))
                changes.push_back({id, *g, after});
        }
    if (changes.empty())
        return nullptr;
    return std::make_unique<GroupLookCommand>(std::move(changes));
}

// Puts whole subtrees on top inside `parent` (a layer or group with room for
// them, else the first layer). Gives them ids and lists the top ones in
// `topIds`. Nothing when there are none.
inline std::unique_ptr<Command> insertOnTop(const Document& doc, std::vector<Subtree> trees, NodeId parent, NodeId& nextId,
                                            std::vector<NodeId>& topIds)
{
    int tallest = 0;
    for (Subtree& t : trees)
    {
        if (Shape* s = std::get_if<Shape>(&t.content))
            s->clipping = false; // a mask on its own is an ordinary shape again
        assignIds(t, nextId);
        topIds.push_back(t.id);
        tallest = std::max(tallest, subtreeHeight(t));
    }
    if (trees.empty())
        return nullptr;
    const Node* target = findNode(doc, parent);
    if (!target || !(isLayer(target->content) || isGroup(target->content)) || depthOf(doc, parent) + 1 + tallest > kMaxDepth)
        target = findNode(doc, firstLayer(doc));
    return std::make_unique<InsertNodesCommand>(target->id, target->children.size(), std::move(trees));
}

// insertOnTop, but before the child at `index` of `parent` (0: at the bottom).
inline std::unique_ptr<Command> insertAt(const Document& doc, std::vector<Subtree> trees, NodeId parent, std::size_t index,
                                         NodeId& nextId, std::vector<NodeId>& topIds)
{
    int tallest = 0;
    for (Subtree& t : trees)
    {
        if (Shape* s = std::get_if<Shape>(&t.content))
            s->clipping = false;
        assignIds(t, nextId);
        topIds.push_back(t.id);
        tallest = std::max(tallest, subtreeHeight(t));
    }
    const Node* target = findNode(doc, parent);
    if (trees.empty() || !target || depthOf(doc, parent) + 1 + tallest > kMaxDepth)
        return nullptr;
    return std::make_unique<InsertNodesCommand>(parent, std::min(index, target->children.size()), std::move(trees));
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
