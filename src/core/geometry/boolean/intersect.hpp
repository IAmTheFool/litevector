#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>
#include "core/geometry/boolean/curve_point.hpp"

// Where two segments (cubics or straight lines) meet: the points where they
// cross or touch, and the stretch they share if they run along each other.
// A single segment that crosses itself is not looked for here: cut it into
// monotone pieces first and intersect those.
namespace boolean
{
// Points closer than this, in document units, are the same point.
inline constexpr double kSamePoint = 1e-6;

struct Hit
{
    double t = 0; // on the first segment
    double s = 0; // on the second
    Point at;
};

// The shared stretch: a0 < a1 on the first segment, and the matching b0, b1 on
// the second (b0 > b1 when they run opposite ways).
struct Overlap
{
    double a0 = 0, a1 = 0, b0 = 0, b1 = 0;
};

struct Intersections
{
    std::vector<Hit> hits; // ordered by t; none inside the overlap
    std::optional<Overlap> overlap;
};

namespace detail
{
// Whether `a` stays on `b` all the way from t0 to t1, and that is more than a point.
inline bool runsAlong(const Cubic& a, const Cubic& b, double t0, double t1)
{
    if (distance(a.at(t0), a.at((t0 + t1) / 2)) <= kSamePoint)
        return false;
    constexpr int kSamples = 8;
    for (int i = 1; i < kSamples; ++i)
        if (closestOnCurve(b, a.at(t0 + (t1 - t0) * i / kSamples)).gap > kSamePoint)
            return false;
    return true;
}

// Both are even-speed cubics. An overlap starts and ends at an end of one of
// the two, so those four ends are all the candidates there are.
inline std::optional<Overlap> findOverlap(const Cubic& a, const Cubic& b)
{
    std::vector<Pair> ends;
    for (const double t : {0.0, 1.0})
        if (const Pair p = closestOnCurve(b, a.at(t)); p.gap <= kSamePoint)
            ends.push_back({t, p.t, p.gap});
    for (const double s : {0.0, 1.0})
        if (const Pair p = closestOnCurve(a, b.at(s)); p.gap <= kSamePoint)
            ends.push_back({p.t, s, p.gap});
    // Not every pair bounds a stretch: where the curve has a loop, an end can also
    // touch the other segment somewhere else. Take the longest pair that holds.
    std::sort(ends.begin(), ends.end(), [](const Pair& x, const Pair& y) { return x.t < y.t; });
    std::optional<Overlap> best;
    for (std::size_t i = 0; i < ends.size(); ++i)
        for (std::size_t j = i + 1; j < ends.size(); ++j)
        {
            const Pair &lo = ends[i], &hi = ends[j];
            if ((!best || hi.t - lo.t > best->a1 - best->a0) && runsAlong(a, b, lo.t, hi.t))
                best = Overlap{lo.t, hi.t, lo.s, hi.s};
        }
    return best;
}

// The box of the control points holds the curve.
inline Bounds hull(const Cubic& c)
{
    return Bounds::fromCorners(c.p0, c.p3).united(Bounds::fromCorners(c.p1, c.p2));
}

struct Part
{
    Cubic c;
    double from = 0, to = 1;
};

inline std::pair<Part, Part> halves(const Part& p)
{
    const Cubic& c = p.c;
    const Point p01 = lerp(c.p0, c.p1, 0.5), p12 = lerp(c.p1, c.p2, 0.5), p23 = lerp(c.p2, c.p3, 0.5);
    const Point p012 = lerp(p01, p12, 0.5), p123 = lerp(p12, p23, 0.5);
    const Point mid = lerp(p012, p123, 0.5);
    const double half = (p.from + p.to) / 2;
    return {{{c.p0, p01, p012, mid}, p.from, half}, {{mid, p123, p23, c.p3}, half, p.to}};
}

struct Search
{
    const Cubic& a;
    const Cubic& b;
    double leaf; // parts this small are handed to closestPair
    int budget = 200000;
    std::vector<Pair> found{};

