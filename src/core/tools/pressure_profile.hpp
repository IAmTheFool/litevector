#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>
#include "core/geometry/point.hpp"
#include "core/geometry/width_profile.hpp"

// The width profile of a stroke drawn with a pen. A middle pressure (0.5) is the
// stroke's own width, full pressure twice it; `amount` (0..1) scales how much
// that matters. Empty when the pressure hardly changed, as with a mouse.
inline WidthProfile pressureProfile(const std::vector<Point>& stroke, const std::vector<float>& pressure, float amount)
{
    constexpr float kSteady = 0.03f, kTolerance = 0.08f;
    if (stroke.size() < 2 || stroke.size() != pressure.size() || !(amount > 0))
        return {};
    const auto [low, high] = std::minmax_element(pressure.begin(), pressure.end());
    if (*high - *low < kSteady)
        return {};
    std::vector<double> at(stroke.size(), 0);
    for (std::size_t i = 1; i < stroke.size(); ++i)
        at[i] = at[i - 1] + distance(stroke[i - 1], stroke[i]);
    if (!(at.back() > 0))
        return {};
    WidthProfile all;
    for (std::size_t i = 0; i < stroke.size(); ++i)
    {
        const float f = std::clamp(1 + (std::clamp(pressure[i], 0.0f, 1.0f) * 2 - 1) * amount, 0.0f, kMaxWidthFactor);
        all.push_back({static_cast<float>(at[i] / at.back()), f, f});
    }
    // Keep only the points a straight line between its neighbours would miss,
    // loosening until they fit in a profile.
    for (float tolerance = kTolerance;; tolerance *= 2)
    {
        std::vector<char> keep(all.size(), 0);
        keep.front() = keep.back() = 1;
        std::vector<std::pair<std::size_t, std::size_t>> spans{{0, all.size() - 1}};
        while (!spans.empty())
        {
            const auto [a, b] = spans.back();
            spans.pop_back();
            std::size_t worst = a;
            float most = tolerance;
            for (std::size_t i = a + 1; i < b; ++i)
            {
                const float run = all[b].at - all[a].at;
                const float t = run > 0 ? (all[i].at - all[a].at) / run : 0.0f;
                const float off = std::fabs(all[i].left - (all[a].left + (all[b].left - all[a].left) * t));
                if (off > most)
                    most = off, worst = i;
            }
            if (worst != a)
            {
                keep[worst] = 1;
                spans.emplace_back(a, worst);
                spans.emplace_back(worst, b);
            }
        }
        WidthProfile out;
        for (std::size_t i = 0; i < all.size(); ++i)
            if (keep[i])
                out.push_back(all[i]);
        if (out.size() <= kMaxWidthPoints)
            return out;
    }
}
