#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>
#include "core/document/path_geometry.hpp"
#include "core/ops/cut_ops.hpp"

// Average, Split Into Grid and Clean Up.
namespace selops
{
enum class AverageAxis
{
    Horizontal, // onto one horizontal line
    Vertical,
    Both, // onto one point
};

// Moves the selected anchors to their mean place.
inline bool average(Drawing& d, const Selection& sel, AverageAxis axis)
{
    std::vector<Shape> changed;
    Point sum{};
    std::size_t count = 0;
    for (const Shape& s : d.shapes())
        for (const AnchorRef& a : sel.anchors())
            if (a.shape == s.id && a.subpath < s.subpaths.size() && a.index < s.subpaths[a.subpath].anchors.size())
                sum = sum + s.subpaths[a.subpath].anchors[a.index].pos, ++count;
    if (count < 2)
        return false;
    const Point mean = sum * (1.0 / static_cast<double>(count));
    for (const Shape& s : d.shapes())
    {
        Shape next = s;
        for (const AnchorRef& a : sel.anchors())
            if (a.shape == s.id && a.subpath < s.subpaths.size() && a.index < s.subpaths[a.subpath].anchors.size())
            {
                Point& p = next.subpaths[a.subpath].anchors[a.index].pos;
                if (axis != AverageAxis::Horizontal)
                    p.x = mean.x;
                if (axis != AverageAxis::Vertical)
                    p.y = mean.y;
            }
        if (!(next == s))
        {
            next.live.reset();
            changed.push_back(std::move(next));
        }
    }
    return !changed.empty() && d.modifyAndRemove(changed, {});
}

// Each selected shape becomes a grid of rectangles filling its bounds.
inline bool splitIntoGrid(Drawing& d, Selection& sel, int rows, int columns, double gutter)
{
    if (rows < 1 || columns < 1 || rows * columns < 2 || gutter < 0)
        return false;
    detail::Cuts cuts;
    for (const NodeId id : structure::editableShapes(d.document(), sel.shapeIds(d.document())))
    {
        const Shape& s = *d.find(id);
        const auto box = pathsBounds(s.subpaths);
        if (!detail::canCut(s) || !box)
            continue;
        const double w = (box->width() - gutter * (columns - 1)) / columns;
        const double h = (box->height() - gutter * (rows - 1)) / rows;
        if (w <= 0 || h <= 0)
            continue;
        std::vector<std::vector<Path>> cells;
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < columns; ++c)
            {
                const Point at{box->x0 + c * (w + gutter), box->y0 + r * (h + gutter)};
                cells.push_back({shape::rectPath(shape::makeBox(at, at + Point{w, h}, false, false))});
            }
        cuts.replace(s, std::move(cells));
    }
    return cuts.apply(d);
}

// Removes stray points and unpainted shapes. How many went.
inline std::size_t cleanUp(Drawing& d, Selection& sel)
{
    std::vector<NodeId> gone;
    for (const Shape& s : d.shapes())
    {
        const bool stray = std::all_of(s.subpaths.begin(), s.subpaths.end(), [](const Path& p) { return p.anchors.size() < 2; });
        const bool unpainted = !s.style.fill && !s.style.stroke;
        if (isSelectable(d.document(), s.id, 0) && !s.clipping && !s.text && (stray || unpainted))
            gone.push_back(s.id);
    }
    if (!gone.empty())
    {
        d.modifyAndRemove({}, gone);
        sel.prune(d.document());
    }
    return gone.size();
}
} // namespace selops
