#pragma once
#include <array>
#include <cmath>
#include <optional>
#include <string_view>
#include "core/document/drawing.hpp"
#include "core/text/number_input.hpp"

// The page sizes the New dialog offers, in document units.
struct PagePreset
{
    const char* name;
    int width, height;
};

inline constexpr std::array<PagePreset, 4> kPagePresets{{
    PagePreset{"Letter", 816, 1056},
    PagePreset{"A4", 794, 1123},
    PagePreset{"HD", 1920, 1080},
    PagePreset{"Square", 1024, 1024},
}};

// Reads a page width or height typed by the user: whole decimal digits only
// (spaces around them are ignored), from kMinPageSize to kMaxPageSize.
// Anything else ("", "0", "8193", "12a", "-5", "1e3", "3.5") gives nullopt.
inline std::optional<int> parsePageSize(std::string_view text)
{
    while (!text.empty() && text.front() == ' ')
        text.remove_prefix(1);
    while (!text.empty() && text.back() == ' ')
        text.remove_suffix(1);
    if (text.empty() || text.size() > 5) // more than 5 digits is over the limit anyway
        return std::nullopt;
    int v = 0;
    for (char c : text)
    {
        if (c < '0' || c > '9')
            return std::nullopt;
        v = v * 10 + (c - '0');
    }
    if (v < kMinPageSize || v > kMaxPageSize)
        return std::nullopt;
    return v;
}

// A width or height typed in `unit`, or with a suffix ("210mm"), as whole px
// (pages are whole document units: the nearest one). Plain px text is read as
// parsePageSize does.
inline std::optional<int> pageLength(std::string_view text, LengthUnit unit)
{
    if (unit == LengthUnit::Px)
        if (const auto v = parsePageSize(text))
            return v;
    const bool suffixed = text.find_first_of("pmci") != std::string_view::npos;
    if (unit == LengthUnit::Px && !suffixed)
        return std::nullopt;
    const auto v = numinput::evaluate(text, units::name(unit));
    if (!v)
        return std::nullopt;
    const double px = std::round(*v * units::factor(unit));
    if (!(px >= kMinPageSize && px <= kMaxPageSize))
        return std::nullopt;
    return static_cast<int>(px);
}
