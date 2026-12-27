#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>
#include "core/geometry/bezier.hpp"
#include "core/geometry/tolerance.hpp"

// The point arithmetic of the intersection search.
namespace boolean
{
inline Point derivative(const Cubic& c, double t)
{
    const double u = 1 - t;
    return (c.p1 - c.p0) * (3 * u * u) + (c.p2 - c.p1) * (6 * u * t) + (c.p3 - c.p2) * (3 * t * t);
}

// A straight segment has no handles, so its t runs unevenly and its derivative
// vanishes at both ends. The search uses the same line with even speed, and
// maps the parameters back with unevenT().
inline Cubic evenSpeed(const Cubic& c)
{
    if (!c.isStraight())
        return c;
    return {c.p0, lerp(c.p0, c.p3, 1.0 / 3), lerp(c.p0, c.p3, 2.0 / 3), c.p3};
}

// The t of a handle-less segment at the fraction s of its length: the inverse of
// s = 3t^2 - 2t^3.
inline double unevenT(double s)
{
    if (s <= 0.0)
        return 0.0;
    if (s >= 1.0)
        return 1.0;
    return 0.5 - std::sin(std::asin(1.0 - 2.0 * s) / 3.0);
}

// Two parameters, one on each curve, and how far apart their points are.
struct Pair
{
    double t = 0;
    double s = 0;
    double gap = 0;
};

// Moves (t, s) downhill to where the two curves are closest nearby. This is
// Levenberg-Marquardt: it still converges where the curves only touch, which
// plain Newton does not.
inline Pair closestPair(const Cubic& a, const Cubic& b, double t, double s)
{
    double gap = distance(a.at(t), b.at(s));
    double damping = 1e-3;
    for (int step = 0; step < 60 && gap > 0.0; ++step)
    {
        const Point r = a.at(t) - b.at(s), da = derivative(a, t), db = derivative(b, s);
        const double aa = dot(da, da), bb = dot(db, db), ab = -dot(da, db);
        const double gt = dot(da, r), gs = -dot(db, r);
        const double m11 = aa * (1 + damping) + geom::kRelativeZero, m22 = bb * (1 + damping) + geom::kRelativeZero;
        const double det = m11 * m22 - ab * ab;
        if (!(std::fabs(det) > 0.0))
            break;
        const double nt = std::clamp(t - (m22 * gt - ab * gs) / det, 0.0, 1.0);
        const double ns = std::clamp(s - (m11 * gs - ab * gt) / det, 0.0, 1.0);
        const double next = distance(a.at(nt), b.at(ns));
        if (next < gap)
        {
            t = nt;
            s = ns;
            gap = next;
            damping *= 0.3;
        }
        else
        {
            damping *= 10;
            if (damping > 1e12)
                break;
        }
    }
    return {t, s, gap};
}

namespace detail
{
// A polynomial in t, lowest power first, up to the fifth degree.
using Poly = std::array<double, 6>;

inline double evaluate(const Poly& p, double t)
{
    double v = 0;
    for (std::size_t i = p.size(); i-- > 0;)
        v = v * t + p[i];
    return v;
}

// Where the polynomial changes sign inside (0, 1). Between two sign changes of
// its derivative it is monotone, so those cut the range into pieces that hold at
// most one each.
inline std::vector<double> signChanges(const Poly& p)
{
    Poly slope{};
    bool flat = true;
    for (std::size_t i = 1; i < p.size(); ++i)
    {
        slope[i - 1] = p[i] * static_cast<double>(i);
        flat = flat && p[i] == 0.0;
    }
    std::vector<double> out;
    if (flat)
        return out;
    std::vector<double> stops = signChanges(slope);
    stops.insert(stops.begin(), 0.0);
    stops.push_back(1.0);
    for (std::size_t i = 0; i + 1 < stops.size(); ++i)
    {
        double lo = stops[i], hi = stops[i + 1];
        const bool below = evaluate(p, lo) < 0;
        if (below == (evaluate(p, hi) < 0))
            continue;
        for (int step = 0; step < 60; ++step)
        {
            const double mid = (lo + hi) / 2;
            if ((evaluate(p, mid) < 0) == below)
                lo = mid;
            else
                hi = mid;
        }
        out.push_back((lo + hi) / 2);
    }
    return out;
}
} // namespace detail

// The point of `c` closest to `p`: its parameter in `t`, the distance in `gap`.
// The nearest point is an end, or a place where the line to `p` meets the curve
// at a right angle: a root of (c(t) - p) . c'(t), of the fifth degree. All of
// them are tried, so a loop or a sharp turn cannot mislead it.
inline Pair closestOnCurve(const Cubic& c, Point p)
{
    const Point a0 = c.p0 - p, a1 = (c.p1 - c.p0) * 3, a2 = (c.p2 - c.p1 * 2 + c.p0) * 3,
                a3 = c.p3 - c.p2 * 3 + c.p1 * 3 - c.p0;
    const std::array<Point, 4> pos{a0, a1, a2, a3};
    const std::array<Point, 3> vel{a1, a2 * 2, a3 * 3};
    detail::Poly product{};
    for (std::size_t i = 0; i < pos.size(); ++i)
        for (std::size_t j = 0; j < vel.size(); ++j)
            product[i + j] += dot(pos[i], vel[j]);

    Pair best{0.0, 0.0, distance(c.p0, p)};
    std::vector<double> candidates = detail::signChanges(product);
    candidates.push_back(1.0);
    for (const double t : candidates)
        if (const double d = distance(c.at(t), p); d < best.gap)
            best = {t, 0.0, d};
    return best;
}
} // namespace boolean
