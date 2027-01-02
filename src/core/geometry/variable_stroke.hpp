#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>
#include "core/geometry/dashes.hpp"
#include "core/geometry/stroke_pieces.hpp"
#include "core/geometry/width_profile.hpp"

// The area of a stroke whose width follows a profile, as closed paths that all
// run the same way: filled with the non-zero rule they are the stroke.
namespace stroke
{
struct VariablePen
{
    double half = 0; // half the stroke width
    WidthProfile profile;
    StrokeCap cap = StrokeCap::Butt;
    StrokeJoin join = StrokeJoin::Miter;
    double miterLimit = 4;
    std::vector<float> dashes; // empty: solid
    double dashOffset = 0;
};

namespace detail
{
inline constexpr double kMostVariableDashes = 2000; // more are drawn solid
inline constexpr double kTurnStep = 0.4;            // radians a piece of outline may turn

// A path's segments, measured.
struct Measured
{
    std::vector<dashing::detail::Segment> segments;
    std::vector<double> starts; // the length before each segment
    double length = 0;
};

inline Measured measure(const Path& path)
{
    Measured m;
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
        if (const Cubic c = path.segment(i); !isZero(pathsimplify::startDirection(c)))
        {
            dashing::detail::Segment s{c, dashing::detail::lengths(c), 0};
            s.length = c.isStraight() ? distance(c.p0, c.p3) : s.table.back();
            m.starts.push_back(m.length);
            m.length += s.length;
            m.segments.push_back(s);
        }
    return m;
}

struct Station
{
    Point at, direction;
};

// The point `u` along a segment and the direction there.
inline Station station(const dashing::detail::Segment& s, double u)
{
    const Cubic& c = s.c;
    if (c.isStraight())
        return {lerp(c.p0, c.p3, u / s.length), pathsimplify::startDirection(c)};
    const double t = dashing::detail::parameterAt(s.table, u), r = 1 - t;
    Point d = curvefit::detail::unit((c.p1 - c.p0) * (r * r) + (c.p2 - c.p1) * (2 * r * t) + (c.p3 - c.p2) * (t * t));
    if (isZero(d))
        d = t < 0.5 ? pathsimplify::startDirection(c) : pathsimplify::endDirection(c);
    return {c.at(t), d};
}

// Builds the ribbon of one unbroken stretch.
class Ribbon
{
public:
    Ribbon(std::vector<Path>& out, const VariablePen& pen) : out_(out), pen_(pen), knots_(width::knots(pen.profile)) {}

    double halfAt(double at, float WidthPoint::* side) const { return pen_.half * width::factor(knots_, at, side); }

    // Lengths `from` to `to` of segment `i`.
    void segment(const Measured& m, std::size_t i, double from, double to)
    {
        const auto& s = m.segments[i];
        const double start = m.starts[i];
        // Cut where the profile has a point, so that none is stepped over.
        std::vector<double> cuts{from};
        for (const WidthPoint& k : knots_)
            if (const double u = static_cast<double>(k.at) * m.length - start; u > from + 1e-6 && u < to - 1e-6)
                cuts.push_back(u);
        cuts.push_back(to);
        for (std::size_t c = 0; c + 1 < cuts.size(); ++c)
        {
            const double a = cuts[c], b = cuts[c + 1];
            const Point d0 = station(s, a).direction, dm = station(s, (a + b) / 2).direction,
                        d1 = station(s, b).direction;
            const double turned = std::fabs(std::atan2(cross(d0, dm), dot(d0, dm))) +
                                  std::fabs(std::atan2(cross(dm, d1), dot(dm, d1)));
            const int n = std::clamp(static_cast<int>(std::ceil(turned / kTurnStep)), 2, 16);
            for (int k = 0; k < n; ++k)
                piece(m, i, a + (b - a) * k / n, a + (b - a) * (k + 1) / n);
        }
    }

    // Ends the contour being built.
    void flush()
    {
        if (left_.anchors.size() >= 2)
            addRibbon(out_, std::move(left_), right_);
        left_ = {};
        right_ = {};
    }

private:
    void piece(const Measured& m, std::size_t i, double a, double b)
    {
        const auto& s = m.segments[i];
        const double step = (b - a) * 1e-3;
        const auto side = [&](double u, float WidthPoint::* which, double sign)
        {
            const Station at = station(s, u);
            const double h = halfAt((m.starts[i] + u) / m.length, which);
            return at.at + normal(at.direction) * (sign * h);
        };
        struct Side
        {
            Point p0, out, in, p1;
        };
        const auto fit = [&](float WidthPoint::* which, double sign)
        {
            const Point p0 = side(a, which, sign), p1 = side(b, which, sign);
            const Point out = (side(a + step, which, sign) - p0) * ((b - a) / step / 3);
            const Point in = (side(b - step, which, sign) - p1) * ((b - a) / step / 3);
            return Side{p0, out, in, p1};
        };
        const Side l = fit(&WidthPoint::left, 1), r = fit(&WidthPoint::right, -1);
        const Point ahead = station(s, (a + b) / 2).direction;
        // A side that runs backwards: the curve is tighter than the width.
        const auto folds = [&](const Side& x)
        { return dot(x.out, station(s, a).direction) < -1e-9 || dot(x.p1 - x.p0, ahead) < -1e-9 ||
                 dot(x.in, station(s, b).direction) > 1e-9; };
        if (folds(l) || folds(r))
        {
            flush();
            constexpr int kSlices = 6;
            for (int k = 0; k < kSlices; ++k)
            {
                const double u = a + (b - a) * k / kSlices, v = a + (b - a) * (k + 1) / kSlices;
                const Point l0 = side(u, &WidthPoint::left, 1), l1 = side(v, &WidthPoint::left, 1),
                            r0 = side(u, &WidthPoint::right, -1), r1 = side(v, &WidthPoint::right, -1);
                add(out_, polygon({l0, l1, r1}));
                add(out_, polygon({l0, r1, r0}));
            }
            return;
        }
        append(left_, l.p0, l.out, l.in, l.p1);
        append(right_, r.p0, r.out, r.in, r.p1);
    }

