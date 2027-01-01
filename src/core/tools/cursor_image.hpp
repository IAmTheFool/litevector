#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>
#include "core/geometry/point.hpp"
#include "core/tools/cursor_art.hpp"

// A tool's cursor as pixels: black lines with a white edge, so they show on any
// artwork. 32 x 32 logical units, `scale` pixels to a unit.

struct CursorPixels
{
    int size = 0;       // width and height, in pixels
    int hotX = 0, hotY = 0;
    std::vector<std::uint8_t> rgba; // straight alpha, top row first
};

namespace cursor_detail
{
inline constexpr double kCursorSize = 32;

struct Segment
{
    Point a, b;
};

inline int hexDigit(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

// The polylines of `strokes`, the grid point (x, y) put at origin + (x, y) * unit.
inline void addStrokes(std::vector<Segment>& out, std::string_view strokes, Point origin, double unit)
{
    bool down = false; // the pen is down: the last point starts the next segment
    Point last;
    for (std::size_t i = 0; i + 1 < strokes.size();)
    {
        if (strokes[i] == ' ')
        {
            down = false;
            ++i;
            continue;
        }
        const Point p{origin.x + hexDigit(strokes[i]) * unit, origin.y + hexDigit(strokes[i + 1]) * unit};
        if (down)
            out.push_back({last, p});
        last = p;
        down = true;
        i += 2;
    }
}

inline double distanceTo(const Segment& s, Point p)
{
    const double dx = s.b.x - s.a.x, dy = s.b.y - s.a.y, length = dx * dx + dy * dy;
    const double t = length > 0 ? std::clamp(((p.x - s.a.x) * dx + (p.y - s.a.y) * dy) / length, 0.0, 1.0) : 0.0;
    return std::hypot(p.x - s.a.x - t * dx, p.y - s.a.y - t * dy);
}

inline bool inside(const std::vector<Segment>& outline, Point p)
{
    bool in = false;
    for (const Segment& s : outline)
        if ((s.a.y > p.y) != (s.b.y > p.y) && p.x < s.a.x + (p.y - s.a.y) / (s.b.y - s.a.y) * (s.b.x - s.a.x))
            in = !in;
    return in;
}
} // namespace cursor_detail

// Empty (size 0) for a cursor the system draws.
inline CursorPixels cursorPixels(ToolId id, double scale)
{
    using namespace cursor_detail;
    const CursorArt& art = cursorArt(id);
    CursorPixels out;
    if (!isDrawnCursor(art.kind) || !(scale > 0))
        return out;

    std::vector<Segment> lines;
    std::vector<Segment> outline; // the part that is filled white
    Point hot{10, 10};
    if (art.kind == CursorKind::HollowArrow)
    {
        hot = {4, 3};
        addStrokes(lines, "000d36598b6857a600", hot, 1.5);
        outline = lines;
        addStrokes(lines, art.strokes, {19, 19}, 0.85); // a badge, for the arrows that have one
    }
    else if (art.kind == CursorKind::Cross)
    {
        // Four arms with a gap in the middle, a dot on the hot spot.
        for (const Point d : {Point{1, 0}, Point{-1, 0}, Point{0, 1}, Point{0, -1}})
            lines.push_back({{hot.x + 3 * d.x, hot.y + 3 * d.y}, {hot.x + 8 * d.x, hot.y + 8 * d.y}});
        lines.push_back({hot, hot});
        addStrokes(lines, art.strokes, {17, 17}, 0.85);
    }
    else
    {
        hot = {4, 4};
        const Point first{static_cast<double>(hexDigit(art.strokes[0])), static_cast<double>(hexDigit(art.strokes[1]))};
        constexpr double kUnit = 1.4;
        addStrokes(lines, art.strokes, {hot.x - first.x * kUnit, hot.y - first.y * kUnit}, kUnit);
    }

    out.size = static_cast<int>(std::lround(kCursorSize * scale));
    out.hotX = static_cast<int>(hot.x * scale);
    out.hotY = static_cast<int>(hot.y * scale);
    out.rgba.assign(static_cast<std::size_t>(out.size) * static_cast<std::size_t>(out.size) * 4, 0);
    for (int y = 0; y < out.size; ++y)
        for (int x = 0; x < out.size; ++x)
        {
            const Point p{(x + 0.5) / scale, (y + 0.5) / scale};
            double d = 1e9;
            for (const Segment& s : lines)
                d = std::min(d, distanceTo(s, p));
            const bool fill = art.kind == CursorKind::HollowArrow && inside(outline, p);
            const double ink = std::clamp((0.7 - d) * scale + 0.5, 0.0, 1.0);
            const double alpha = fill ? 1.0 : std::clamp((1.8 - d) * scale + 0.5, 0.0, 1.0);
            if (alpha <= 0)
                continue;
            const auto at = static_cast<std::size_t>(y * out.size + x) * 4;
            const auto grey = static_cast<std::uint8_t>(std::lround(255 * (1 - std::min(1.0, ink / alpha))));
            out.rgba[at] = out.rgba[at + 1] = out.rgba[at + 2] = grey;
            out.rgba[at + 3] = static_cast<std::uint8_t>(std::lround(255 * alpha));
        }
    return out;
}
