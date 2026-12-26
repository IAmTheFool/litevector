#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>
#include "core/geometry/bezier.hpp"
#include "core/document/path.hpp"
#include "core/geometry/point.hpp"

// Turns a freehand stroke (many points) into a path of few cubics, after
// P. J. Schneider, "An Algorithm for Automatically Fitting Digitized Curves"
// (Graphics Gems, 1990). Sharp turns are found first and stay corners; each run
// between them is fitted by one cubic, split where it is furthest off until every
// piece is within the tolerance.
//
// `tolerance` is how far the curve may pass from a point; `span` is the length
// over which a direction is measured, so that the jitter of a hand or the pixel
// steps of a mouse do not count. Both in document units.
namespace curvefit
{
namespace detail
{
using Points = std::vector<Point>;

inline constexpr double kCornerTurn = std::numbers::pi / 3; // a sharper turn than this is a corner
inline constexpr int kNewtonSteps = 20;

inline Point unit(Point v)
{
    const double len = length(v);
    return len > 0 ? v * (1.0 / len) : Point{};
}

// The index of the first point `span` or more along the stroke from `i`, going by
// `step` (+1 or -1), but not past `end`.
inline std::size_t walk(const Points& p, std::size_t i, std::size_t end, int step, double span)
{
    double gone = 0;
    while (i != end && gone < span)
    {
        const std::size_t next = step > 0 ? i + 1 : i - 1;
        gone += distance(p[i], p[next]);
        i = next;
    }
    return i;
}

// The angle the stroke turns by going through `at`, coming from `before`.
inline double turnAt(Point before, Point at, Point after)
{
    const Point a = unit(at - before), b = unit(after - at);
    return std::acos(std::clamp(dot(a, b), -1.0, 1.0));
}

// The indices of the corners, in order: the sharpest point of each sharp turn.
inline std::vector<std::size_t> corners(const Points& p, double span)
{
    std::vector<std::size_t> out;
    std::vector<double> turn(p.size(), 0.0);
    for (std::size_t i = 1; i + 1 < p.size(); ++i)
    {
        const std::size_t a = walk(p, i, 0, -1, span), b = walk(p, i, p.size() - 1, 1, span);
        // Too near an end to tell which way the stroke was going.
        if (distance(p[a], p[i]) >= span * 0.5 && distance(p[i], p[b]) >= span * 0.5)
            turn[i] = turnAt(p[a], p[i], p[b]);
    }
    for (std::size_t i = 1; i + 1 < p.size(); ++i)
    {
        if (turn[i] <= kCornerTurn)
            continue;
        if (!out.empty() && distance(p[out.back()], p[i]) < span)
        {
            if (turn[i] > turn[out.back()])
                out.back() = i;
        }
        else
            out.push_back(i);
    }
    return out;
}

// Where along the run (0 to 1) each of its points is, by distance travelled.
inline std::vector<double> chordParameters(const Points& p, std::size_t first, std::size_t last)
{
    std::vector<double> u{0.0};
    for (std::size_t i = first + 1; i <= last; ++i)
        u.push_back(u.back() + distance(p[i - 1], p[i]));
    const double total = u.back();
    for (double& v : u)
        v = total > 0 ? v / total : 0.0;
    return u;
}

// The least-squares cubic over the run with the given end directions (`t1` leaves
// the first point, `t2` leaves the last one backwards): only the two handle
// lengths are free.
inline Cubic solve(const Points& p, std::size_t first, std::size_t last, const std::vector<double>& u, Point t1, Point t2)
{
    const Point a = p[first], b = p[last];
    double c11 = 0, c12 = 0, c22 = 0, x1 = 0, x2 = 0;
    for (std::size_t i = first; i <= last; ++i)
    {
        const double t = u[i - first], s = 1 - t;
        const double b0 = s * s * s, b1 = 3 * s * s * t, b2 = 3 * s * t * t, b3 = t * t * t;
        const Point a1 = t1 * b1, a2 = t2 * b2;
        const Point rest = p[i] - (a * (b0 + b1) + b * (b2 + b3));
        c11 += dot(a1, a1);
        c12 += dot(a1, a2);
        c22 += dot(a2, a2);
        x1 += dot(a1, rest);
        x2 += dot(a2, rest);
    }
    const double det = c11 * c22 - c12 * c12;
    double l1 = det != 0 ? (x1 * c22 - x2 * c12) / det : 0;
    double l2 = det != 0 ? (c11 * x2 - c12 * x1) / det : 0;
    double travelled = 0;
    for (std::size_t i = first + 1; i <= last; ++i)
        travelled += distance(p[i - 1], p[i]);
    const double chord = distance(a, b), tiny = travelled * 1e-6;
    if (l1 <= tiny || l2 <= tiny || l1 > travelled || l2 > travelled) // no sensible answer
        l1 = l2 = (chord > 0 ? chord : travelled) / 3;
    return {a, a + t1 * l1, b + t2 * l2, b};
}

// One Newton step towards the parameter of the curve's point nearest to `q`.
inline double refine(const Cubic& c, Point q, double t)
{
    const double s = 1 - t;
    const Point d0 = (c.p1 - c.p0) * 3, d1 = (c.p2 - c.p1) * 3, d2 = (c.p3 - c.p2) * 3;
    const Point first = d0 * (s * s) + d1 * (2 * s * t) + d2 * (t * t);
    const Point second = (d1 - d0) * (2 * s) + (d2 - d1) * (2 * t);
    const Point off = c.at(t) - q;
    const double below = dot(first, first) + dot(off, second);
    return below != 0 ? std::clamp(t - dot(off, first) / below, 0.0, 1.0) : t;
}

struct Worst
{
    double error = 0;
    std::size_t index = 0;
};

inline Worst worst(const Cubic& c, const Points& p, std::size_t first, std::size_t last, const std::vector<double>& u)
{
    Worst w{0, (first + last) / 2};
    for (std::size_t i = first + 1; i < last; ++i)
        if (const double d = distance(c.at(u[i - first]), p[i]); d > w.error)
            w = {d, i};
    return w;
}

inline bool isStraight(const Points& p, std::size_t first, std::size_t last, double tolerance)
{
    for (std::size_t i = first + 1; i < last; ++i)
        if (bezier::distanceToSegment(p[i], p[first], p[last]) > tolerance)
            return false;
    return true;
}

inline void addSegment(Path& path, const Cubic& c, bool smoothEnd)
{
    path.anchors.back().out = c.p1 - c.p0;
    path.anchors.push_back(Anchor{c.p3, c.p2 - c.p3, {}, smoothEnd});
}

// Fits the run first..last, which has no corner inside, and appends its segments.
inline void fitRun(Path& path, const Points& p, std::size_t first, std::size_t last, Point t1, Point t2,
                   double tolerance, double span)
{
    if (isStraight(p, first, last, tolerance))
    {
        addSegment(path, {p[first], p[first], p[last], p[last]}, false);
        return;
    }
    struct Run
    {
        std::size_t first, last;
        Point t1, t2;
    };
    std::vector<Run> todo{{first, last, t1, t2}}; // a stack: the earliest run is on top
    while (!todo.empty())
    {
        const Run r = todo.back();
        todo.pop_back();
        std::vector<double> u = chordParameters(p, r.first, r.last);
        Cubic c = solve(p, r.first, r.last, u, r.t1, r.t2);
        Worst w = worst(c, p, r.first, r.last, u);
        // Nearly there: better parameters often do it without another anchor.
        for (int step = 0; step < kNewtonSteps && w.error > tolerance && w.error < tolerance * 4; ++step)
        {
            for (std::size_t i = r.first; i <= r.last; ++i)
                u[i - r.first] = refine(c, p[i], u[i - r.first]);
            c = solve(p, r.first, r.last, u, r.t1, r.t2);
            w = worst(c, p, r.first, r.last, u);
        }
        if (w.error <= tolerance || r.last - r.first < 2)
        {
            addSegment(path, c, r.last != last);
            continue;
        }
        const std::size_t a = walk(p, w.index, r.first, -1, span * 0.5), b = walk(p, w.index, r.last, 1, span * 0.5);
        Point back = unit(p[a] - p[b]);
        if (isZero(back)) // the stroke doubles back on itself here
            back = unit(p[w.index - 1] - p[w.index]);
        todo.push_back({w.index, r.last, -back, r.t2});
        todo.push_back({r.first, w.index, r.t1, back});
    }
}
} // namespace detail

// The stroke as a path. With `closed` the stroke is taken to run back to its
// first point, and the path is closed. Fewer than two different points give an
// empty path.
inline Path fit(const std::vector<Point>& stroke, double tolerance, double span, bool closed = false)
{
    using namespace detail;
    Points p;
    for (const Point q : stroke) // points crowded together say nothing about the shape
        if (p.empty() || distance(p.back(), q) >= tolerance * 0.25)
            p.push_back(q);
    if (closed && p.size() > 2)
    {
        if (distance(p.back(), p.front()) < tolerance)
            p.pop_back();
        p.push_back(p.front());
    }
    if (p.size() < 2)
        return {};
    const std::size_t end = p.size() - 1;

    // The direction through the first point of a closed stroke, unless it is a corner.
    Point seam{};
    if (closed)
    {
        const Point before = p[walk(p, end, 0, -1, span)], after = p[walk(p, 0, end, 1, span)];
        if (turnAt(before, p[0], after) <= kCornerTurn)
            seam = unit(after - before);
    }

    std::vector<std::size_t> cuts = corners(p, span);
    cuts.push_back(end);
    Path path;
    path.anchors.push_back(Anchor{p[0], {}, {}, false});
    std::size_t first = 0;
    for (const std::size_t last : cuts)
    {
        Point t1 = unit(p[walk(p, first, last, 1, span)] - p[first]);
        Point t2 = unit(p[walk(p, last, first, -1, span)] - p[last]);
        if (first == 0 && !isZero(seam))
            t1 = seam;
        if (last == end && !isZero(seam))
            t2 = -seam;
        fitRun(path, p, first, last, t1, t2, tolerance, span);
        first = last;
    }
    if (closed && path.anchors.size() > 2) // the last anchor is the first one again
    {
        path.anchors.front().in = path.anchors.back().in;
        path.anchors.front().smooth = !isZero(seam) && !isZero(path.anchors.front().in) && !isZero(path.anchors.front().out);
        path.anchors.pop_back();
        path.closed = true;
    }
    return path;
}
} // namespace curvefit
