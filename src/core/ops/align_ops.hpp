#pragma once
#include <vector>
#include "core/document/drawing.hpp"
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
// Moves every selected shape so its box lines up on one side or centre. With
// two or more shapes selected they line up with the box around all of them; a
// single shape lines up with the page. One undo step. False when nothing moved.
inline bool align(Drawing& d, const Selection& sel, Alignment how)
{
    std::vector<Shape> shapes = selops::selectedShapes(d, sel);
    if (shapes.empty())
        return false;
    Bounds target{0, 0, static_cast<double>(d.width()), static_cast<double>(d.height())};
    if (shapes.size() > 1)
        if (const auto all = selops::selectionBounds(d, sel))
            target = *all;

    std::vector<Shape> changed;
    for (Shape& s : shapes)
    {
        const auto b = pathsBounds(s.subpaths);
        if (!b)
            continue;
        Point delta{};
        switch (how)
        {
        case Alignment::Left: delta.x = target.x0 - b->x0; break;
        case Alignment::HCenter: delta.x = target.center().x - b->center().x; break;
        case Alignment::Right: delta.x = target.x1 - b->x1; break;
        case Alignment::Top: delta.y = target.y0 - b->y0; break;
        case Alignment::VCenter: delta.y = target.center().y - b->center().y; break;
        case Alignment::Bottom: delta.y = target.y1 - b->y1; break;
        }
        if (isZero(delta))
            continue;
        s.subpaths = transformed(s.subpaths, Affine::translation(delta));
        changed.push_back(std::move(s));
    }
    d.replaceShapes(changed);
    return !changed.empty();
}
} // namespace alignops
