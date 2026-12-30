#pragma once
#include <optional>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/affine.hpp"
#include "core/ops/selection_ops.hpp"

enum class Alignment
{
    Left,
    HCenter,
    Right,
    Top,
    VCenter,
    Bottom,
};

namespace alignops
{
// Moves every selected thing so its box lines up on one side or centre. A group is
// one thing: its shapes move together. With two or more things selected they line
// up with the box around all of them; a single one lines up with the page. One undo
// step. False when nothing moved.
inline bool align(Drawing& d, const Selection& sel, Alignment how, std::size_t artboard = 0)
{
    struct Unit
    {
        std::vector<Shape> shapes;
        Bounds box;
    };
    std::vector<Unit> units;
    for (const std::vector<NodeId>& ids : sel.units(d.document()))
    {
        Unit u;
        std::optional<Bounds> box;
        for (NodeId id : ids)
            if (const Shape* s = d.find(id))
            {
                u.shapes.push_back(*s);
                box = unitedBounds(box, pathsBounds(s->subpaths));
            }
        if (box)
        {
            u.box = *box;
            units.push_back(std::move(u));
        }
    }
    if (units.empty())
        return false;
    Bounds target = artboardBounds(d.document().artboards[artboardIndex(d.document(), artboard)]);
    if (units.size() > 1)
    {
        std::optional<Bounds> all;
        for (const Unit& u : units)
            all = unitedBounds(all, u.box);
        if (all)
            target = *all;
    }

    std::vector<Shape> changed;
    for (Unit& u : units)
    {
        const Bounds& b = u.box;
        Point delta{};
        switch (how)
        {
        case Alignment::Left: delta.x = target.x0 - b.x0; break;
        case Alignment::HCenter: delta.x = target.center().x - b.center().x; break;
        case Alignment::Right: delta.x = target.x1 - b.x1; break;
        case Alignment::Top: delta.y = target.y0 - b.y0; break;
        case Alignment::VCenter: delta.y = target.center().y - b.center().y; break;
        case Alignment::Bottom: delta.y = target.y1 - b.y1; break;
        }
        if (isZero(delta))
            continue;
        for (Shape& s : u.shapes)
        {
            transformShape(s, Affine::translation(delta));
            changed.push_back(std::move(s));
        }
    }
    d.replaceShapes(changed);
    return !changed.empty();
}
} // namespace alignops
