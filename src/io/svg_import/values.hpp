#pragma once
// The small languages inside SVG attributes: numbers, lengths with units,
// number lists and transform lists. Numbers are read with std::from_chars, so
// the locale never matters.

#include <charconv>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <string_view>
#include <vector>
#include "core/geometry/affine.hpp"

namespace svgimport
{
inline std::string_view trimmed(std::string_view s)
{
    const std::size_t a = s.find_first_not_of(" \t\r\n\f");
    if (a == std::string_view::npos)
        return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n\f") - a + 1);
}

// Walks through a list of values separated by spaces and/or commas.
struct Scanner
{
    std::string_view s;
    std::size_t i = 0;

    void skip()
    {
        while (i < s.size() && (s[i] == ',' || s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n'))
            ++i;
    }
    bool done()
    {
        skip();
        return i >= s.size();
    }
    bool number(double& out)
    {
        skip();
        std::size_t p = i;
        if (p < s.size() && s[p] == '+')
            ++p;
        const std::size_t digits = p < s.size() && s[p] == '-' ? p + 1 : p;
        if (digits >= s.size() || !((s[digits] >= '0' && s[digits] <= '9') || s[digits] == '.'))
            return false; // from_chars would also take "inf" and "nan"
        double v = 0;
        const auto res = std::from_chars(s.data() + p, s.data() + s.size(), v);
        if (res.ec != std::errc{} || !std::isfinite(v))
            return false;
        i = static_cast<std::size_t>(res.ptr - s.data());
        out = v;
        return true;
    }
    // An arc flag: one '0' or '1', which needs no separator after it.
    bool flag(bool& out)
    {
        skip();
        if (i >= s.size() || (s[i] != '0' && s[i] != '1'))
            return false;
        out = s[i++] == '1';
        return true;
    }
};

inline std::vector<double> numberList(std::string_view text)
{
    Scanner in{text};
    std::vector<double> out;
    for (double v = 0; in.number(v);)
        out.push_back(v);
    return out;
}

// A length in CSS pixels (96 to the inch). `percentOf` is what 100% means; an
// em is taken as 16 pixels. Nothing for a value that is not a length.
inline std::optional<double> length(std::string_view text, double percentOf = 100.0)
{
    Scanner in{trimmed(text)};
    double v = 0;
    if (!in.number(v))
        return std::nullopt;
    const std::string_view unit = trimmed(in.s.substr(in.i));
    if (unit.empty() || unit == "px")
        return v;
    if (unit == "%")
        return v * percentOf / 100.0;
    if (unit == "pt")
        return v * 96.0 / 72.0;
    if (unit == "pc")
        return v * 16.0;
    if (unit == "in")
        return v * 96.0;
    if (unit == "cm")
        return v * 96.0 / 2.54;
    if (unit == "mm")
        return v * 96.0 / 25.4;
    if (unit == "em" || unit == "rem")
        return v * 16.0;
    return std::nullopt;
}

// "translate(..) rotate(..) ..." as one matrix. A list that is wrong anywhere
// is no transform at all (nothing is returned).
inline std::optional<Affine> parseTransform(std::string_view text)
{
    Affine m;
    Scanner in{text};
    while (!in.done())
    {
        const std::size_t open = in.s.find('(', in.i);
        const std::size_t close = in.s.find(')', in.i);
        if (open == std::string_view::npos || close == std::string_view::npos || close < open)
            return std::nullopt;
        const std::string_view name = trimmed(in.s.substr(in.i, open - in.i));
        const std::vector<double> a = numberList(in.s.substr(open + 1, close - open - 1));
        const std::size_t n = a.size();
        constexpr double kRad = std::numbers::pi / 180.0;
        Affine step;
        if (name == "matrix" && n == 6)
            step = {a[0], a[1], a[2], a[3], a[4], a[5]};
        else if (name == "translate" && (n == 1 || n == 2))
            step = Affine::translation({a[0], n == 2 ? a[1] : 0.0});
        else if (name == "scale" && (n == 1 || n == 2))
            step = Affine::scaling({}, a[0], n == 2 ? a[1] : a[0]);
        else if (name == "rotate" && (n == 1 || n == 3))
            step = Affine::rotation(n == 3 ? Point{a[1], a[2]} : Point{}, a[0] * kRad);
        else if (name == "skewX" && n == 1)
            step = {1, 0, std::tan(a[0] * kRad), 1, 0, 0};
        else if (name == "skewY" && n == 1)
            step = {1, std::tan(a[0] * kRad), 0, 1, 0, 0};
        else
            return std::nullopt;
        m = m.after(step); // the rightmost applies to the point first
        in.i = close + 1;
    }
    return m;
}
} // namespace svgimport
