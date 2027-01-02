#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>
#include "core/document/path.hpp"

// Live corners: every anchor may carry a radius and a corner type, and the drawn
// path is derived from the sharp one. The source path is never changed, so a
// radius of 0 gives the corner back.
//   A corner is an anchor where the path turns (an end of an open path never is).
//   Each side is shortened by radius * tan(turn / 2), which for straight sides
//   makes a true circular arc of that radius. Where two corners want more of a
//   side than it has, both are shrunk until they fit.
namespace livecorner
{
inline constexpr double kMinTurn = std::numbers::pi / 180.0; // straighter is no corner
inline constexpr double kMaxTurn = std::numbers::pi - kMinTurn; // a spike that doubles back
inline constexpr int kSamples = 64;                              // for lengths along a curve

// What one anchor's corner looks like.
struct Corner
{
    std::size_t index = 0; // the anchor
    Point vertex;
    Point inward;         // unit vector along the middle of the corner
    double turn = 0;      // radians
    double radius = 0;    // as drawn: 0, or the stored one shrunk to fit
    double maxRadius = 0; // the most the shorter side allows
};

inline bool any(const Path& p)
{
    return std::any_of(p.anchors.begin(), p.anchors.end(), [](const Anchor& a) { return a.radius > 0; });
}

inline bool any(const std::vector<Path>& paths)
{
    return std::any_of(paths.begin(), paths.end(), [](const Path& p) { return any(p); });
}

namespace detail
{
inline double norm(Point v) { return std::hypot(v.x, v.y); }
inline Point unit(Point v)
{
    const double n = norm(v);
    return n > 0 ? v * (1.0 / n) : Point{};
}
inline Point mix(Point a, Point b, double t) { return a + (b - a) * t; }

// The direction of travel at t, falling back when a handle is zero.
inline Point direction(const Cubic& c, double t)
{
    const Point a = mix(c.p0, c.p1, t), b = mix(c.p1, c.p2, t), d = mix(c.p2, c.p3, t);
    Point v = mix(b, d, t) - mix(a, b, t);
    if (norm(v) > 1e-9)
        return unit(v);
    if (t < 0.5)
    {
        v = c.p2 - c.p0;
        return unit(norm(v) > 1e-9 ? v : c.p3 - c.p0);
    }
    v = c.p3 - c.p1;
    return unit(norm(v) > 1e-9 ? v : c.p3 - c.p0);
}

inline bool straight(const Cubic& c) { return norm(c.p1 - c.p0) < 1e-9 && norm(c.p2 - c.p3) < 1e-9; }

// Arc lengths at kSamples even steps of t.
struct Lengths
{
    double at[kSamples + 1] = {};
    double total() const { return at[kSamples]; }
    double tAt(double length) const
    {
        const auto* hit = std::lower_bound(at, at + kSamples + 1, length);
        const int i = std::clamp(static_cast<int>(hit - at), 1, kSamples);
        const double span = at[i] - at[i - 1];
        const double part = span > 0 ? std::clamp((length - at[i - 1]) / span, 0.0, 1.0) : 0.0;
        return (i - 1 + part) / kSamples;
    }
};

inline Lengths measure(const Cubic& c)
{
    Lengths l;
    if (straight(c))
    {
        // t does not run evenly along a segment without handles: 3t^2 - 2t^3
        const double full = norm(c.p3 - c.p0);
        for (int i = 0; i <= kSamples; ++i)
        {
            const double t = static_cast<double>(i) / kSamples;
            l.at[i] = full * t * t * (3 - 2 * t);
        }
        return l;
    }
    Point last = c.p0;
    for (int i = 1; i <= kSamples; ++i)
    {
        const double t = static_cast<double>(i) / kSamples;
        const Point a = mix(c.p0, c.p1, t), b = mix(c.p1, c.p2, t), d = mix(c.p2, c.p3, t);
        const Point here = mix(mix(a, b, t), mix(b, d, t), t);
        l.at[i] = l.at[i - 1] + norm(here - last);
        last = here;
    }
    return l;
}

// The part of the curve between t0 and t1 (de Casteljau).
inline Cubic part(const Cubic& c, double t0, double t1)
{
    const auto blossom = [&c](double u, double v, double w)
    {
        const Point a = mix(c.p0, c.p1, u), b = mix(c.p1, c.p2, u), d = mix(c.p2, c.p3, u);
        return mix(mix(a, b, v), mix(b, d, v), w);
    };
    return Cubic{blossom(t0, t0, t0), blossom(t0, t0, t1), blossom(t0, t1, t1), blossom(t1, t1, t1)};
}

struct Plan
{
    std::vector<Lengths> sides; // one per segment
    std::vector<Corner> corners;
    std::vector<double> trim; // per anchor: how much of each side its corner takes
};

inline Plan plan(const Path& p)
{
    Plan out;
    const std::size_t segments = p.segmentCount(), n = p.anchors.size();
    out.trim.assign(n, 0.0);
    out.sides.reserve(segments);
    for (std::size_t i = 0; i < segments; ++i)
        out.sides.push_back(measure(p.segment(i)));
    std::vector<double> wanted(segments, 0.0);
    for (std::size_t i = 0; i < n && segments > 0; ++i)
    {
        if (!p.closed && (i == 0 || i + 1 == n))
            continue;
        const std::size_t before = (i + segments - 1) % segments, after = i % segments;
        const double shortest = std::min(out.sides[before].total(), out.sides[after].total());
        const Point a = direction(p.segment(before), 1.0), b = direction(p.segment(after), 0.0);
        const double turn = std::acos(std::clamp(a.x * b.x + a.y * b.y, -1.0, 1.0));
        if (!(turn > kMinTurn && turn < kMaxTurn) || !(shortest > 1e-9))
            continue;
        const double slope = std::tan(turn / 2);
        Corner c{i, p.anchors[i].pos, unit(b - a), turn, 0.0, shortest / slope};
        out.trim[i] = std::min(std::max(p.anchors[i].radius, 0.0) * slope, shortest);
        wanted[before] += out.trim[i];
        wanted[after] += out.trim[i];
        out.corners.push_back(c);
    }
    for (Corner& c : out.corners)
    {
        const std::size_t before = (c.index + segments - 1) % segments, after = c.index % segments;
        double fit = 1.0;
        for (std::size_t side : {before, after})
            if (wanted[side] > out.sides[side].total())
                fit = std::min(fit, out.sides[side].total() / wanted[side]);
        out.trim[c.index] *= fit;
        c.radius = out.trim[c.index] / std::tan(c.turn / 2);
    }
    return out;
}

// The anchors that join `from` (heading `u0`) to `to` (heading `u1`).
inline std::vector<Anchor> joint(Point from, Point u0, Point to, Point u1, shape::CornerType type, bool flat)
{
    std::vector<Anchor> out{Anchor{from, {}, {}, false}, Anchor{to, {}, {}, false}};
    const Point chord = to - from;
    const double length = norm(chord);
    const double bend = std::acos(std::clamp(u0.x * u1.x + u0.y * u1.y, -1.0, 1.0));
    if (type == shape::CornerType::Chamfer || bend < 1e-6 || length < 1e-9)
        return out;
    const double radius = length / (2 * std::sin(bend / 2));
    // Between straight sides the arc is exact, in pieces of a quarter turn or less.
    const int pieces = flat ? std::max(1, static_cast<int>(std::ceil(bend / (std::numbers::pi / 2) - 1e-9))) : 1;
    const double step = bend / pieces, handle = 4.0 / 3.0 * std::tan(step / 4) * radius;
    const double side = u0.x * u1.y - u0.y * u1.x < 0 ? -1.0 : 1.0;
    const auto turned = [side](Point v, double angle)
    {
        const double c = std::cos(angle), s = std::sin(angle * side);
        return Point{v.x * c - v.y * s, v.x * s + v.y * c};
    };
    const Point centre = from + Point{-u0.y, u0.x} * (radius * side);
    out.clear();
    for (int i = 0; i <= pieces; ++i)
    {
        const Point heading = i == pieces ? u1 : turned(u0, step * i);
        const Point at = i == 0 ? from : i == pieces ? to : centre + turned(from - centre, step * i);
        Anchor a{at, {}, {}, i > 0 && i < pieces};
        if (i > 0)
            a.in = heading * -handle;
        if (i < pieces)
            a.out = heading * handle;
        out.push_back(a);
    }
    if (type == shape::CornerType::Inverted) // the same curve, mirrored across the chord
    {
        const Point axis = unit(chord);
        const auto mirror = [axis](Point v) { return axis * (2 * (v.x * axis.x + v.y * axis.y)) - v; };
        for (Anchor& a : out)
        {
            a.pos = from + mirror(a.pos - from);
            a.in = mirror(a.in);
            a.out = mirror(a.out);
        }
    }
    return out;
}
} // namespace detail

// Every corner of the path, rounded or not.
inline std::vector<Corner> corners(const Path& p) { return detail::plan(p).corners; }

// The path as drawn. One without radii comes back unchanged.
inline Path rounded(const Path& p)
{
    if (!any(p))
        return p;
    const detail::Plan plan = detail::plan(p);
    const std::size_t segments = p.segmentCount(), n = p.anchors.size();
    if (segments == 0)
        return p;
    // What is left of each side.
    std::vector<Cubic> kept;
    kept.reserve(segments);
    for (std::size_t i = 0; i < segments; ++i)
    {
        const Cubic c = p.segment(i);
        const double start = plan.trim[i], end = plan.trim[(i + 1) % n];
        if (start <= 0 && end <= 0)
        {
            kept.push_back(c);
            continue;
        }
        const detail::Lengths& l = plan.sides[i];
        const double t0 = start > 0 ? l.tAt(start) : 0.0;
        const double t1 = std::max(t0, end > 0 ? l.tAt(l.total() - end) : 1.0);
        Cubic cut = detail::part(c, t0, t1);
        if (detail::straight(c))
            cut.p1 = cut.p0, cut.p2 = cut.p3;
        kept.push_back(cut);
    }
    Path out;
    out.closed = p.closed;
    const auto add = [&out](const Anchor& a)
    {
        // Two corners that use up a side meet in one point.
        if (!out.anchors.empty() && detail::norm(out.anchors.back().pos - a.pos) < 1e-6)
            out.anchors.back().out = a.out;
        else
            out.anchors.push_back(a);
    };
    for (std::size_t i = 0; i < n; ++i)
    {
        const bool hasIn = p.closed || i > 0, hasOut = p.closed || i + 1 < n;
        const std::size_t before = (i + segments - 1) % segments;
        const Point in = hasIn ? kept[before].p2 - kept[before].p3 : p.anchors[i].in;
        const Point outward = hasOut ? kept[i].p1 - kept[i].p0 : p.anchors[i].out;
        if (plan.trim[i] <= 0)
        {
            add(Anchor{p.anchors[i].pos, in, outward, p.anchors[i].smooth});
            continue;
        }
        const Cubic &a = kept[before], &b = kept[i];
        const bool flat = detail::straight(p.segment(before)) && detail::straight(p.segment(i));
        // Directions from the whole curves, so a side used up entirely still has one.
        const double ta = plan.sides[before].tAt(plan.sides[before].total() - plan.trim[i]);
        const double tb = plan.sides[i].tAt(plan.trim[i]);
        std::vector<Anchor> arc = detail::joint(a.p3, detail::direction(p.segment(before), ta), b.p0,
                                                detail::direction(p.segment(i), tb), p.anchors[i].corner, flat);
        arc.front().in = in;
        arc.back().out = outward;
        for (const Anchor& x : arc)
            add(x);
    }
    if (out.closed && out.anchors.size() > 1 && detail::norm(out.anchors.back().pos - out.anchors.front().pos) < 1e-6)
    {
        out.anchors.front().in = out.anchors.back().in;
        out.anchors.pop_back();
    }
    return out;
}

inline std::vector<Path> rounded(const std::vector<Path>& paths)
{
    std::vector<Path> out;
    out.reserve(paths.size());
    for (const Path& p : paths)
        out.push_back(rounded(p));
    return out;
}
} // namespace livecorner
