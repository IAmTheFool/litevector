#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>
#include "core/geometry/boolean/boolean.hpp"
#include "core/geometry/path_offset.hpp"
#include "core/geometry/shape_geometry.hpp"

// The simple closed shapes a stroke is made of: a ribbon beside each segment, a
// wedge at each corner and a cap at each end. United, they are the stroke.
namespace stroke
{
namespace detail
{
using pathoffset::detail::arcTo;
using pathoffset::detail::cross;
using pathoffset::detail::normal;
using pathoffset::detail::offsetSegment;
using pathoffset::detail::Piece;

inline Path polygon(std::initializer_list<Point> points)
{
    Path p;
    p.closed = true;
    for (const Point at : points)
        p.anchors.push_back(Anchor{at, {}, {}, false});
    return p;
}

// Twice the signed area between the anchors and handles: enough to tell which
// way a simple piece runs.
inline double turnSense(const Path& p)
{
    std::vector<Point> pts;
    for (const Anchor& a : p.anchors)
        for (const Point q : {a.pos + a.in, a.pos, a.pos + a.out})
            pts.push_back(q);
    double sum = 0;
    for (std::size_t i = 0; i < pts.size(); ++i)
        sum += cross(pts[i] - pts.front(), pts[(i + 1) % pts.size()] - pts.front());
    return sum;
}

// Adds a piece, turned so that all run the same way: filled with the non-zero
// rule, pieces that overlap then add up instead of cancelling.
inline void add(std::vector<Path>& out, Path p)
{
    const double sense = turnSense(p);
    if (std::fabs(sense) < 1e-9)
        return;
    if (sense < 0)
    {
        std::reverse(p.anchors.begin(), p.anchors.end());
        for (Anchor& a : p.anchors)
            std::swap(a.in, a.out);
    }
    out.push_back(std::move(p));
}

// One side of a ribbon as an open path.
inline Path side(const Piece& piece, double tolerance)
{
    Path p;
    p.anchors.push_back(Anchor{piece.points.front(), {}, {}, false});
    pathoffset::detail::append(p, piece, tolerance);
    return p;
}

inline void addRibbon(std::vector<Path>& out, Path left, const Path& right)
{
    for (auto it = right.anchors.rbegin(); it != right.anchors.rend(); ++it)
        left.anchors.push_back(Anchor{it->pos, it->out, it->in, false});
    left.closed = true;
    add(out, std::move(left));
}

// Whether a side runs backwards somewhere: the curve is tighter there than half
// the width.
inline bool folds(const Cubic& c, const Piece& side)
{
    const std::size_t n = side.points.size();
    for (std::size_t i = 0; i + 1 < n; ++i)
    {
        const double t = (static_cast<double>(i) + 0.5) / static_cast<double>(n - 1), s = 1 - t;
        const Point along = (c.p1 - c.p0) * (s * s) + (c.p2 - c.p1) * (2 * s * t) + (c.p3 - c.p2) * (t * t);
        if (dot(side.points[i + 1] - side.points[i], along) < -1e-12)
            return true;
    }
    return false;
}

// How far the direction turns along a segment, looked at in its two halves.
inline double turning(const Cubic& c)
{
    const Point in = pathsimplify::startDirection(c), out = pathsimplify::endDirection(c);
    const Point mid = curvefit::detail::unit((c.p2 + c.p3) - (c.p0 + c.p1));
    auto angle = [](Point a, Point b) { return std::fabs(std::atan2(cross(a, b), dot(a, b))); };
    return isZero(mid) ? std::numbers::pi : angle(in, mid) + angle(mid, out);
}

// One side as straight lines through a third of its points. For a side that folds
// back on itself, which no smooth fit follows.
inline Path polyline(const Piece& piece)
{
    Path p;
    for (std::size_t i = 0; i < piece.points.size(); i += 3)
        p.anchors.push_back(Anchor{piece.points[i], {}, {}, false});
    if ((piece.points.size() - 1) % 3 != 0)
        p.anchors.push_back(Anchor{piece.points.back(), {}, {}, false});
    return p;
}

// Where a curve all but doubles back on itself, its stroke covers a disc that
// the sides, sampled here and there, step across. Add the disc itself.
inline void addCusps(std::vector<Path>& out, const Cubic& c, double half)
{
    constexpr int kSteps = 256;
    Point last = pathsimplify::startDirection(c);
    for (int i = 1; i < kSteps; ++i)
    {
        const double t = static_cast<double>(i) / kSteps, s = 1 - t;
        const Point along = curvefit::detail::unit((c.p1 - c.p0) * (s * s) + (c.p2 - c.p1) * (2 * s * t) +
                                                   (c.p3 - c.p2) * (t * t));
        if (isZero(along))
            continue;
        if (std::fabs(std::atan2(cross(last, along), dot(last, along))) > 0.2)
        {
            const Point at = c.at(t);
            add(out, shape::ellipsePath({at.x - half, at.y - half, at.x + half, at.y + half}));
        }
        last = along;
    }
}

// A ribbon that crosses itself is cleaned up alone first: the engine fills every
// lobe, and what it returns runs the right way round to be added to the rest.
// False when the engine could not do it.
inline bool addFolded(std::vector<Path>& out, Path left, const Path& right)
{
    for (auto it = right.anchors.rbegin(); it != right.anchors.rend(); ++it)
        left.anchors.push_back(Anchor{it->pos, it->out, it->in, false});
    left.closed = true;
    const auto clean = boolean::compute({{std::move(left)}}, {}, BooleanOp::Unite);
    if (!clean)
        return false;
    out.insert(out.end(), clean->begin(), clean->end());
    return true;
}

inline bool addSegment(std::vector<Path>& out, const Cubic& c, double half, int depth = 0)
{
    const Piece left = offsetSegment(c, half), right = offsetSegment(c, -half);
    const bool leftFolds = !left.straight && folds(c, left), rightFolds = !left.straight && folds(c, right);
    const bool folded = leftFolds || rightFolds;
    // Cut where it turns far; a folding one less, as its pieces cost more.
    if (!left.straight && turning(c) > 1.75 && depth < (folded ? 2 : 6))
        return addSegment(out, bezier::piece(c, 0.0, 0.5), half, depth + 1) &&
               addSegment(out, bezier::piece(c, 0.5, 1.0), half, depth + 1);
    const double tolerance = std::max(0.05, half * 0.01);
    const Path a = leftFolds ? polyline(left) : side(left, tolerance);
    const Path b = rightFolds ? polyline(right) : side(right, tolerance);
    if (!folded)
    {
        addRibbon(out, a, b);
        return true;
    }
    addCusps(out, c, half);
    // Each half on its own: in one piece, parts that fold opposite ways can
    // cancel and leave a gap.
    Path centre;
    centre.anchors = {Anchor{c.p0, {}, c.p1 - c.p0, false}, Anchor{c.p3, c.p2 - c.p3, {}, false}};
    return addFolded(out, a, centre) && addFolded(out, b, centre);
}

// What fills the outside of a corner, where the path arrives along `in` and
// leaves along `after`.
inline void addJoin(std::vector<Path>& out, Point corner, Point in, Point after, double half, StrokeJoin join,
                    double miterLimit)
{
    const double det = cross(in, after), along = dot(in, after);
    const double turn = std::fabs(std::atan2(det, along));
    if (turn < 1e-6)
        return;
    const double sign = det > 0 ? 1.0 : -1.0;
    const Point a = corner + normal(in) * (sign * half), b = corner + normal(after) * (sign * half);
    const bool reversal = turn > std::numbers::pi - 1e-3;
    // A gentle bend between two curves: a flat wedge is as good as any.
    if (join == StrokeJoin::Round && turn > 0.05)
    {
        Path p = polygon({corner, a});
        if (reversal)
            arcTo(p, corner, corner + in * half);
        arcTo(p, corner, reversal ? corner - normal(in) * (sign * half) : b);
        add(out, std::move(p));
        return;
    }
    if (reversal)
        return;
    if (join == StrokeJoin::Miter && turn > 0.05)
    {
        const Point tip = a + in * (cross(b - a, after) / det);
        if (distance(tip, corner) <= miterLimit * half)
        {
            add(out, polygon({corner, a, tip, b}));
            return;
        }
    }
    add(out, polygon({corner, a, b}));
}

// The cap at an end; `outward` points away from the path.
inline void addCap(std::vector<Path>& out, Point end, Point outward, double half, StrokeCap cap)
{
    const Point across = normal(outward) * half, ahead = outward * half;
    if (cap == StrokeCap::Square)
        add(out, polygon({end + across, end + across + ahead, end - across + ahead, end - across}));
    else if (cap == StrokeCap::Round)
    {
        Path p = polygon({end + across});
        arcTo(p, end, end + ahead);
        arcTo(p, end, end - across);
        add(out, std::move(p));
    }
}
} // namespace detail
} // namespace stroke
