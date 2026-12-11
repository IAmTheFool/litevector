#pragma once
#include <algorithm>
#include <cmath>
#include "core/document/path.hpp"
#include "core/geometry/bezier.hpp"
#include "core/geometry/bounds.hpp"

// The paths the shape tools make, from a drag. Pure geometry in document units.
namespace shape
{
inline constexpr float kPi = 3.14159265358979f;

// Snaps the direction a -> b to the nearest multiple of 45 degrees, keeping the
// length. a == b gives b. The eight directions are exact (no cos/sin), so a
// horizontal or vertical result has exactly 0 in the other coordinate.
inline Point constrainLine(Point a, Point b)
{
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len == 0.0f)
        return b;
    const int k = (static_cast<int>(std::lround(std::atan2(dy, dx) / (kPi / 4))) + 8) % 8;
    constexpr float s = 0.70710678f;
    static constexpr float ux[8] = {1, s, 0, -s, -1, -s, 0, s};
    static constexpr float uy[8] = {0, s, 1, s, 0, -s, -1, -s};
    return Point{a.x + len * ux[k], a.y + len * uy[k]};
}

// The box for a drag from `a` to `b`.
//   square:     the sides become equal (the longer drag side), toward `b`.
//   fromCenter: `a` is the center and `b` a corner, so the box grows both ways.
inline Bounds makeBox(Point a, Point b, bool square, bool fromCenter)
{
    float dx = b.x - a.x, dy = b.y - a.y;
    if (square)
    {
        const float side = std::max(std::fabs(dx), std::fabs(dy));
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

// Four smooth anchors (right, bottom, left, top: clockwise on screen) whose
// handles make the cubic arcs that fit the ellipse inscribed in the box. Closed.
inline Path ellipsePath(const Bounds& b)
{
    const Point c = b.center();
    const float rx = b.width() / 2, ry = b.height() / 2;
    const float hx = bezier::kCircleHandle * rx, hy = bezier::kCircleHandle * ry;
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
inline Path polygonPath(Point center, float radius, int sides, float startAngle)
{
    sides = std::max(sides, 3);
    Path p;
    p.closed = true;
    for (int i = 0; i < sides; ++i)
    {
        const float t = startAngle + 2 * kPi * static_cast<float>(i) / static_cast<float>(sides);
        p.anchors.push_back(Anchor{{center.x + radius * std::cos(t), center.y + radius * std::sin(t)}, {}, {}, false});
    }
    return p;
}

// A star with `points` tips (at least 3) on the `outer` radius, and the valleys
// between them on the `inner` one. The first tip is at `startAngle`. Closed.
inline Path starPath(Point center, float outer, float inner, int points, float startAngle)
{
    points = std::max(points, 3);
    Path p;
    p.closed = true;
    for (int i = 0; i < 2 * points; ++i)
    {
        const float r = i % 2 == 0 ? outer : inner;
        const float t = startAngle + kPi * static_cast<float>(i) / static_cast<float>(points);
        p.anchors.push_back(Anchor{{center.x + r * std::cos(t), center.y + r * std::sin(t)}, {}, {}, false});
    }
    return p;
}
} // namespace shape