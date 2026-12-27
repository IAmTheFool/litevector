#pragma once
#include <algorithm>
#include <optional>
#include <random>
#include <vector>
#include "core/document/path_geometry.hpp"
#include "core/geometry/boolean/operand.hpp"

// Judges the result of a boolean operation against its inputs, without using the
// engine: at random points, "inside the result" must equal the operation applied
// to "inside A" and "inside B". Points near an input edge are not judged, so an
// error thinner than the margin goes unseen.
namespace oracle
{
struct Verdict
{
    int sampled = 0;
    int wrong = 0;
    bool ok() const { return sampled > 0 && wrong == 0; }
};

using Polygons = std::vector<std::vector<Point>>;

inline Polygons polygons(const std::vector<Path>& paths, double tolerance)
{
    Polygons out;
    for (const Path& p : paths)
        out.push_back(flatten(p, tolerance));
    return out;
}

inline int winding(const Polygons& polys, Point p)
{
    int w = 0;
    for (const std::vector<Point>& pts : polys)
        for (std::size_t i = 0; i < pts.size(); ++i)
        {
            const Point a = pts[i], b = pts[(i + 1) % pts.size()];
            if ((a.y <= p.y) != (b.y <= p.y) && a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y) > p.x)
                w += b.y > a.y ? 1 : -1;
        }
    return w;
}

inline bool nearEdge(const Polygons& polys, Point p, double margin)
{
    for (const std::vector<Point>& pts : polys)
        for (std::size_t i = 0; i < pts.size(); ++i)
            if (bezier::distanceToSegment(p, pts[i], pts[(i + 1) % pts.size()]) < margin)
                return true;
    return false;
}

inline Verdict judge(const BooleanOperand& a, const BooleanOperand& b, BooleanOp op,
                     const std::vector<Path>& result, int samples = 500, unsigned seed = 1)
{
    std::optional<Bounds> box;
    for (const std::vector<Path>* set : {&a.paths, &b.paths, &result})
        for (const Path& p : *set)
            box = unitedBounds(box, pathBounds(p));
    Verdict verdict;
    if (!box)
        return verdict;
    const double extent = std::max(box->width(), box->height());
    const double tolerance = extent * 1e-4, margin = extent * 5e-3;
    const Polygons pa = polygons(a.paths, tolerance), pb = polygons(b.paths, tolerance),
                   pr = polygons(result, tolerance);
    const Bounds area = box->expanded(margin * 4);
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> x(area.x0, area.x1), y(area.y0, area.y1);
    // The attempts are capped: shapes made only of slivers leave nowhere to look.
    for (int i = 0; i < samples * 4 && verdict.sampled < samples; ++i)
    {
        const Point p{x(rng), y(rng)};
        if (nearEdge(pa, p, margin) || nearEdge(pb, p, margin))
            continue;
        ++verdict.sampled;
        const bool want = boolean::combine(op, boolean::filled(winding(pa, p), a.fillRule),
                                           boolean::filled(winding(pb, p), b.fillRule));
        if (want != (winding(pr, p) != 0))
            ++verdict.wrong;
    }
    return verdict;
}
} // namespace oracle
