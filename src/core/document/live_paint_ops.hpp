#pragma once
#include <algorithm>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/live_paint_result.hpp"
#include "core/document/structure_ops.hpp"

// Make, paint, set the gap of and Expand Live Paint groups, as commands.
// Release is Ungroup.
namespace structure
{
inline bool isLivePaint(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    const Group* g = n ? std::get_if<Group>(&n->content) : nullptr;
    return g && g->live;
}

// Groups the items into a Live Paint group and numbers its shapes. Clipping masks,
// compounds and other Live Paint groups are refused.
inline std::unique_ptr<Command> makeLivePaint(const Document& doc, const std::vector<NodeId>& ids, NodeId groupId)
{
    const std::vector<NodeId> items = editableItems(doc, ids);
    std::vector<NodeId> shapes;
    bool ok = true;
    for (NodeId item : items)
    {
        auto check = [&](const Node& n)
        {
            if (const Group* g = std::get_if<Group>(&n.content))
                ok = ok && !g->live && !g->compound;
            if (const Shape* s = std::get_if<Shape>(&n.content))
            {
                ok = ok && !s->clipping;
                shapes.push_back(n.id);
            }
        };
        walkNodes(doc, item, check);
    }
    if (!ok || shapes.empty())
        return nullptr;
    // group() wants two items; one shape or group becomes the group's only member.
    std::unique_ptr<Command> grouped;
    if (items.size() >= 2)
        grouped = group(doc, items, groupId);
    else if (const Node& only = *findNode(doc, items.front()); depthOf(doc, only.id) + 1 + heightOf(doc, only.id) <= kMaxDepth)
    {
        std::vector<std::unique_ptr<Command>> parts;
        parts.push_back(std::make_unique<InsertNodesCommand>(only.parent, indexInParent(doc, only.id) + 1,
                                                             std::vector<Subtree>{Subtree{groupId, {}, Group{}, {}}}));
        parts.push_back(std::make_unique<MoveNodesCommand>(std::vector<MoveNodesCommand::Move>{{only.id, groupId, 0}}));
        grouped = std::make_unique<CompositeCommand>(std::move(parts));
    }
    if (!grouped)
        return nullptr;
    std::vector<std::unique_ptr<Command>> parts;
    parts.push_back(std::move(grouped));
    Group look;
    look.live = LivePaint{};
    parts.push_back(std::make_unique<GroupLookCommand>(std::vector<GroupLookCommand::Change>{{groupId, Group{}, look}}));
    std::uint32_t tag = 0;
    for (NodeId id : shapes)
    {
        const NodeInfo& before = findNode(doc, id)->info;
        NodeInfo after = before;
        after.paintTag = ++tag;
        parts.push_back(std::make_unique<SetNodeInfoCommand>(id, before, after));
    }
    return std::make_unique<CompositeCommand>(std::move(parts));
}

// Gives the region a color, or takes its color away (no paint). The other colors
// are kept, also those that match no region at the moment.
inline std::unique_ptr<Command> paintRegion(const Document& doc, NodeId group, std::size_t region,
                                            const std::optional<Paint>& paint, float width)
{
    const Node* n = findNode(doc, group);
    const LivePaintResult* live = n ? livePaintOf(doc, *n) : nullptr;
    if (!live || region >= live->regions.size() || !isEditable(doc, group))
        return nullptr;
    const LivePaintResult::Region& r = live->regions[region];
    const Group& before = std::get<Group>(n->content);
    Group after = before;
    if (!after.live)
        return nullptr;
    auto& colors = after.live->colors;
    if (r.color)
        colors.erase(colors.begin() + static_cast<std::ptrdiff_t>(*r.color));
    if (paint)
        colors.push_back({r.edge, r.sides, r.at, *paint, r.edge ? width : 0.0f});
    if (after == before)
        return nullptr;
    return std::make_unique<GroupLookCommand>(std::vector<GroupLookCommand::Change>{{group, before, after}});
}

inline std::unique_ptr<Command> setPaintGap(const Document& doc, const std::vector<NodeId>& ids, float gap)
{
    return changeGroups(doc, ids,
                        [gap](Group& g)
                        {
                            if (g.live)
                                g.live->gap = gap;
                        });
}

// Replaces each listed Live Paint group's contents by what it is painted as.
inline std::unique_ptr<Command> expandLivePaint(const Document& doc, const std::vector<NodeId>& ids, NodeId& next,
                                                std::vector<NodeId>& made)
{
    std::vector<std::unique_ptr<Command>> parts;
    const std::vector<NodeId> items = editableItems(doc, ids);
    for (auto it = items.rbegin(); it != items.rend(); ++it)
    {
        const Node& n = *findNode(doc, *it);
        const LivePaintResult* live = livePaintOf(doc, n);
        if (!live || live->shapes.empty() || depthOf(doc, n.id) + 1 > kMaxDepth)
            continue;
        Group plain = std::get<Group>(n.content);
        plain.live.reset();
        plain.liveCache.reset();
        Subtree tree{next++, n.info, plain, {}};
        for (Shape s : live->shapes)
        {
            s.id = next++;
            tree.children.push_back(Subtree{s.id, {}, std::move(s), {}});
        }
        made.push_back(tree.id);
        parts.push_back(std::make_unique<InsertNodesCommand>(n.parent, indexInParent(doc, n.id) + 1,
                                                             std::vector<Subtree>{std::move(tree)}));
        parts.push_back(std::make_unique<RemoveNodesCommand>(std::vector<NodeId>{*it}));
    }
    if (parts.empty())
        return nullptr;
    return std::make_unique<CompositeCommand>(std::move(parts));
}
} // namespace structure
