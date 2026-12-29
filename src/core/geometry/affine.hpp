#pragma once
#include <cmath>
#include <optional>
#include "core/geometry/point.hpp"

// A 2D affine transform, in the layout SVG and canvas use:
//   x' = a*x + c*y + e        y' = b*x + d*y + f
// Applied to a point it moves it; applied to a vector (a handle offset) only the
// linear part a, b, c, d counts, so a translation leaves handles alone.
struct Affine
{
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;

    Point apply(Point p) const { return {a * p.x + c * p.y + e, b * p.x + d * p.y + f}; }
    Point applyVector(Point v) const { return {a * v.x + c * v.y, b * v.x + d * v.y}; }

    // The transform that does `first`, then this one.
    Affine after(const Affine& first) const
    {
        return {a * first.a + c * first.b,
                b * first.a + d * first.b,
                a * first.c + c * first.d,
                b * first.c + d * first.d,
                a * first.e + c * first.f + e,
                b * first.e + d * first.f + f};
    }

    friend constexpr bool operator==(const Affine&, const Affine&) = default;

    // The transform that undoes this one; nothing when this one flattens.
    std::optional<Affine> inverse() const
    {
        const double det = a * d - b * c;
        if (det == 0 || !std::isfinite(1.0 / det))
            return std::nullopt;
        return Affine{d / det, -b / det, -c / det, a / det, (c * f - d * e) / det, (b * e - a * f) / det};
    }

    static Affine translation(Point d) { return {1, 0, 0, 1, d.x, d.y}; }

    // Scales by (sx, sy) about `origin`, which stays where it is. A negative
    // factor mirrors.
    static Affine scaling(Point origin, double sx, double sy)
    {
        return {sx, 0, 0, sy, origin.x - sx * origin.x, origin.y - sy * origin.y};
    }

    // Turns by `radians` about `origin` (clockwise on screen, y grows downward).
    // Whole quarter turns come out exact: cos(pi / 2) is 6e-17, not 0, and that noise
    // in every coordinate made a rectangle turned by 90 degrees vanish from the canvas.
    static Affine rotation(Point origin, double radians)
    {
        const auto snap = [](double v)
        {
            if (std::fabs(v) < 1e-12)
                return 0.0;
            return std::fabs(std::fabs(v) - 1.0) < 1e-12 ? (v < 0 ? -1.0 : 1.0) : v;
        };
        const double c = snap(std::cos(radians)), s = snap(std::sin(radians));
        return {c, s, -s, c, origin.x - c * origin.x + s * origin.y, origin.y - s * origin.x - c * origin.y};
    }
};
