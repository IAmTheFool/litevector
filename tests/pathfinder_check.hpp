#pragma once
#include <random>
#include <string>
#include <vector>
#include "boolean_oracle.hpp"
#include "core/ops/pathfinder_ops.hpp"

// Judges a Pathfinder operation on filled shapes against its inputs, at sample
// points, without using the engine. Shared by the tests and the stress run.
namespace pathcheck
{
inline std::vector<Shape> inOrder(const Drawing& d)
{
    return {d.shapes().begin(), d.shapes().end()};
}

// Every shape gets its own fill, so a result says which input it came from.
inline Shape painted(std::vector<Path> paths, int n)
{
    Shape s;
    s.subpaths = std::move(paths);
    s.style.fill = Paint{Rgba8{static_cast<std::uint8_t>(40 * n), 100, 100, 255}};
    return s;
}

// What is wrong with one operation on these shapes (bottom to top); empty when
// nothing is. A refusal by the engine is reported too.
inline std::string judge(const std::vector<Shape>& inputs, PathfinderOp op, int samples = 200)
{
    Drawing d;
    Selection sel;
    sel.set(d.addShapes(inputs));
    const selops::CombineOutcome outcome = selops::pathfind(d, sel, op);
    if (outcome == selops::CombineOutcome::Failed)
        return "failed";
    const std::vector<Shape> results =
        outcome == selops::CombineOutcome::Done ? inOrder(d) : std::vector<Shape>{};

    std::optional<Bounds> box;
    for (const Shape& s : inputs)
        for (const Path& p : s.subpaths)
            box = unitedBounds(box, pathBounds(p));
    if (!box)
        return "no bounds";
    const double extent = std::max(box->width(), box->height());
    const double tolerance = extent * 1e-4, margin = extent * 5e-3;
    std::vector<oracle::Polygons> in, out;
    for (const Shape& s : inputs)
        in.push_back(oracle::polygons(s.subpaths, tolerance));
    for (const Shape& s : results)
        out.push_back(oracle::polygons(s.subpaths, tolerance));

    std::mt19937 rng(1);
    if (op == PathfinderOp::Outline)
    {
        if (outcome != selops::CombineOutcome::Done)
            return "no outline";
        // Every point of an input outline lies on a result, and the other way round.
        const auto covered = [&](const std::vector<Shape>& of, const std::vector<Shape>& by)
        {
            for (const Shape& s : of)
                for (const Path& path : s.subpaths)
                    for (std::size_t i = 0; i < path.segmentCount(); ++i)
                        for (const double t : {0.21, 0.5, 0.83})
                        {
                            const Point p = path.segment(i).at(t);
                            bool near = false;
                            for (const Shape& other : by)
                                for (const Path& q : other.subpaths)
                                {
                                    const std::vector<Point> pts = flatten(q, tolerance);
                                    for (std::size_t k = 0; k + 1 < pts.size(); ++k)
                                        near = near || bezier::distanceToSegment(p, pts[k], pts[k + 1]) < margin;
                                }
                            if (!near)
                                return false;
                        }
            return true;
        };
        if (!covered(inputs, results))
            return "an outline is missing";
        return covered(results, inputs) ? "" : "a line that was not there";
    }

    const Bounds area = box->expanded(margin * 4);
    std::uniform_real_distribution<double> x(area.x0, area.x1), y(area.y0, area.y1);
    int judged = 0;
    for (int n = 0; n < samples * 4 && judged < samples; ++n)
    {
        const Point p{x(rng), y(rng)};
        bool edge = false;
        for (const oracle::Polygons& polys : in)
            edge = edge || oracle::nearEdge(polys, p, margin);
        if (edge)
            continue;
        ++judged;
        const std::size_t top = inputs.size() - 1;
        int topmost = -1, below = -1; // the topmost input here, and the topmost under the top one
        for (std::size_t i = 0; i < inputs.size(); ++i)
            if (boolean::filled(oracle::winding(in[i], p), inputs[i].fillRule))
            {
                topmost = static_cast<int>(i);
                if (i != top)
                    below = topmost;
            }
        int want = topmost;
        if (op == PathfinderOp::Crop)
            want = topmost == static_cast<int>(top) ? below : -1;
        if (op == PathfinderOp::MinusBack)
            want = topmost == static_cast<int>(top) && below < 0 ? topmost : -1;
        int covering = 0;
        const Shape* found = nullptr;
        for (std::size_t i = 0; i < results.size(); ++i)
            if (oracle::winding(out[i], p) != 0)
            {
                ++covering;
                found = &results[i];
            }
        // Refused because nothing would be left: then nothing may be wanted.
        if (covering != (want < 0 ? 0 : 1))
            return "wrong number of shapes at a point";
        if (found && found->style.fill != inputs[static_cast<std::size_t>(want)].style.fill)
            return "wrong look at a point";
    }
    return {};
}
} // namespace pathcheck
