#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <vector>
#include "core/geometry/path_simplify.hpp"

// A path drawn alongside another at a fixed distance. Each segment is offset on
// its own (sampled along its normal and fitted again); where two of them part at
// a corner a join is added, and where they cross they are cut back to the
// crossing. Loops made by curves tighter than the distance are NOT removed (that
// needs the path boolean work).
namespace pathoffset
{
enum class Join
{
    Miter,
    Round,
    Bevel,
};

inline constexpr double kMiterLimit = 4.0; // a longer miter (in distances) is bevelled
inline constexpr int kSamples = 48;

namespace detail
{
using curvefit::detail::unit;

// The side a positive distance goes: to the left of the direction of travel, as
// seen on screen (y grows downwards).
inline Point normal(Point direction) { return {direction.y, -direction.x}; }

inline double cross(Point a, Point b) { return a.x * b.y - a.y * b.x; }

// One segment, offset.
struct Piece
{
    std::vector<Point> points;
    Point in, out; // directions of travel at its ends
    Point corner;  // the original anchor it ends at
    bool straight = false;
};

inline Piece offsetSegment(const Cubic& c, double d)
{
    Piece piece;
    piece.in = pathsimplify::startDirection(c);
    piece.out = pathsimplify::endDirection(c);
    piece.corner = c.p3;
    piece.straight = bezier::distanceToSegment(c.p1, c.p0, c.p3) < 1e-9 && bezier::distanceToSegment(c.p2, c.p0, c.p3) < 1e-9;
    const int steps = piece.straight ? 1 : kSamples;
    for (int i = 0; i <= steps; ++i)
    {
        const double t = static_cast<double>(i) / steps, s = 1 - t;
        Point along = unit((c.p1 - c.p0) * (s * s) + (c.p2 - c.p1) * (2 * s * t) + (c.p3 - c.p2) * (t * t));
        if (i == 0)
            along = piece.in;
        else if (i == steps)
            along = piece.out;
        piece.points.push_back(c.at(t) + normal(along) * d);
    }
    return piece;
}

struct Crossing
{
    std::size_t a, b; // the edges that cross: points[a]..points[a + 1]
    Point at;
};

// Where the end of `a` crosses the start of `b`, the crossing that cuts off least.
inline std::optional<Crossing> crossing(const std::vector<Point>& a, const std::vector<Point>& b)
{
    for (std::size_t i = a.size() - 1; i-- > 0;)
        for (std::size_t j = 0; j + 1 < b.size(); ++j)
        {
            const Point r = a[i + 1] - a[i], s = b[j + 1] - b[j], gap = b[j] - a[i];
            const double det = cross(r, s);
            if (std::fabs(det) < 1e-12)
                continue;
            const double t = cross(gap, s) / det, u = cross(gap, r) / det;
            if (t >= 0 && t <= 1 && u >= 0 && u <= 1)
                return Crossing{i, j, a[i] + r * t};
        }
    return std::nullopt;
}

// Cuts two neighbouring pieces back to where they cross (an inside corner).
inline void trim(Piece& a, Piece& b)
{
    if (dot(b.points.front() - a.points.back(), a.out) >= 0)
        return; // they part here: a join, not a crossing
    if (const auto x = crossing(a.points, b.points))
    {
        a.points.resize(x->a + 1);
        a.points.push_back(x->at);
        b.points.erase(b.points.begin(), b.points.begin() + static_cast<std::ptrdiff_t>(x->b + 1));
        b.points.insert(b.points.begin(), x->at);
    }
}

inline void lineTo(Path& path, Point to)
{
    if (distance(path.anchors.back().pos, to) > 1e-6)
        path.anchors.push_back(Anchor{to, {}, {}, false});
}

// An arc round `centre` from the path's end to `to`, the short way.
inline void arcTo(Path& path, Point centre, Point to)
{
    const Point from = path.anchors.back().pos, a = from - centre, b = to - centre;
    const double sweep = std::atan2(cross(a, b), dot(a, b));
    const int parts = std::max(1, static_cast<int>(std::ceil(std::fabs(sweep) / (std::numbers::pi / 2) - 1e-9)));
    const double step = sweep / parts, k = 4.0 / 3.0 * std::tan(step / 4);
    Point arm = a;
    for (int i = 0; i < parts; ++i)
    {
        const Point next{arm.x * std::cos(step) - arm.y * std::sin(step), arm.x * std::sin(step) + arm.y * std::cos(step)};
        path.anchors.back().out = Point{-arm.y, arm.x} * k;
        path.anchors.push_back(Anchor{centre + next, Point{next.y, -next.x} * k, {}, false});
        arm = next;
    }
}

// From the end of `a` to the start of `b`, which part at `a.corner`.
inline void join(Path& path, const Piece& a, const Piece& b, double d, Join kind, double miterLimit)
{
    const Point from = a.points.back(), to = b.points.front();
    if (distance(from, to) <= 1e-6)
        return;
    const bool outside = dot(to - from, a.out) > 0;
    if (outside && kind == Join::Round)
    {
        arcTo(path, a.corner, to);
        return;
    }
    if (const double det = cross(a.out, b.in); outside && kind == Join::Miter && std::fabs(det) > 1e-9)
    {
        const Point tip = from + a.out * (cross(to - from, b.in) / det);
        if (distance(tip, a.corner) <= miterLimit * std::fabs(d))
            lineTo(path, tip);
    }
    lineTo(path, to);
}

inline void append(Path& path, const Piece& piece, double tolerance)
{
    const std::vector<Point>& p = piece.points;
    if (p.size() < 2)
        return;
    if (piece.straight)
    {
        lineTo(path, p.back());
        return;
    }
    // A curve tighter than the distance runs backwards on the inside.
    const Point t1 = dot(piece.in, p[1] - p[0]) < 0 ? -piece.in : piece.in;
    const Point t2 = dot(piece.out, p.back() - p[p.size() - 2]) < 0 ? piece.out : -piece.out;
    curvefit::detail::fitRun(path, p, 0, p.size() - 1, t1, t2, tolerance, tolerance * 4);
}

// Drops anchors in the middle of a straight line.
inline void mergeStraight(Path& path)
{
    for (std::size_t i = 0; path.anchors.size() > 2 && i < path.anchors.size();)
    {
        const std::size_t n = path.anchors.size();
        if (!path.closed && (i == 0 || i + 1 == n))
        {
            ++i;
            continue;
        }
        const Anchor &before = path.anchors[(i + n - 1) % n], &at = path.anchors[i], &after = path.anchors[(i + 1) % n];
        const Point a = at.pos - before.pos, b = after.pos - at.pos;
        if (isZero(before.out) && isZero(at.in) && isZero(at.out) && isZero(after.in) &&
            std::fabs(cross(unit(a), unit(b))) < 1e-6 && dot(a, b) > 0)
            path.anchors.erase(path.anchors.begin() + static_cast<std::ptrdiff_t>(i));
        else
            ++i;
    }
}
} // namespace detail

// The path at distance `d` (not zero). A positive distance goes to the left of
// the direction of travel. An open path gives an open one. An empty path when
// there is nothing to offset.
inline Path offset(const Path& source, double d, Join kind = Join::Miter, double miterLimit = kMiterLimit)
{
    using namespace detail;
    const double tolerance = std::max(0.05, std::fabs(d) * 0.005);
    std::vector<Piece> pieces;
    for (std::size_t i = 0; i < source.segmentCount(); ++i)
        if (const Cubic c = source.segment(i); !isZero(pathsimplify::startDirection(c)))
            pieces.push_back(offsetSegment(c, d));
    if (pieces.empty())
        return {};
    for (std::size_t i = 0; i + 1 < pieces.size(); ++i)
        trim(pieces[i], pieces[i + 1]);
    if (source.closed && pieces.size() > 1)
        trim(pieces.back(), pieces.front());

    Path path;
    path.anchors.push_back(Anchor{pieces.front().points.front(), {}, {}, false});
    for (std::size_t i = 0; i < pieces.size(); ++i)
    {
        if (i > 0)
            join(path, pieces[i - 1], pieces[i], d, kind, miterLimit);
        append(path, pieces[i], tolerance);
    }
    if (source.closed)
    {
        join(path, pieces.back(), pieces.front(), d, kind, miterLimit);
        if (path.anchors.size() > 2 && distance(path.anchors.front().pos, path.anchors.back().pos) < 1e-6)
        {
            path.anchors.front().in = path.anchors.back().in;
            path.anchors.pop_back();
        }
        path.closed = true;
    }
    mergeStraight(path);
    for (Anchor& a : path.anchors) // smooth where the two handles are in line
        a.smooth = !isZero(a.in) && !isZero(a.out) && std::fabs(cross(unit(a.in), unit(a.out))) < 1e-3 && dot(a.in, a.out) < 0;
    return path.anchors.size() < 2 ? Path{} : path;
}
} // namespace pathoffset
