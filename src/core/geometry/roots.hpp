#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "core/geometry/tolerance.hpp"

// Real roots in [0, 1] of the low-degree polynomials behind a cubic Bézier.
// Coefficients are Bernstein ones (the control values), as a curve has them.
namespace roots
{
// Sorts, and merges values that are the same parameter.
inline void tidy(std::vector<double>& ts)
{
    std::sort(ts.begin(), ts.end());
    ts.erase(std::unique(ts.begin(), ts.end(), [](double a, double b) { return b - a <= geom::kSameParam; }),
             ts.end());
}

// Where d0 (1-t)^2 + 2 d1 t(1-t) + d2 t^2 is zero, inside (0, 1). This is the
// derivative of a cubic with control value differences d0, d1, d2. A polynomial
// that is zero everywhere has no roots here.
inline std::vector<double> quadratic(double d0, double d1, double d2)
{
    const double a = d0 - 2 * d1 + d2, b = 2 * (d1 - d0), c = d0;
    const double eps = geom::kRelativeZero * std::max({std::fabs(d0), std::fabs(d1), std::fabs(d2)});
    std::vector<double> out;
    auto keep = [&](double t)
    {
        if (t > 0.0 && t < 1.0)
            out.push_back(t);
    };
    if (std::fabs(a) <= eps)
    {
        if (std::fabs(b) > eps)
            keep(-c / b);
        return out;
    }
    const double disc = b * b - 4 * a * c;
    if (disc < 0)
        return out;
    // The form that does not subtract two nearly equal numbers.
    const double q = -0.5 * (b + std::copysign(std::sqrt(disc), b));
    keep(q / a);
    if (q != 0.0)
        keep(c / q);
    tidy(out);
    return out;
}

// Where the cubic with control values c0..c3 is zero, in [0, 1], touches
// included. The range is cut at the turning points, so that each piece is
// monotone and holds at most one root. A cubic that is zero everywhere gives
// nothing: the caller has to treat that as an overlap.
inline std::vector<double> cubic(double c0, double c1, double c2, double c3)
{
    const double scale = std::max({std::fabs(c0), std::fabs(c1), std::fabs(c2), std::fabs(c3)});
    std::vector<double> out;
    if (!(scale > 0.0))
        return out;
    const double eps = geom::kRelativeZero * scale;
    auto value = [&](double t)
    {
        const double u = 1 - t;
        return c0 * u * u * u + 3 * c1 * u * u * t + 3 * c2 * u * t * t + c3 * t * t * t;
    };
    std::vector<double> stops{0.0};
    for (const double t : quadratic(c1 - c0, c2 - c1, c3 - c2))
        stops.push_back(t);
    stops.push_back(1.0);
    for (std::size_t i = 0; i < stops.size(); ++i)
    {
        const double lo = stops[i], flo = value(lo);
        if (std::fabs(flo) <= eps)
            out.push_back(lo);
        if (i + 1 == stops.size())
            break;
        double a = lo, b = stops[i + 1];
        const double fb = value(b);
        if (std::fabs(flo) <= eps || std::fabs(fb) <= eps || (flo < 0) == (fb < 0))
            continue;
        for (int step = 0; step < 100; ++step) // bisection: slow, but cannot escape
        {
            const double mid = (a + b) / 2;
            if ((value(mid) < 0) == (flo < 0))
                a = mid;
            else
                b = mid;
        }
        out.push_back((a + b) / 2);
    }
    tidy(out);
    return out;
}
} // namespace roots
