#pragma once
// Arrowheads as geometry: the filled shapes at the ends of open paths, and the
// line shortened to meet them. stroke_geometry.hpp hands both to every output.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
#include "core/document/shape.hpp"
#include "core/geometry/dashes.hpp"

namespace arrows
{
// No head reaches further from its end of the path than this, in units of
// stroke width times scale.
inline constexpr double kReach = 5.0;

// How far behind the tip the line has to stop, in the same units: just inside
// the back of the head, so that no gap shows between the two.
inline double inset(Arrowhead a)
{
    switch (a)
    {
    case Arrowhead::Triangle: return 3.9;
    case Arrowhead::Barbed: return 2.9;
    case Arrowhead::Open: return 1.7;
    case Arrowhead::Circle:
    case Arrowhead::Square: return 2.9;
    case Arrowhead::Diamond: return 3.5;
    case Arrowhead::Bar: return 0.9;
    case Arrowhead::None: break;
    }
    return 0.0;
}

namespace detail
{
inline Path polygon(const std::vector<Point>& points)
{
    Path path;
    path.closed = true;
    for (const Point p : points)
        path.anchors.push_back(Anchor{p, {}, {}, false});
    return path;
}

// A head with its tip at (0, 0), pointing along +x, for a stroke width of 1.
// All are wound the same way, so a non-zero fill of several is their union.
inline Path unit(Arrowhead a)
{
    switch (a)
    {
    case Arrowhead::Triangle: return polygon({{0, 0}, {-4, 2}, {-4, -2}});
    case Arrowhead::Barbed: return polygon({{0, 0}, {-4, 2}, {-3, 0}, {-4, -2}});
    case Arrowhead::Open: return polygon({{0, 0}, {-3, 2}, {-3.7, 1.2}, {-1.9, 0}, {-3.7, -1.2}, {-3, -2}});
    case Arrowhead::Square: return polygon({{0, -1.5}, {0, 1.5}, {-3, 1.5}, {-3, -1.5}});
    case Arrowhead::Diamond: return polygon({{0, 0}, {-2, 2}, {-4, 0}, {-2, -2}});
    case Arrowhead::Bar: return polygon({{0, -2.5}, {0, 2.5}, {-1, 2.5}, {-1, -2.5}});
    case Arrowhead::Circle:
    {
        constexpr double r = 1.5, k = r * 0.5522847498; // a quarter circle's handle
        Path path;
        path.closed = true;
        path.anchors = {Anchor{{0, 0}, {0, -k}, {0, k}, true}, Anchor{{-r, r}, {k, 0}, {-k, 0}, true},
                        Anchor{{-2 * r, 0}, {0, k}, {0, -k}, true}, Anchor{{-r, -r}, {-k, 0}, {k, 0}, true}};
        return path;
    }
    case Arrowhead::None: break;
    }
    return {};
}

// `local` scaled by `size`, turned to point along `direction` (of length 1) and
// moved so that its tip is at `tip`.
inline Path placed(Path local, double size, Point direction, Point tip)
{
    const auto turn = [size, direction](Point p)
    { return Point{p.x * direction.x - p.y * direction.y, p.x * direction.y + p.y * direction.x} * size; };
    for (Anchor& a : local.anchors)
    {
        a.pos = tip + turn(a.pos);
        a.in = turn(a.in);
        a.out = turn(a.out);
    }
    return local;
}

inline std::vector<dashing::detail::Segment> measured(const Path& path)
{
    std::vector<dashing::detail::Segment> out;
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
        if (const Cubic c = path.segment(i); !isZero(pathsimplify::startDirection(c)))
        {
            dashing::detail::Segment s{c, dashing::detail::lengths(c), 0};
            s.length = c.isStraight() ? distance(c.p0, c.p3) : s.table.back();
            if (c.isStraight())
                s.table.back() = s.length;
            out.push_back(s);
        }
    return out;
}

inline Point pointAt(const std::vector<dashing::detail::Segment>& segments, double at)
{
    for (const auto& s : segments)
    {
        if (at <= s.length)
            return s.c.isStraight() ? lerp(s.c.p0, s.c.p3, at / s.length)
                                    : s.c.at(dashing::detail::parameterAt(s.table, at));
        at -= s.length;
    }
    return segments.back().c.p3;
}

inline Point unitVector(Point v)
{
    const double n = length(v);
    return n > 0 ? v * (1.0 / n) : Point{1, 0};
}

struct Result
{
    std::vector<Path> line;
    std::vector<Path> heads;
};

// Adds one open path: what is left of it, and its heads.
inline void add(Result& out, const Path& path, const ShapeStyle& st)
{
    const auto segments = measured(path);
    if (segments.empty())
    {
        out.line.push_back(path); // a dot: nothing to point along
        return;
    }
    double total = 0;
    for (const auto& s : segments)
        total += s.length;
    const bool atEnd = st.arrowTip == ArrowTip::AtEnd;
    const double width = static_cast<double>(st.strokeWidth);
    double trim[2] = {0, 0};
    const auto head = [&](bool start)
    {
        const Arrowhead kind = start ? st.startArrow : st.endArrow;
        if (kind == Arrowhead::None)
            return;
        const double size = width * static_cast<double>(start ? st.startArrowScale : st.endArrowScale);
        const double back = inset(kind) * size;
        const Point end = start ? segments.front().c.p0 : segments.back().c.p3;
        // The way the path leaves this end.
        Point direction = start ? -pathsimplify::startDirection(segments.front().c)
                                : pathsimplify::endDirection(segments.back().c);
        if (atEnd)
        {
            trim[start ? 0 : 1] = back;
            // On a curve, point from where the line stops to the end, so that the
            // two meet. On a straight end this is the tangent.
            const double stop = std::min(back, total);
            const Point chord = end - pointAt(segments, start ? stop : total - stop);
            if (!isZero(chord))
                direction = chord;
        }
        direction = unitVector(direction);
        const Point tip = atEnd ? end : end + direction * back;
        out.heads.push_back(placed(unit(kind), size, direction, tip));
    };
    head(true);
    head(false);
    if (trim[0] <= 0 && trim[1] <= 0)
    {
        out.line.push_back(path);
        return;
    }
    const double from = trim[0], to = total - trim[1];
    if (to - from <= 1e-6)
        return; // the heads cover all of it
    Path rest;
    double before = 0;
    for (const auto& s : segments)
    {
        const double a = std::max(from - before, 0.0), b = std::min(to - before, s.length);
        if (b - a > 1e-9)
            dashing::detail::extend(rest, s, a, b);
        before += s.length;
    }
    if (!rest.anchors.empty())
        out.line.push_back(std::move(rest));
}
} // namespace detail
} // namespace arrows

// Whether any head is drawn: one is chosen and a path is open.
inline bool hasArrowheads(const Shape& s)
{
    if (s.style.startArrow == Arrowhead::None && s.style.endArrow == Arrowhead::None)
        return false;
    const DrawnPaths drawn = drawnPaths(s);
    for (const Path& p : drawn)
        if (!p.closed && p.segmentCount() > 0)
            return true;
    return false;
}

namespace arrows
{
// The paths the line runs along, and the heads to fill with the stroke's paint.
inline detail::Result build(const std::vector<Path>& paths, const ShapeStyle& st)
{
    detail::Result out;
    for (const Path& path : paths)
        if (path.closed || (st.startArrow == Arrowhead::None && st.endArrow == Arrowhead::None))
            out.line.push_back(path);
        else
            detail::add(out, path, st);
    return out;
}

// The heads of a shape, as they are drawn.
inline std::vector<Path> heads(const Shape& s)
{
    if (!hasArrowheads(s))
        return {};
    return build(drawnPaths(s).inExpression(), s.style).heads;
}
} // namespace arrows
