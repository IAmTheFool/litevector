#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include "core/document/path.hpp"
#include "core/geometry/bezier.hpp"
#include "core/geometry/bounds.hpp"

// The paths the shape tools make, from a drag. Pure geometry in document units.
namespace shape
{
inline constexpr double kPi = std::numbers::pi;

// Snaps the direction a -> b to the nearest multiple of 45 degrees, keeping the
// length. a == b gives b. The eight directions are exact (no cos/sin), so a
// horizontal or vertical result has exactly 0 in the other coordinate.
inline Point constrainLine(Point a, Point b)
{
    const double dx = b.x - a.x, dy = b.y - a.y;
    const double len = std::sqrt(dx * dx + dy * dy);
    if (len == 0.0)
        return b;
    const int k = (static_cast<int>(std::lround(std::atan2(dy, dx) / (kPi / 4))) + 8) % 8;
    constexpr double s = 0.7071067811865476;
    static constexpr double ux[8] = {1, s, 0, -s, -1, -s, 0, s};
    static constexpr double uy[8] = {0, s, 1, s, 0, -s, -1, -s};
    return Point{a.x + len * ux[k], a.y + len * uy[k]};
}

// The box for a drag from `a` to `b`.
//   square:     the sides become equal (the longer drag side), toward `b`.
//   fromCenter: `a` is the center and `b` a corner, so the box grows both ways.
inline Bounds makeBox(Point a, Point b, bool square, bool fromCenter)
{
    double dx = b.x - a.x, dy = b.y - a.y;
    if (square)
    {
        const double side = std::max(std::fabs(dx), std::fabs(dy));
        dx = dx < 0 ? -side : side;
        dy = dy < 0 ? -side : side;
    }
    if (fromCenter)
        return Bounds{a.x - std::fabs(dx), a.y - std::fabs(dy), a.x + std::fabs(dx), a.y + std::fabs(dy)};
    return Bounds::fromCorners(a, Point{a.x + dx, a.y + dy});
}

// Four corner anchors, clockwise from the top left. Closed.
inline Path rectPath(const Bounds& b)
{
    Path p;
    p.closed = true;
    for (const Point c : {Point{b.x0, b.y0}, Point{b.x1, b.y0}, Point{b.x1, b.y1}, Point{b.x0, b.y1}})
        p.anchors.push_back(Anchor{c, {}, {}, false});
    return p;
}

// A rectangle with rounded corners of this radius (at most half the shorter side).
// Eight anchors, clockwise from the top edge's left end, each corner a cubic arc;
// a radius of 0 or less gives rectPath. Closed.
inline Path roundedRectPath(const Bounds& b, double radius)
{
    const double r = std::min(radius, std::min(b.width(), b.height()) / 2);
    if (r <= 0)
        return rectPath(b);
    const double h = bezier::kCircleHandle * r;
    Path p;
    p.closed = true;
    p.anchors = {
        Anchor{{b.x0 + r, b.y0}, {-h, 0}, {0, 0}, false}, Anchor{{b.x1 - r, b.y0}, {0, 0}, {h, 0}, false},
        Anchor{{b.x1, b.y0 + r}, {0, -h}, {0, 0}, false}, Anchor{{b.x1, b.y1 - r}, {0, 0}, {0, h}, false},
        Anchor{{b.x1 - r, b.y1}, {h, 0}, {0, 0}, false},  Anchor{{b.x0 + r, b.y1}, {0, 0}, {-h, 0}, false},
        Anchor{{b.x0, b.y1 - r}, {0, h}, {0, 0}, false},  Anchor{{b.x0, b.y0 + r}, {0, 0}, {0, -h}, false},
    };
    return p;
}

// Four smooth anchors (right, bottom, left, top: clockwise on screen) whose
// handles make the cubic arcs that fit the ellipse inscribed in the box. Closed.
inline Path ellipsePath(const Bounds& b)
{
    const Point c = b.center();
    const double rx = b.width() / 2, ry = b.height() / 2;
    const double hx = bezier::kCircleHandle * rx, hy = bezier::kCircleHandle * ry;
    Path p;
    p.closed = true;
    // One allocation of the final size. Four push_backs make GCC 14 at -O3 report
    // a false -Wstringop-overflow in the inlined vector growth.
    p.anchors = {
        Anchor{{c.x + rx, c.y}, {0, -hy}, {0, hy}, true},
        Anchor{{c.x, c.y + ry}, {hx, 0}, {-hx, 0}, true},
        Anchor{{c.x - rx, c.y}, {0, hy}, {0, -hy}, true},
        Anchor{{c.x, c.y - ry}, {-hx, 0}, {hx, 0}, true},
    };
    return p;
}

// Two corner anchors. Open.
inline Path linePath(Point a, Point b)
{
    Path p;
    p.anchors.push_back(Anchor{a, {}, {}, false});
    p.anchors.push_back(Anchor{b, {}, {}, false});
    return p;
}

// A regular polygon with `sides` corners (at least 3) on a circle of `radius`
// around `center`; the first corner is at `startAngle` (radians, clockwise on
// screen from the right). Closed.
inline Path polygonPath(Point center, double radius, int sides, double startAngle)
{
    sides = std::max(sides, 3);
    Path p;
    p.closed = true;
    for (int i = 0; i < sides; ++i)
    {
        const double t = startAngle + 2 * kPi * static_cast<double>(i) / static_cast<double>(sides);
        p.anchors.push_back(Anchor{{center.x + radius * std::cos(t), center.y + radius * std::sin(t)}, {}, {}, false});
    }
    return p;
}

// A star with `points` tips (at least 3) on the `outer` radius, and the valleys
// between them on the `inner` one. The first tip is at `startAngle`. Closed.
inline Path starPath(Point center, double outer, double inner, int points, double startAngle)
{
    points = std::max(points, 3);
    Path p;
    p.closed = true;
    for (int i = 0; i < 2 * points; ++i)
    {
        const double r = i % 2 == 0 ? outer : inner;
        const double t = startAngle + kPi * static_cast<double>(i) / static_cast<double>(points);
        p.anchors.push_back(Anchor{{center.x + r * std::cos(t), center.y + r * std::sin(t)}, {}, {}, false});
    }
    return p;
}
} // namespace shape