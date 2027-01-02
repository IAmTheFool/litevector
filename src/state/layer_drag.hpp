#pragma once
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>
#include "state/layer_arrange_commands.hpp"

// Where in the Layers list a drag would land.
struct LayerDropTarget
{
    NodeId id = 0;
    structure::DropWhere where = structure::DropWhere::Above;
    std::size_t row = 0;
};

// `at` is the pointer's place in the list, in rows from the top of the first one.
// A container takes a drop on its middle half; above and below that, beside it.
// Below an open row with something in it is into it, as it looks. Nothing outside
// the rows.
inline std::optional<LayerDropTarget> layerDropAt(const Document& doc, const std::vector<LayerRow>& rows, double at)
{
    using structure::DropWhere;
    if (!(at >= 0) || at >= static_cast<double>(rows.size()))
        return std::nullopt;
    const auto i = static_cast<std::size_t>(at);
    const LayerRow& r = rows[i];
    const double part = at - std::floor(at);
    DropWhere where = part < 0.5 ? DropWhere::Above : DropWhere::Below;
    if (r.container)
    {
        where = part < 0.25 ? DropWhere::Above : part > 0.75 ? DropWhere::Below : DropWhere::Into;
        const Node* n = findNode(doc, r.id);
        if (where == DropWhere::Below && r.open && n && !n->children.empty())
            where = DropWhere::Into;
    }
    return LayerDropTarget{r.id, where, i};
}

// A middle drop that a container cannot take (a layer on a group, say) goes
// beside it instead. Nothing when the rows cannot go there at all.
inline std::optional<LayerDropTarget> layerDropFor(const AppState& s, const std::vector<LayerRow>& rows,
                                                   const std::vector<NodeId>& ids, double at)
{
    auto t = layerDropAt(s.drawing.document(), rows, at);
    if (!t || layercmd::canDrop(s, ids, t->id, t->where))
        return t;
    if (t->where != structure::DropWhere::Into)
        return std::nullopt;
    t->where = at - std::floor(at) < 0.5 ? structure::DropWhere::Above : structure::DropWhere::Below;
    if (!layercmd::canDrop(s, ids, t->id, t->where))
        return std::nullopt;
    return t;
}
