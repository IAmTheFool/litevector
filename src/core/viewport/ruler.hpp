#pragma once
#include <cmath>
#include <vector>

// Where the ticks of a ruler go. A ruler shows a stretch of the document, `from` to
// `to` (document units), at `k` screen units per document unit. Major ticks (with a
// number) are a round number of units apart, 1, 2 or 5 times a power of ten, and at
// least kMinMajorPx apart on screen; each space holds five minor ticks.
namespace ruler
{
inline constexpr double kMinMajorPx = 60;

struct Tick
{
    double pos = 0;    // document units
    bool major = false; // labelled
};

// The smallest 1, 2 or 5 times a power of ten that is at least `atLeast`.
inline double niceStep(double atLeast)
{
    if (!(atLeast > 0) || !std::isfinite(atLeast))
        return 1;
    const double decade = std::pow(10.0, std::floor(std::log10(atLeast)));
    for (double m : {1.0, 2.0, 5.0, 10.0})
        if (m * decade >= atLeast * (1 - 1e-12))
            return m * decade;
    return 10 * decade;
}

// The distance between labelled ticks.
inline double majorStep(double k) { return niceStep(kMinMajorPx / k); }

// The grid spacing to draw: `spacing`, or 5 times that again and again while the
// lines would be closer than kMinGridPx on screen (a fine grid, zoomed out, turns into a
// coarser one that still lines up with it).
inline constexpr double kMinGridPx = 6;
inline double gridSpacingFor(double spacing, double k)
{
    if (!(spacing > 0) || !(k > 0))
        return 0;
    while (spacing * k < kMinGridPx && spacing < 1e9)
        spacing *= 5;
    return spacing;
}

// Every tick in [from, to], in order. At most a few hundred for any zoom.
inline std::vector<Tick> ticks(double from, double to, double k)
{
    std::vector<Tick> out;
    if (!(k > 0) || !(to >= from))
        return out;
    const double minor = majorStep(k) / 5.0;
    const long first = static_cast<long>(std::ceil(from / minor - 1e-9));
    const long last = static_cast<long>(std::floor(to / minor + 1e-9));
    if (last - first > 5000)
        return out;
    for (long i = first; i <= last; ++i)
        out.push_back({static_cast<double>(i) * minor, i % 5 == 0});
    return out;
}
} // namespace ruler
