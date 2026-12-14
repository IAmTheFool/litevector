#pragma once
#include <algorithm>
#include <optional>
#include <vector>
#include "core/geometry/point.hpp"

// An axis-aligned box in document units, x0 <= x1 and y0 <= y1.
struct Bounds
{
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;

    double width() const { return x1 - x0; }
    double height() const { return y1 - y0; }
    Point center() const { return {(x0 + x1) / 2, (y0 + y1) / 2}; }

    bool contains(Point p) const { return p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1; }
    bool intersects(const Bounds& o) const { return x0 <= o.x1 && o.x0 <= x1 && y0 <= o.y1 && o.y0 <= y1; }

    Bounds united(const Bounds& o) const
    {
        return {std::min(x0, o.x0), std::min(y0, o.y0), std::max(x1, o.x1), std::max(y1, o.y1)};
    }
    Bounds expanded(double m) const { return {x0 - m, y0 - m, x1 + m, y1 + m}; }

    // The box with corners a and b, in either order.
    static Bounds fromCorners(Point a, Point b)
    {
        return {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)};
    }
    friend constexpr bool operator==(const Bounds&, const Bounds&) = default;
};

// The box around the points, or nothing when there are none.
inline std::optional<Bounds> pointsBounds(const std::vector<Point>& pts)
{
    if (pts.empty())
        return std::nullopt;
    Bounds b{pts[0].x, pts[0].y, pts[0].x, pts[0].y};
    for (const Point& p : pts)
        b = b.united(Bounds{p.x, p.y, p.x, p.y});
    return b;
}

inline std::optional<Bounds> unitedBounds(const std::optional<Bounds>& a, const std::optional<Bounds>& b)
{
    if (!a)
        return b;
    if (!b)
        return a;
    return a->united(*b);
}
