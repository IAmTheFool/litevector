// The units lengths are shown and typed in. The document itself is always in
// document units (px, 1/96 inch): only the UI converts. Pure logic, no liteui.
#pragma once
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

enum class LengthUnit
{
    Px,
    Pt,
    Pc,
    Mm,
    Cm,
    In,
};

namespace units
{
struct Info
{
    const char* name;  // the suffix, and how the preferences file writes it
    double factor;     // document units in one of these
    int decimals;      // shown
    double stepScale;  // an arrow press or a scrub step, against the one in px
};

// In LengthUnit order.
inline constexpr std::array<Info, 6> kUnits{{
    {"px", 1.0, 2, 1.0},
    {"pt", 96.0 / 72.0, 2, 1.0},
    {"pc", 16.0, 3, 0.1},
    {"mm", 96.0 / 25.4, 2, 0.5},
    {"cm", 96.0 / 2.54, 3, 0.05},
    {"in", 96.0, 4, 0.02},
}};

inline const Info& info(LengthUnit u) { return kUnits[static_cast<std::size_t>(u)]; }
inline double factor(LengthUnit u) { return info(u).factor; }
inline std::string name(LengthUnit u) { return info(u).name; }

inline std::optional<LengthUnit> fromName(std::string_view text)
{
    for (std::size_t i = 0; i < kUnits.size(); ++i)
        if (text == kUnits[i].name)
            return static_cast<LengthUnit>(i);
    return std::nullopt;
}

// A number already in the unit `u`, without its suffix and trailing zeros.
inline std::string formatValue(double v, LengthUnit u)
{
    const int decimals = info(u).decimals;
    const double scale = std::pow(10.0, decimals);
    char buf[400];
    const auto r = std::to_chars(buf, buf + sizeof buf, std::round(v * scale) / scale, std::chars_format::fixed, decimals);
    std::string s(buf, r.ptr);
    if (s.find('.') != std::string::npos)
    {
        while (s.back() == '0')
            s.pop_back();
        if (s.back() == '.')
            s.pop_back();
    }
    return s == "-0" ? "0" : s;
}

// A length in document units, as shown in `u`.
inline std::string format(double documentUnits, LengthUnit u) { return formatValue(documentUnits / factor(u), u); }
} // namespace units