    void run(const Part& pa, const Part& pb)
    {
        if (--budget < 0)
            return;
        const Bounds ha = hull(pa.c), hb = hull(pb.c);
        if (!ha.expanded(kSamePoint).intersects(hb))
            return;
        const double sa = std::max(ha.width(), ha.height()), sb = std::max(hb.width(), hb.height());
        if (std::max(sa, sb) <= leaf)
        {
            const Pair p = closestPair(a, b, (pa.from + pa.to) / 2, (pb.from + pb.to) / 2);
            if (p.gap <= kSamePoint)
                found.push_back(p);
        }
        else if (sa >= sb)
        {
            const auto [x, y] = halves(pa);
            run(x, pb);
            run(y, pb);
        }
        else
        {
            const auto [x, y] = halves(pb);
            run(pa, x);
            run(pa, y);
        }
    }
};

// Whether a find is at an end of either segment.
inline bool atEnd(const Cubic& a, const Cubic& b, const Pair& p)
{
    const Point on = a.at(p.t), other = b.at(p.s);
    return distance(on, a.p0) <= kSamePoint || distance(on, a.p3) <= kSamePoint ||
           distance(other, b.p0) <= kSamePoint || distance(other, b.p3) <= kSamePoint;
}

// The ends of each segment that lie on the other.
inline void addEndContacts(const Cubic& a, const Cubic& b, std::vector<Pair>& found)
{
    for (const double end : {0.0, 1.0})
    {
        if (const Pair p = closestOnCurve(b, a.at(end)); p.gap <= kSamePoint)
            found.push_back({end, p.t, p.gap});
        if (const Pair p = closestOnCurve(a, b.at(end)); p.gap <= kSamePoint)
            found.push_back({p.t, end, p.gap});
    }
}

// Several finds are of the same contact, above all where the curves only touch.
// Two are one when the curves stay together between them. A contact at an end is
// kept in preference to one along the way: where a curve leaves an end almost
// along the other, every point there is within tolerance, and only the end is
// the true one.
inline std::vector<Pair> merged(const Cubic& a, const Cubic& b, std::vector<Pair> found)
{
    std::sort(found.begin(), found.end(), [](const Pair& x, const Pair& y) { return x.t < y.t; });
    std::vector<Pair> out;
    double last = 0;
    for (const Pair& p : found)
    {
        const bool same = !out.empty() && closestOnCurve(b, a.at((last + p.t) / 2)).gap <= kSamePoint;
        last = p.t;
        if (!same)
        {
            out.push_back(p);
            continue;
        }
        const bool mine = atEnd(a, b, p), kept = atEnd(a, b, out.back());
        if ((mine && !kept) || (mine == kept && p.gap < out.back().gap))
            out.back() = p;
    }
    return out;
}

// An intersection at an end must say exactly 0 or 1.
inline double snapEnd(const Cubic& c, double t)
{
    const Point p = c.at(t);
    if (t < 0.5 && distance(p, c.p0) <= kSamePoint)
        return 0.0;
    if (t > 0.5 && distance(p, c.p3) <= kSamePoint)
        return 1.0;
    return t;
}
} // namespace detail

// Nothing is returned when the search gives up (two segments that stay very
// close without sharing a stretch can use up its budget): the caller must treat
// that as a failed operation, not as "they do not meet".
inline std::optional<Intersections> intersect(const Cubic& first, const Cubic& second)
{
    const Cubic a = evenSpeed(first), b = evenSpeed(second);
    const Bounds ha = detail::hull(a), hb = detail::hull(b);
    const double sa = std::max(ha.width(), ha.height()), sb = std::max(hb.width(), hb.height());
    Intersections out;
    // A segment that is a single point meets nothing.
    if (sa <= kSamePoint || sb <= kSamePoint || !ha.expanded(kSamePoint).intersects(hb))
        return out;
    out.overlap = detail::findOverlap(a, b);

    detail::Search search{a, b, std::max(std::max(sa, sb) * 1e-3, kSamePoint)};
    if (!out.overlap)
        search.run({a}, {b});
    else
    {
        // The parts of the first segment before and after the shared stretch.
        if (out.overlap->a0 > geom::kSameParam)
            search.run({bezier::piece(a, 0.0, out.overlap->a0), 0.0, out.overlap->a0}, {b});
        if (out.overlap->a1 < 1.0 - geom::kSameParam)
            search.run({bezier::piece(a, out.overlap->a1, 1.0), out.overlap->a1, 1.0}, {b});
    }
    if (search.budget < 0)
        return std::nullopt;
    if (!out.overlap)
        detail::addEndContacts(a, b, search.found);

    const bool evenA = first.isStraight(), evenB = second.isStraight();
    auto onFirst = [&](double t) { return evenA ? unevenT(t) : t; };
    auto onSecond = [&](double s) { return evenB ? unevenT(s) : s; };
    for (const Pair& p : detail::merged(a, b, std::move(search.found)))
    {
        const double t = detail::snapEnd(a, p.t), s = detail::snapEnd(b, p.s);
        const Point at = a.at(t);
        // closestPair is free to walk, so it can end up on the shared stretch.
        if (out.overlap && ((t >= out.overlap->a0 && t <= out.overlap->a1) ||
                            distance(at, a.at(out.overlap->a0)) <= 10 * kSamePoint ||
                            distance(at, a.at(out.overlap->a1)) <= 10 * kSamePoint))
            continue; // already told by the overlap
        out.hits.push_back({onFirst(t), onSecond(s), at});
    }
    if (out.overlap)
    {
        Overlap& o = *out.overlap;
        o = {onFirst(detail::snapEnd(a, o.a0)), onFirst(detail::snapEnd(a, o.a1)),
             onSecond(detail::snapEnd(b, o.b0)), onSecond(detail::snapEnd(b, o.b1))};
    }
    return out;
}
} // namespace boolean
