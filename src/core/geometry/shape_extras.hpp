#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "core/geometry/shape_geometry.hpp"

// Rectangles with corners of their own, pies, arcs, spirals and grids. Pure
// geometry in document units.
namespace shape
{
// How a rectangle's corner is cut. The .litevector format holds these numbers
// plus 1: never renumber.
enum class CornerType : std::uint8_t
{
    Round = 0,    // a quarter circle bulging out
    Inverted = 1, // a quarter circle around the corner, biting in
    Chamfer = 2,  // a straight cut
};

struct Corner
{
    double radius = 0; // 0: a sharp corner, whatever the type
    CornerType type = CornerType::Round;
    friend constexpr bool operator==(const Corner&, const Corner&) = default;
};

// Top left, top right, bottom right, bottom left.
using Corners = std::array<Corner, 4>;

// A rectangle with these corners, clockwise from the top edge's left end. Radii
// too large for a side are all shrunk by the same factor until they fit.
inline Path corneredRectPath(const Bounds& b, const Corners& corners)
{
    const double w = std::max(b.width(), 0.0), h = std::max(b.height(), 0.0);
    double fit = 1.0;
    const auto limit = [&fit](double side, double a, double c)
    {
        if (a + c > side)
            fit = std::min(fit, side / (a + c));
    };
    std::array<double, 4> r{};
    for (std::size_t i = 0; i < 4; ++i)
        r[i] = std::max(corners[i].radius, 0.0);
    limit(w, r[0], r[1]);
    limit(w, r[3], r[2]);
    limit(h, r[0], r[3]);
    limit(h, r[1], r[2]);

    const Point vertex[4] = {{b.x0, b.y0}, {b.x1, b.y0}, {b.x1, b.y1}, {b.x0, b.y1}};
    const Point arriving[4] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}}; // the edge into each corner
    const Point zero{0, 0};
    Path p;
    p.closed = true;
    // The anchor where corner i starts (end false) or ends (end true).
    const auto add = [&](std::size_t i, bool end)
    {
        const Point in = arriving[i], out = arriving[(i + 1) % 4];
        const double size = r[i] * fit;
        if (size <= 0)
        {
            if (!end)
                p.anchors.push_back(Anchor{vertex[i], {}, {}, false});
            return;
        }
        Anchor a{end ? vertex[i] + out * size : vertex[i] - in * size, {}, {}, false};
        const double k = bezier::kCircleHandle * size;
        if (corners[i].type == CornerType::Round)
        {
            if (end)
                a.in = zero - out * k;
            else
                a.out = in * k;
        }
        else if (corners[i].type == CornerType::Inverted)
        {
            if (end)
                a.in = zero - in * k;
            else
                a.out = out * k;
        }
        p.anchors.push_back(a);
    };
    add(0, r[0] * fit > 0); // a sharp top left is the first point; else its far end is
    for (std::size_t i = 1; i < 4; ++i)
    {
        add(i, false);
        add(i, true);
    }
    if (r[0] * fit > 0)
        add(0, false);
    return p;
}

// The ellipse in the box, or the slice of it from `startDeg` to `endDeg`, degrees
// clockwise on screen from the right, joined to the center. The same angle twice
// (or 0 and 360) is the whole ellipse.
inline Path piePath(const Bounds& box, double startDeg, double endDeg)
{
    double sweep = std::fmod(endDeg - startDeg, 360.0);
    if (sweep < 0)
        sweep += 360.0;
    if (sweep < 1e-9 || sweep > 360.0 - 1e-9)
        return ellipsePath(box);
    const Point c = box.center();
    const double rx = box.width() / 2, ry = box.height() / 2;
    // The angle on the unit circle that lands in this direction on the ellipse.
    const auto parameter = [rx, ry](double deg)
    {
        const double t = deg * kPi / 180;
        return std::atan2(rx * std::sin(t), ry * std::cos(t));
    };
    const double from = parameter(startDeg);
    double span = parameter(startDeg + sweep) - from;
    if (span <= 0)
        span += 2 * kPi;
    const int pieces = std::max(1, static_cast<int>(std::ceil(span / (kPi / 2) - 1e-9)));
    const double step = span / pieces;
    const double k = 4.0 / 3.0 * std::tan(step / 4);
    Path p;
    p.closed = true;
    p.anchors.reserve(static_cast<std::size_t>(pieces) + 2);
    p.anchors.push_back(Anchor{c, {}, {}, false});
    for (int i = 0; i <= pieces; ++i)
    {
        const double t = from + step * i;
        const Point tangent{-rx * std::sin(t) * k, ry * std::cos(t) * k};
        Anchor a{{c.x + rx * std::cos(t), c.y + ry * std::sin(t)}, {}, {}, i > 0 && i < pieces};
        if (i > 0)
            a.in = Point{0, 0} - tangent;
        if (i < pieces)
            a.out = tangent;
        p.anchors.push_back(a);
    }
    return p;
}

