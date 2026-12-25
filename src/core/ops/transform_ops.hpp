#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <optional>
#include <string>
#include <system_error>
#include "core/geometry/affine.hpp"
#include "core/geometry/bounds.hpp"

// What the Transform panel does with the numbers typed in it: X, Y, width, height and
// angle of the selection, measured at one of nine reference points of its bounds.
// Each function turns a typed value into the Affine that makes it true; the caller
// applies that to the selection as one step (selops::transform).
namespace xform
{
// The nine points of the bounds, row by row from the top left.
enum class Ref
{
    TopLeft, Top, TopRight,
    Left, Center, Right,
    BottomLeft, Bottom, BottomRight,
};

enum class Field { X, Y, Width, Height, Angle };

// The smallest width or height a typed value can give (document units).
inline constexpr double kMinSize = 0.01;

inline Point refPoint(const Bounds& b, Ref r)
{
    const int i = static_cast<int>(r);
    const int col = i % 3, row = (i - col) / 3; // 0, 1 or 2 each
    const double column = col, line = row;
    const double x = b.x0 + (b.x1 - b.x0) * column / 2.0;
    const double y = b.y0 + (b.y1 - b.y0) * line / 2.0;
    return {x, y};
}

// What the fields show: the reference point, and the size.
struct Frame
{
    double x = 0, y = 0, width = 0, height = 0;
};

inline Frame frameOf(const Bounds& b, Ref r)
{
    const Point p = refPoint(b, r);
    return {p.x, p.y, b.x1 - b.x0, b.y1 - b.y0};
}

// The transform that gives `field` the typed `value`, or nothing when it cannot be
// (no size to scale from, or a size below kMinSize, or a number that is not finite).
// X and Y move the reference point there; width and height stretch around the
// reference point, both together when `linked` so the proportions stay; the angle
// turns the selection by that many degrees (clockwise on screen) around it.
inline std::optional<Affine> affineFor(const Bounds& b, Ref ref, Field field, double value, bool linked)
{
    if (!std::isfinite(value))
        return std::nullopt;
    const Point p = refPoint(b, ref);
    const double w = b.x1 - b.x0, h = b.y1 - b.y0;
    switch (field)
    {
    case Field::X:
        return Affine::translation({value - p.x, 0});
    case Field::Y:
        return Affine::translation({0, value - p.y});
    case Field::Width:
    {
        if (w <= 0 || value < kMinSize)
            return std::nullopt;
        const double f = value / w;
        return Affine::scaling(p, f, linked ? f : 1.0);
    }
    case Field::Height:
    {
        if (h <= 0 || value < kMinSize)
            return std::nullopt;
        const double f = value / h;
        return Affine::scaling(p, linked ? f : 1.0, f);
    }
    case Field::Angle:
        return Affine::rotation(p, value * 3.14159265358979323846 / 180.0);
    }
    return std::nullopt;
}

// A number for a field: at most two decimals, no trailing zeros ("12.5", "100").
inline std::string formatNumber(double v)
{
    char buf[48];
    const auto r = std::to_chars(buf, buf + sizeof buf, std::round(v * 100.0) / 100.0, std::chars_format::fixed, 2);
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

// What was typed as a number, or nothing. Spaces around it are fine, and so is a
// trailing "px" or degree sign; anything else is not.
inline std::optional<double> parseNumber(std::string text)
{
    const auto trim = [&text]
    {
        while (!text.empty() && (text.back() == ' ' || text.back() == '\t'))
            text.pop_back();
        std::size_t i = 0;
        while (i < text.size() && (text[i] == ' ' || text[i] == '\t'))
            ++i;
        text.erase(0, i);
    };
    const auto strip = [&text](const std::string& tail)
    {
        if (text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0)
            text.resize(text.size() - tail.size());
    };
    trim();
    strip("px");
    strip("\xC2\xB0"); // the degree sign
    trim();
    if (!text.empty() && text.front() == '+')
        text.erase(0, 1);
    double v = 0;
    const auto r = std::from_chars(text.data(), text.data() + text.size(), v);
    if (text.empty() || r.ec != std::errc{} || r.ptr != text.data() + text.size() || !std::isfinite(v) ||
        std::fabs(v) > 1e7)
        return std::nullopt;
    return v;
}
} // namespace xform
