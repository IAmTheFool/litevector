#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

// A variable stroke width: points along a path, each with the width on either
// side as a multiple of half the stroke width. It depends neither on the path's
// length nor on the stroke width, so it can be applied to any other path. Before
// the first point and after the last the width runs to normal (1) at the end.
struct WidthPoint
{
    float at = 0;             // 0..1 of the path's length
    float left = 1, right = 1; // sides, looking along the path
    friend bool operator==(const WidthPoint&, const WidthPoint&) = default;
};
using WidthProfile = std::vector<WidthPoint>; // in order of `at`; empty: uniform

inline constexpr float kMaxWidthFactor = 10.0f;
inline constexpr std::size_t kMaxWidthPoints = 256;

namespace width
{
// Whether the profile is one the app can hold: in order and within limits.
inline bool valid(const WidthProfile& p)
{
    const auto in = [](float v, float most) { return v >= 0 && v <= most; };
    for (std::size_t i = 0; i < p.size(); ++i)
        if (!in(p[i].at, 1) || !in(p[i].left, kMaxWidthFactor) || !in(p[i].right, kMaxWidthFactor) ||
            (i > 0 && p[i].at < p[i - 1].at))
            return false;
    return p.size() <= kMaxWidthPoints;
}

// The widest either side gets.
inline double widest(const WidthProfile& p)
{
    float most = 1;
    for (const WidthPoint& w : p)
        most = std::max({most, w.left, w.right});
    return static_cast<double>(most);
}

// The points with the implicit ends added: what is interpolated.
inline WidthProfile knots(const WidthProfile& p)
{
    WidthProfile k = p;
    if (k.empty() || k.front().at > 1e-6f)
        k.insert(k.begin(), {0, 1, 1});
    if (k.back().at < 1 - 1e-6f)
        k.push_back({1, 1, 1});
    return k;
}

namespace detail
{
// Fritsch-Carlson slopes: a smooth curve that never overshoots its points.
inline double slope(const WidthProfile& k, std::size_t i, float WidthPoint::* side)
{
    const auto secant = [&](std::size_t j)
    {
        const double run = static_cast<double>(k[j + 1].at - k[j].at);
        return run > 1e-9 ? static_cast<double>(k[j + 1].*side - k[j].*side) / run : 0.0;
    };
    if (i == 0)
        return secant(0);
    if (i + 1 == k.size())
        return secant(i - 1);
    const double a = secant(i - 1), b = secant(i);
    return a * b > 0 ? 2 * a * b / (a + b) : 0.0;
}
} // namespace detail

// The factor of one side at `at`, between the knots() of a profile.
inline double factor(const WidthProfile& k, double at, float WidthPoint::* side)
{
    std::size_t i = 0;
    while (i + 2 < k.size() && at > static_cast<double>(k[i + 1].at))
        ++i;
    const double from = static_cast<double>(k[i].at), run = static_cast<double>(k[i + 1].at) - from;
    if (run <= 1e-9)
        return static_cast<double>(k[i + 1].*side);
    const double t = std::clamp((at - from) / run, 0.0, 1.0), t2 = t * t, t3 = t2 * t;
    const double v = (2 * t3 - 3 * t2 + 1) * static_cast<double>(k[i].*side) +
                     (t3 - 2 * t2 + t) * run * detail::slope(k, i, side) +
                     (-2 * t3 + 3 * t2) * static_cast<double>(k[i + 1].*side) +
                     (t3 - t2) * run * detail::slope(k, i + 1, side);
    return std::max(0.0, v);
}

// Both sides at `at` of a profile (which may be empty).
inline WidthPoint sample(const WidthProfile& p, double at)
{
    const WidthProfile k = knots(p);
    return {static_cast<float>(at), static_cast<float>(factor(k, at, &WidthPoint::left)),
            static_cast<float>(factor(k, at, &WidthPoint::right))};
}

// Puts a point in its place and returns its index.
inline std::size_t insert(WidthProfile& p, WidthPoint w)
{
    const auto it = std::upper_bound(p.begin(), p.end(), w.at,
                                     [](float at, const WidthPoint& q) { return at < q.at; });
    const auto put = p.insert(it, w); // first: it may move the points
    return static_cast<std::size_t>(put - p.begin());
}

// The same shape seen from the other side (a mirrored path).
inline void swapSides(WidthProfile& p)
{
    for (WidthPoint& w : p)
        std::swap(w.left, w.right);
}

struct Preset
{
    const char* name;
    WidthProfile profile;
};

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> all{
        {"Uniform", {}},
        {"Taper both", {{0, 0, 0}, {0.5f, 1, 1}, {1, 0, 0}}},
        {"Taper end", {{0, 1, 1}, {1, 0, 0}}},
        {"Taper start", {{0, 0, 0}, {1, 1, 1}}},
        {"Bulge", {{0, 0.25f, 0.25f}, {0.5f, 2, 2}, {1, 0.25f, 0.25f}}},
    };
    return all;
}
} // namespace width
