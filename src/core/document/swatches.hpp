#pragma once
#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>
#include "core/document/paint.hpp"

// The colors and gradients saved with a document. A swatch is a paint with no
// place: each shape it is put on gives a gradient its own (fitGradients).

inline constexpr std::size_t kMaxSwatches = 40; // what the Swatches panel shows

inline Paint asSwatch(Paint p)
{
    if (Gradient* g = p.gradient())
        g->start = g->end = Point{};
    return p;
}

inline std::optional<std::size_t> swatchIndex(const std::vector<Paint>& swatches, const Paint& p)
{
    const auto at = std::find(swatches.begin(), swatches.end(), asSwatch(p));
    if (at == swatches.end())
        return std::nullopt;
    return static_cast<std::size_t>(at - swatches.begin());
}

// A list a document may hold: not too long, no place, no paint twice.
inline bool swatchesSane(const std::vector<Paint>& swatches)
{
    if (swatches.size() > kMaxSwatches)
        return false;
    for (std::size_t i = 0; i < swatches.size(); ++i)
        if (swatchIndex(swatches, swatches[i]) != i || (swatches[i].gradient() && swatches[i].gradient()->placed()))
            return false;
    return true;
}
