#pragma once
#include <algorithm>
#include <cstddef>
#include "core/document/path.hpp"

// Handles for a curve through given points (the Curvature tool). Only the
// positions and the smooth flags are read; every handle is recomputed.
// A smooth point's tangent is that of the circle through it and its two
// neighbours, and the handle lengths draw a circular arc when both ends agree,
// so four points on a circle give the usual circle. A corner, or the end of an
// open path, mirrors the tangent of the other end of the segment.
namespace curvature
{
inline Path fit(Path path)
{
    const std::size_t n = path.anchors.size();
    for (Anchor& a : path.anchors)
        a.in = a.out = Point{};
    if (n < 3)
        return path;
    const auto unit = [](Point v) {
        const double len = length(v);
        return len > 1e-9 ? v * (1.0 / len) : Point{};
    };
    // The unit tangent at a point that has one, otherwise zero.
    const auto tangent = [&](std::size_t i) {
        if (!path.anchors[i].smooth || (!path.closed && (i == 0 || i + 1 == n)))
            return Point{};
        const Point a = path.anchors[i].pos - path.anchors[(i + n - 1) % n].pos;
        const Point b = path.anchors[(i + 1) % n].pos - path.anchors[i].pos;
        const double la = length(a), lb = length(b);
        if (la < 1e-9 || lb < 1e-9)
            return unit(la < lb ? b : a);
        const Point t = unit(a * (1.0 / (la * la)) + b * (1.0 / (lb * lb)));
        return isZero(t) ? unit(Point{-a.y, a.x}) : t; // the path turns straight back
    };
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
    {
        const std::size_t j = (i + 1) % n;
        const Point chord = path.anchors[j].pos - path.anchors[i].pos;
        const Point u = unit(chord);
        Point t0 = tangent(i), t1 = tangent(j);
        if (isZero(u) || (isZero(t0) && isZero(t1)))
            continue; // a straight segment
        const auto mirrored = [&](Point t) { return u * (2.0 * (t.x * u.x + t.y * u.y)) - t; };
        if (isZero(t0))
            t0 = mirrored(t1);
        if (isZero(t1))
            t1 = mirrored(t0);
        const auto reach = [&](Point t) {
            const double cosine = std::max(0.0, t.x * u.x + t.y * u.y);
            return 2.0 * length(chord) / (3.0 * (1.0 + cosine));
        };
        path.anchors[i].out = t0 * reach(t0);
        path.anchors[j].in = t1 * -reach(t1);
    }
    return path;
}
} // namespace curvature
