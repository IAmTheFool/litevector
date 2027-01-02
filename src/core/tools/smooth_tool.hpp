#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
#include "core/tools/pencil_tool.hpp"

// Drag along selected paths: the stretch dragged over is fitted again with a
// looser tolerance (the Pencil's Smoothness), in one undo step.
class SmoothTool final : public PencilTool
{
protected:
    void commit(ToolContext& ctx, const std::vector<Point>& stroke) override
    {
        selops::expandToShapes(ctx.drawing, ctx.selection);
        const double reach = kEditReach * unit(), tolerance = 2 * smoothness() * unit(), span = kDirectionSpan * unit();
        std::vector<Shape> changed;
        for (const Shape& shape : ctx.drawing.shapes())
        {
            if (!ctx.selection.has(shape.id) || !ctx.pickable(shape.id))
                continue;
            Shape s = shape;
            bool touched = false;
            for (Path& path : s.subpaths)
                touched = smooth(path, stroke, reach, tolerance, span) || touched;
            if (touched)
            {
                s.live.reset();
                changed.push_back(std::move(s));
            }
        }
        if (!changed.empty())
            ctx.drawing.replaceShapes(changed);
    }

private:
    static bool smooth(Path& path, const std::vector<Point>& stroke, double reach, double tolerance, double span)
    {
        const double count = static_cast<double>(path.segmentCount());
        std::vector<double> at;
        for (const Point p : stroke)
        {
            double best = reach, where = -1;
            for (std::size_t i = 0; i < path.segmentCount(); ++i)
                if (const auto near = bezier::nearest(path.segment(i), p); near.distance <= best)
                    best = near.distance, where = static_cast<double>(i) + near.t;
            if (where >= 0)
                at.push_back(where);
        }
        if (at.size() < 2)
            return false;
        std::sort(at.begin(), at.end());
        double from = at.front(), to = at.back();
        if (path.closed) // the stretch is what lies outside the widest gap
        {
            double gap = at.front() + count - at.back();
            for (std::size_t i = 1; i < at.size(); ++i)
                if (at[i] - at[i - 1] > gap)
                    gap = at[i] - at[i - 1], from = at[i], to = at[i - 1];
            if (gap < 0.1 * count) // all the way round
            {
                Path whole = curvefit::fit(redraw::sample(path, 0, count), tolerance, span, true);
                if (whole.anchors.size() < 3)
                    return false;
                path = std::move(whole);
                return true;
            }
        }
        if (std::abs(to - from) < 1e-3)
            return false;
        auto next = redraw::replaceStretch(path, from, to, redraw::sample(path, from, to), tolerance, span);
        if (!next)
            return false;
        path = std::move(*next);
        return true;
    }
};