    static void append(Path& path, Point p0, Point out, Point in, Point p1)
    {
        if (path.anchors.empty())
            path.anchors.push_back(Anchor{p0, {}, {}, false});
        path.anchors.back().out = out;
        path.anchors.push_back(Anchor{p1, in, {}, false});
    }

    std::vector<Path>& out_;
    const VariablePen& pen_;
    WidthProfile knots_;
    Path left_, right_;
};

inline void endCap(std::vector<Path>& out, const VariablePen& pen, const Ribbon& ribbon, const Measured& m,
                   std::size_t i, double u, double outward)
{
    if (pen.cap == StrokeCap::Butt)
        return;
    const Station at = station(m.segments[i], u);
    const double pos = (m.starts[i] + u) / m.length;
    const double l = ribbon.halfAt(pos, &WidthPoint::left), r = ribbon.halfAt(pos, &WidthPoint::right);
    if (l + r > 1e-6)
        addCap(out, at.at + normal(at.direction) * ((l - r) / 2), at.direction * outward, (l + r) / 2, pen.cap);
}

// Strokes lengths `from` to `to` of a measured path; `closed`: all of a closed one.
inline void stretch(std::vector<Path>& out, const VariablePen& pen, const Measured& m, double from, double to,
                    bool closed)
{
    Ribbon ribbon(out, pen);
    struct Part
    {
        std::size_t i;
        double a, b;
    };
    std::vector<Part> parts;
    for (std::size_t i = 0; i < m.segments.size(); ++i)
    {
        const double a = std::max(0.0, from - m.starts[i]), b = std::min(m.segments[i].length, to - m.starts[i]);
        if (b - a > 1e-6)
            parts.push_back({i, a, b});
    }
    if (parts.empty())
        return;
    const auto corner = [&](const Part& before, const Part& after)
    {
        const dashing::detail::Segment &p = m.segments[before.i], &q = m.segments[after.i];
        if (!dashing::detail::turns(p.c, q.c))
            return;
        ribbon.flush();
        const Point in = pathsimplify::endDirection(p.c), next = pathsimplify::startDirection(q.c);
        const double pos = m.starts[after.i] / m.length;
        const double half = ribbon.halfAt(pos, cross(in, next) > 0 ? &WidthPoint::left : &WidthPoint::right);
        if (half > 1e-6)
            addJoin(out, q.c.p0, in, next, half, pen.join, pen.miterLimit);
    };
    for (std::size_t k = 0; k < parts.size(); ++k)
    {
        if (k > 0)
            corner(parts[k - 1], parts[k]);
        ribbon.segment(m, parts[k].i, parts[k].a, parts[k].b);
    }
    ribbon.flush();
    if (closed)
        corner(parts.back(), parts.front());
    else
    {
        endCap(out, pen, ribbon, m, parts.front().i, parts.front().a, -1);
        endCap(out, pen, ribbon, m, parts.back().i, parts.back().b, 1);
    }
}
} // namespace detail

inline std::vector<Path> variablePieces(const std::vector<Path>& paths, const VariablePen& pen)
{
    std::vector<Path> out;
    if (!(pen.half > 0))
        return out;
    double period = 0;
    for (const float v : pen.dashes)
        period += static_cast<double>(v);
    for (const Path& path : paths)
    {
        const detail::Measured m = detail::measure(path);
        if (!(m.length > 1e-9))
            continue;
        if (!(period > 0) || m.length / period * static_cast<double>(pen.dashes.size()) / 2 > detail::kMostVariableDashes)
        {
            detail::stretch(out, pen, m, 0, m.length, path.closed);
            continue;
        }
        double phase = std::fmod(std::max(pen.dashOffset, 0.0), period);
        std::size_t index = 0;
        while (phase >= static_cast<double>(pen.dashes[index]))
        {
            phase -= static_cast<double>(pen.dashes[index]);
            index = (index + 1) % pen.dashes.size();
        }
        double at = 0, left = static_cast<double>(pen.dashes[index]) - phase;
        while (at < m.length - 1e-9)
        {
            const double next = std::min(m.length, at + std::max(left, 1e-6));
            if (index % 2 == 0)
                detail::stretch(out, pen, m, at, next, false);
            at = next;
            index = (index + 1) % pen.dashes.size();
            left = static_cast<double>(pen.dashes[index]);
        }
    }
    return out;
}
} // namespace stroke
