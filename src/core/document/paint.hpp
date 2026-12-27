#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <variant>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/geometry/affine.hpp"
#include "core/geometry/bounds.hpp"
#include "core/geometry/point.hpp"

// What a fill or a stroke is painted with: one color, or a gradient.

inline constexpr std::size_t kMinStops = 2;
inline constexpr std::size_t kMaxStops = 32;

struct GradientStop
{
    float offset = 0.0f; // 0 at the start of the gradient, 1 at the end
    Rgba8 color;

    friend constexpr bool operator==(const GradientStop&, const GradientStop&) = default;
};

// The numbers are part of the .litevector format: never renumber.
enum class GradientKind : std::uint8_t
{
    Linear = 0,
    Radial = 1,
};

// Placed in document units: a linear one runs from `start` to `end`, a radial one
// is a circle around `start` that passes through `end`. While the two are the
// same point it is not placed yet, and takes its place from the shape it is put
// on (fitGradient). Stops are kept in offset order.
struct Gradient
{
    GradientKind kind = GradientKind::Linear;
    Point start, end;
    std::vector<GradientStop> stops{{0.0f, Rgba8{255, 255, 255, 255}}, {1.0f, Rgba8{0, 0, 0, 255}}};

    bool placed() const { return start.x != end.x || start.y != end.y; }

    friend bool operator==(const Gradient& a, const Gradient& b)
    {
        return a.kind == b.kind && a.start.x == b.start.x && a.start.y == b.start.y && a.end.x == b.end.x &&
               a.end.y == b.end.y && a.stops == b.stops;
    }
};

struct Paint
{
    std::variant<Rgba8, Gradient> value = Rgba8{};

    Paint() = default;
    Paint(Rgba8 c) : value(c) {}
    Paint(Gradient g) : value(std::move(g)) {}

    const Rgba8* solid() const { return std::get_if<Rgba8>(&value); }
    Rgba8* solid() { return std::get_if<Rgba8>(&value); }
    const Gradient* gradient() const { return std::get_if<Gradient>(&value); }
    Gradient* gradient() { return std::get_if<Gradient>(&value); }

    friend bool operator==(const Paint& a, const Paint& b) { return a.value == b.value; }
    friend bool operator==(const Paint& a, const Rgba8& c) { return a.solid() && *a.solid() == c; }
};

// ---- placing ----

// Gives an unplaced gradient its place on a shape with these bounds: left to right
// through the middle (top to bottom when there is no width), or a circle from the
// middle that reaches the longer side.
inline void fitGradient(Gradient& g, const Bounds& b)
{
    if (g.placed())
        return;
    const Point c = b.center();
    const bool wide = b.width() > 1e-9;
    if (g.kind == GradientKind::Radial)
    {
        const double r = std::max({b.width() / 2, b.height() / 2, 0.5});
        g.start = c;
        g.end = {c.x + r, c.y};
        return;
    }
    g.start = wide ? Point{b.x0, c.y} : Point{c.x, b.y0};
    g.end = wide ? Point{b.x1, c.y} : Point{c.x, b.y1};
}

// Moves the gradient with its shape. For a linear one the bands of color stay
// exactly where the transform takes them, also when it shears or stretches one
// way. A radial one stays a circle.
inline void transformGradient(Gradient& g, const Affine& m)
{
    if (!g.placed())
        return;
    const Point d = g.end - g.start;
    const Point start = m.apply(g.start);
    Point end = m.apply(g.end);
    if (g.kind == GradientKind::Linear)
    {
        const Point band = m.apply(Point{g.start.x - d.y, g.start.y + d.x}) - start; // a line of one color
        const Point n{band.y, -band.x};
        const double len2 = n.x * n.x + n.y * n.y;
        if (len2 > 1e-18)
        {
            const Point e = end - start;
            const double t = (e.x * n.x + e.y * n.y) / len2;
            end = {start.x + n.x * t, start.y + n.y * t};
        }
    }
    g.start = start;
    g.end = end;
}

// ---- stops ----

// The color of the gradient at `t`.
inline Rgba8 colorAt(const Gradient& g, float t)
{
    if (g.stops.empty())
        return {};
    if (t <= g.stops.front().offset)
        return g.stops.front().color;
    for (std::size_t i = 1; i < g.stops.size(); ++i)
    {
        const GradientStop &a = g.stops[i - 1], &b = g.stops[i];
        if (t > b.offset)
            continue;
        const float f = b.offset > a.offset ? (t - a.offset) / (b.offset - a.offset) : 1.0f;
        auto mix = [f](std::uint8_t x, std::uint8_t y)
        { return static_cast<std::uint8_t>(std::lround(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * f)); };
        return {mix(a.color.r, b.color.r), mix(a.color.g, b.color.g), mix(a.color.b, b.color.b), mix(a.color.a, b.color.a)};
    }
    return g.stops.back().color;
}

// Puts a stop at `t` with the color the gradient has there. Returns its index, or
// that of the last stop when there is no room for another.
inline std::size_t addStop(Gradient& g, float t)
{
    if (g.stops.size() >= kMaxStops)
        return g.stops.size() - 1;
    t = std::clamp(t, 0.0f, 1.0f);
    const GradientStop stop{t, colorAt(g, t)};
    const auto at = std::find_if(g.stops.begin(), g.stops.end(), [t](const GradientStop& s) { return s.offset > t; });
    const auto index = static_cast<std::size_t>(at - g.stops.begin()); // before insert moves the stops
    g.stops.insert(at, stop);
    return index;
}

inline void removeStop(Gradient& g, std::size_t i)
{
    if (g.stops.size() > kMinStops && i < g.stops.size())
        g.stops.erase(g.stops.begin() + static_cast<std::ptrdiff_t>(i));
}

// Moves stop `i` to `t`, past its neighbours if need be. Returns where it is now.
inline std::size_t moveStop(Gradient& g, std::size_t i, float t)
{
    if (i >= g.stops.size())
        return i;
    g.stops[i].offset = std::clamp(t, 0.0f, 1.0f);
    while (i > 0 && g.stops[i - 1].offset > g.stops[i].offset)
    {
        std::swap(g.stops[i - 1], g.stops[i]);
        --i;
    }
    while (i + 1 < g.stops.size() && g.stops[i + 1].offset < g.stops[i].offset)
    {
        std::swap(g.stops[i + 1], g.stops[i]);
        ++i;
    }
    return i;
}

inline void reverseStops(Gradient& g)
{
    std::reverse(g.stops.begin(), g.stops.end());
    for (GradientStop& s : g.stops)
        s.offset = 1.0f - s.offset;
}
