#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "core/geometry/bounds.hpp"
#include "core/geometry/point.hpp"
#include "core/geometry/roots.hpp"
#include "core/geometry/tolerance.hpp"

// One cubic Bézier segment: p0 and p3 are the ends, p1 and p2 the control points.
struct Cubic
{
    Point p0, p1, p2, p3;

    Point at(double t) const
    {
        const double u = 1 - t;
        return p0 * (u * u * u) + p1 * (3 * u * u * t) + p2 * (3 * u * t * t) + p3 * (t * t * t);
    }

    bool isStraight() const { return p1 == p0 && p2 == p3; }
};

namespace bezier
{
// The k that makes four cubic arcs a close fit to a circle (the usual
// 4/3 * tan(pi/8)): a quarter circle of radius r has handles of length k * r.
inline constexpr double kCircleHandle = 0.5522847498307936;

// Appends points along the segment, after p0 (the caller has p0 already), until
// every piece is within `tolerance` of straight. Recursion is capped, so a
// non-finite input cannot run away.
inline void flattenInto(const Cubic& c, double tolerance, std::vector<Point>& out, int depth = 0)
{
    // Flatness: how far the control points are from the chord, an upper bound
    // on how far the curve is from it.
    const Point chord = c.p3 - c.p0;
    const double len = length(chord);
    auto offChord = [&](Point p)
    {
        const Point v = p - c.p0;
        if (len < 1e-6)
            return length(v);
        return std::fabs(v.x * chord.y - v.y * chord.x) / len;
    };
    const double flat = std::max(offChord(c.p1), offChord(c.p2));
    if (depth >= 16 || !(flat > tolerance))
    {
        out.push_back(c.p3);
        return;
    }
    const Point p01 = lerp(c.p0, c.p1, 0.5), p12 = lerp(c.p1, c.p2, 0.5), p23 = lerp(c.p2, c.p3, 0.5);
    const Point p012 = lerp(p01, p12, 0.5), p123 = lerp(p12, p23, 0.5);
    const Point mid = lerp(p012, p123, 0.5);
    flattenInto(Cubic{c.p0, p01, p012, mid}, tolerance, out, depth + 1);
    flattenInto(Cubic{mid, p123, p23, c.p3}, tolerance, out, depth + 1);
}

// The part of the curve from t0 to t1 (0 <= t0 < t1 <= 1), traced the same way.
// A straight segment (no handles) gives a straight piece: splitting it as a
// curve would leave handles along the line.
inline Cubic piece(const Cubic& c, double t0, double t1)
{
    const Point a = t0 <= 0.0 ? c.p0 : c.at(t0), b = t1 >= 1.0 ? c.p3 : c.at(t1);
    if (c.isStraight())
        return {a, a, b, b};
    // The handles of a piece are a third of the derivative at its ends.
    auto slope = [&](double t)
    {
        const double u = 1 - t;
        return (c.p1 - c.p0) * (3 * u * u) + (c.p2 - c.p1) * (6 * u * t) + (c.p3 - c.p2) * (3 * t * t);
    };
    const double third = (t1 - t0) / 3;
    return {a, a + slope(t0) * third, b - slope(t1) * third, b};
}

// The curve cut at every parameter in `ts`, in order along it. Values outside
// (0, 1) and repeats are ignored. Neighbouring pieces share their end points
// exactly, and the outer ends are the curve's own.
inline std::vector<Cubic> splitAt(const Cubic& c, std::vector<double> ts)
{
    std::erase_if(ts, [](double t) { return !(t > geom::kSameParam && t < 1.0 - geom::kSameParam); });
    roots::tidy(ts);
    ts.push_back(1.0);
    std::vector<Cubic> out;
    double from = 0.0;
    for (const double to : ts)
    {
        out.push_back(piece(c, from, to));
        from = to;
    }
    return out;
}

// The parameters inside (0, 1) where the curve turns back in x or in y. Cut
// there, every piece is monotone on both axes, so its box is that of its ends.
// A straight segment has none.
inline std::vector<double> monotoneParams(const Cubic& c)
{
    if (c.isStraight())
        return {};
    std::vector<double> out = roots::quadratic(c.p1.x - c.p0.x, c.p2.x - c.p1.x, c.p3.x - c.p2.x);
    for (const double t : roots::quadratic(c.p1.y - c.p0.y, c.p2.y - c.p1.y, c.p3.y - c.p2.y))
        out.push_back(t);
    roots::tidy(out);
    return out;
}

// The exact box of the curve: the end points plus the extremes, which are where
// the derivative is zero on an axis (a quadratic in t, solved per axis).
inline Bounds bounds(const Cubic& c)
{
    Bounds b = Bounds::fromCorners(c.p0, c.p3);
    auto extremes = [&](double a0, double a1, double a2, double a3)
    {
        // d/dt of the cubic, as A t^2 + B t + C.
        const double A = -a0 + 3 * a1 - 3 * a2 + a3, B = 2 * (a0 - 2 * a1 + a2), C = a1 - a0;
        double ts[2];
        int n = 0;
        if (std::fabs(A) < 1e-9)
        {
            if (std::fabs(B) > 1e-9)
                ts[n++] = -C / B;
        }
        else
        {
            const double disc = B * B - 4 * A * C;
            if (disc >= 0)
            {
                const double s = std::sqrt(disc);
                ts[n++] = (-B + s) / (2 * A);
                ts[n++] = (-B - s) / (2 * A);
            }
        }
        for (int i = 0; i < n; ++i)
            if (ts[i] > 0.0 && ts[i] < 1.0)
            {
                const Point p = c.at(ts[i]);
                b = b.united(Bounds{p.x, p.y, p.x, p.y});
            }
    };
    extremes(c.p0.x, c.p1.x, c.p2.x, c.p3.x);
    extremes(c.p0.y, c.p1.y, c.p2.y, c.p3.y);
    return b;
}

// The parameter of the point on the curve closest to `p`, and how far that is.
struct Nearest
{
    double t = 0;
    double distance = 0;
};

// Coarse samples find the right stretch of the curve (there can be several near
// misses), then it is narrowed down.
inline Nearest nearest(const Cubic& c, Point p)
{
    constexpr int kSamples = 100;
    Nearest best{0, distance(c.p0, p)};
    for (int i = 1; i <= kSamples; ++i)
    {
        const double t = static_cast<double>(i) / kSamples;
        if (const double d = distance(c.at(t), p); d < best.distance)
            best = {t, d};
    }
    double lo = std::max(0.0, best.t - 1.0 / kSamples), hi = std::min(1.0, best.t + 1.0 / kSamples);
    for (int i = 0; i < 40; ++i)
    {
        const double a = lo + (hi - lo) / 3, b = hi - (hi - lo) / 3;
        if (distance(c.at(a), p) < distance(c.at(b), p))
            hi = b;
        else
            lo = a;
    }
    const double t = (lo + hi) / 2;
    return {t, distance(c.at(t), p)};
}

// The shortest distance from `p` to the segment a-b.
inline double distanceToSegment(Point p, Point a, Point b)
{
    const Point ab = b - a;
    const double len2 = dot(ab, ab);
    const double t = len2 < 1e-12 ? 0.0 : std::clamp(dot(p - a, ab) / len2, 0.0, 1.0);
    return distance(p, a + ab * t);
}
} // namespace bezier
