#pragma once
#include <cstddef>
#include <optional>
#include <vector>
#include "core/geometry/redraw.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/pen_commit.hpp"

// A Pencil stroke on a selected path changes that path:
//   both ends along one path         redraws the stretch between them
//   from an end of an open path      extends it
//   from an end to an end            connects the two paths, or closes one
struct PencilReach
{
    double reach, tolerance, span; // document units
};

namespace penciledit
{
inline std::optional<PathEnd> endNear(ToolContext& ctx, Point p, double reach)
{
    const auto& shapes = ctx.drawing.shapes();
    for (std::size_t i = shapes.size(); i-- > 0;)
        if (ctx.selection.has(shapes[i].id) && ctx.pickable(shapes[i].id))
            for (std::size_t sp = 0; sp < shapes[i].subpaths.size(); ++sp)
                for (const bool atEnd : {true, false})
                {
                    const PathEnd end{shapes[i].id, sp, atEnd};
                    const Path* path = openPath(ctx.drawing, end);
                    if (path && distance(endPoint(*path, end), p) <= reach)
                        return end;
                }
    return std::nullopt;
}

inline bool redrawStretch(ToolContext& ctx, const std::vector<Point>& stroke, const PencilReach& r)
{
    const auto& shapes = ctx.drawing.shapes();
    for (std::size_t i = shapes.size(); i-- > 0;)
    {
        if (!ctx.selection.has(shapes[i].id) || !ctx.pickable(shapes[i].id))
            continue;
        const auto from = nearestSegment(shapes[i], stroke.front(), r.reach);
        const auto to = nearestSegment(shapes[i], stroke.back(), r.reach);
        if (!from || !to || from->subpath != to->subpath)
            continue;
        Shape s = shapes[i];
        Path& path = s.subpaths[from->subpath];
        double a = static_cast<double>(from->segment) + from->t, b = static_cast<double>(to->segment) + to->t;
        std::vector<Point> drawn = stroke;
        if (path.closed) // replace whichever way round is shorter
        {
            const auto measure = [&](double x, double y) {
                const auto pts = redraw::sample(path, x, y);
                double sum = 0;
                for (std::size_t k = 1; k < pts.size(); ++k)
                    sum += distance(pts[k - 1], pts[k]);
                return sum;
            };
            if (measure(a, b) > measure(b, a))
            {
                std::swap(a, b);
                std::reverse(drawn.begin(), drawn.end());
            }
        }
        auto next = redraw::replaceStretch(path, a, b, std::move(drawn), r.tolerance, r.span);
        if (!next)
            continue;
        path = std::move(*next);
        s.live.reset();
        ctx.drawing.replaceShapes({s});
        return true;
    }
    return false;
}
} // namespace penciledit

// False: the stroke edits nothing, and becomes a new path.
inline bool pencilEdit(ToolContext& ctx, std::vector<Point> stroke, const PencilReach& r)
{
    selops::expandToShapes(ctx.drawing, ctx.selection);
    const auto start = penciledit::endNear(ctx, stroke.front(), r.reach);
    const auto stop = penciledit::endNear(ctx, stroke.back(), r.reach);
    const bool sameEnd = start && stop && start->shape == stop->shape && start->subpath == stop->subpath;
    // A stroke from one end of a path to somewhere along it redraws; only one
    // that leaves the path extends it.
    const bool joins = stop && !(sameEnd && start->atEnd == stop->atEnd);
    if (!joins && penciledit::redrawStretch(ctx, stroke, r))
        return true;
    if (!start)
        return false;

    const Path source = *openPath(ctx.drawing, *start);
    const Path oriented = start->atEnd ? source : pathops::reversed(source);
    stroke.front() = oriented.anchors.back().pos;
    std::optional<pencommit::Source> into;
    if (joins)
    {
        const Path& other = *openPath(ctx.drawing, *stop);
        stroke.back() = endPoint(other, *stop);
        if (!sameEnd)
            into = pencommit::Source{*stop, other};
    }
    const Path added = curvefit::fit(stroke, r.tolerance, r.span);
    if (added.anchors.size() < 2)
        return false;
    Path grown = pathops::append(oriented, added);
    if (into)
        grown = pathops::append(grown, into->end.atEnd ? pathops::reversed(into->path) : into->path);
    else if (joins)
        grown = pathops::close(grown);
    pencommit::finishContinued(ctx, grown, pencommit::Source{*start, source}, into);
    return true;
}