// A quarter ellipse from `a` to `b`, leaving `a` level and arriving upright, or
// the other way round when `flip`. Open.
inline Path arcPath(Point a, Point b, bool flip)
{
    const double dx = (b.x - a.x) * bezier::kCircleHandle, dy = (b.y - a.y) * bezier::kCircleHandle;
    const Point out = flip ? Point{0, dy} : Point{dx, 0};
    const Point in = flip ? Point{-dx, 0} : Point{0, -dy};
    Path p;
    p.anchors = {Anchor{a, {}, out, false}, Anchor{b, in, {}, false}};
    return p;
}

// A spiral winding inward, clockwise, from `radius` at `startAngle` (radians):
// `quarters` quarter turns, each ending `decay` (below 1) times as far from the
// center as it began. Open.
inline Path spiralPath(Point center, double radius, double startAngle, int quarters, double decay)
{
    const double growth = std::log(decay) / (kPi / 2); // per radian turned
    const double k = 4.0 / 3.0 * std::tan(kPi / 8);
    Path p;
    for (int i = 0; i <= quarters; ++i)
    {
        const double t = startAngle + kPi / 2 * i, r = radius * std::pow(decay, i);
        const Point way{std::cos(t), std::sin(t)}, across{-way.y, way.x};
        const Point tangent = (way * growth + across) * (r * k);
        Anchor a{center + way * r, {}, {}, i > 0 && i < quarters};
        if (i > 0)
            a.in = Point{0, 0} - tangent;
        if (i < quarters)
            a.out = tangent;
        p.anchors.push_back(a);
    }
    return p;
}

// The box and the lines that cut it into `rows` by `columns` equal cells.
inline std::vector<Path> rectGridPaths(const Bounds& b, int rows, int columns)
{
    std::vector<Path> out{rectPath(b)};
    for (int i = 1; i < rows; ++i)
    {
        const double y = b.y0 + b.height() * i / rows;
        out.push_back(linePath({b.x0, y}, {b.x1, y}));
    }
    for (int i = 1; i < columns; ++i)
    {
        const double x = b.x0 + b.width() * i / columns;
        out.push_back(linePath({x, b.y0}, {x, b.y1}));
    }
    return out;
}

// `rings` ellipses evenly spaced out to the box, cut into `sectors` by lines from
// the center, the first straight up. Fewer than 2 sectors: no lines.
inline std::vector<Path> polarGridPaths(const Bounds& b, int rings, int sectors)
{
    const Point c = b.center();
    const double rx = b.width() / 2, ry = b.height() / 2;
    std::vector<Path> out;
    for (int i = rings; i >= 1; --i)
    {
        const double k = static_cast<double>(i) / rings;
        out.push_back(ellipsePath(Bounds{c.x - rx * k, c.y - ry * k, c.x + rx * k, c.y + ry * k}));
    }
    for (int i = 0; sectors >= 2 && i < sectors; ++i)
    {
        const double t = 2 * kPi * i / sectors - kPi / 2;
        out.push_back(linePath(c, {c.x + rx * std::cos(t), c.y + ry * std::sin(t)}));
    }
    return out;
}
} // namespace shape
