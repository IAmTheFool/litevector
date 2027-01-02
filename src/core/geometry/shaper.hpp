#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>
#include "core/document/live_shape.hpp"
#include "core/geometry/bezier.hpp"
#include "core/geometry/shape_geometry.hpp"

// Which primitive a freehand sketch stands for: a line, a triangle, or a
// rectangle or ellipse (axis aligned, kept live). Nothing when none is close.
namespace shaper
{
struct Match
{
    Path path;
    std::optional<LiveShape> live;
};

namespace detail
{
// Douglas-Peucker: the corners of the run, without its last point.
inline void corners(const std::vector<Point>& p, std::size_t a, std::size_t b, double eps, std::vector<Point>& out)
{
    double worst = 0;
    std::size_t at = a;
    for (std::size_t i = a + 1; i < b; ++i)
        if (const double d = bezier::distanceToSegment(p[i], p[a], p[b]); d > worst)
            worst = d, at = i;
    if (worst > eps)
    {
        corners(p, a, at, eps, out);
        corners(p, at, b, eps, out);
    }
    else
        out.push_back(p[a]);
}

inline double meanDistance(const std::vector<Point>& stroke, const Path& path)
{
    double sum = 0;
    for (const Point p : stroke)
    {
        double best = 1e300;
        for (std::size_t i = 0; i < path.segmentCount(); ++i)
            best = std::min(best, bezier::nearest(path.segment(i), p).distance);
        sum += best;
    }
    return sum / static_cast<double>(stroke.size());
}
} // namespace detail

inline std::optional<Match> recognize(const std::vector<Point>& stroke)
{
    if (stroke.size() < 2)
        return std::nullopt;
    Point lo = stroke.front(), hi = lo;
    std::size_t far = 0;
    for (std::size_t i = 0; i < stroke.size(); ++i)
    {
        lo = {std::min(lo.x, stroke[i].x), std::min(lo.y, stroke[i].y)};
        hi = {std::max(hi.x, stroke[i].x), std::max(hi.y, stroke[i].y)};
        if (distance(stroke[i], stroke.front()) > distance(stroke[far], stroke.front()))
            far = i;
    }
    const double width = hi.x - lo.x, height = hi.y - lo.y, diagonal = distance(lo, hi);
    if (distance(stroke.front(), stroke.back()) > 0.2 * diagonal) // open: a line or nothing
    {
        for (const Point p : stroke)
            if (bezier::distanceToSegment(p, stroke.front(), stroke.back()) > 0.06 * diagonal)
                return std::nullopt;
        return Match{shape::linePath(stroke.front(), stroke.back()), {}};
    }
    if (std::min(width, height) < 0.1 * diagonal)
        return std::nullopt;

    std::vector<Point> found;
    detail::corners(stroke, 0, far, 0.07 * diagonal, found);
    detail::corners(stroke, far, stroke.size() - 1, 0.07 * diagonal, found);
    // A sketch that began in the middle of a side has one corner too many there.
    if (found.size() > 3 && bezier::distanceToSegment(found.front(), found.back(), found[1]) <= 0.07 * diagonal)
        found.erase(found.begin());
    if (found.size() == 3)
    {
        Path triangle;
        triangle.closed = true;
        for (const Point p : found)
            triangle.anchors.push_back(Anchor{p, {}, {}, false});
        return Match{triangle, {}};
    }

    std::optional<Match> best;
    double error = 0.06 * std::min(width, height);
    for (const LiveKind kind : {LiveKind::Rect, LiveKind::Ellipse})
    {
        LiveShape live;
        live.kind = kind;
        live.width = width;
        live.height = height;
        live.placement = Affine::translation(lo);
        const Path path = livePath(live);
        if (const double e = detail::meanDistance(stroke, path); e < error)
            error = e, best = Match{path, live};
    }
    return best;
}
} // namespace shaper
