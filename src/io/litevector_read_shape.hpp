#pragma once
#include <algorithm>
#include <optional>
#include "io/litevector_live.hpp"
#include "core/document/shape.hpp"
#include "io/text_numbers.hpp"

// Reading one shape of a .litevector file: its flags, colors, paths and (see
// litevector_file.hpp) what it was drawn as. Part of litevector_read.hpp.
namespace litevector
{
namespace detail
{
// A 0/1 flag.
inline bool readFlag(textnum::TokenReader& t, bool& v)
{
    int n = 0;
    if (!t.readInt(n) || (n != 0 && n != 1))
        return false;
    v = n == 1;
    return true;
}

// Four channels, clamped to 0..255.
inline bool readChannels(textnum::TokenReader& t, Rgba8& out)
{
    int c[4] = {0, 0, 0, 255};
    if (!t.readInt(c[0]) || !t.readInt(c[1]) || !t.readInt(c[2]) || !t.readInt(c[3]))
        return false;
    auto byte = [](int v) { return static_cast<uint8_t>(std::clamp(v, 0, 255)); };
    out = Rgba8{byte(c[0]), byte(c[1]), byte(c[2]), byte(c[3])};
    return true;
}

// A paint (see putPaint). Stops must be in order, from 0 to 1, and not too many.
inline bool readPaint(textnum::TokenReader& t, std::optional<Paint>& out)
{
    int kind = 0;
    if (!t.readInt(kind) || kind < 0 || kind > 3)
        return false;
    if (kind < 2)
    {
        Rgba8 color;
        if (!readChannels(t, color))
            return false;
        out = kind == 1 ? std::optional<Paint>(Paint{color}) : std::nullopt;
        return true;
    }
    Gradient g;
    g.kind = static_cast<GradientKind>(kind - 2);
    std::size_t count = 0;
    if (!t.readReal(g.start.x) || !t.readReal(g.start.y) || !t.readReal(g.end.x) || !t.readReal(g.end.y) ||
        !t.readSize(count) || count < kMinStops || count > kMaxStops)
        return false;
    g.stops.clear();
    float last = 0.0f;
    for (std::size_t i = 0; i < count; ++i)
    {
        GradientStop s;
        if (!t.readReal(s.offset) || s.offset < last || s.offset > 1.0f || !readChannels(t, s.color))
            return false;
        last = s.offset;
        g.stops.push_back(s);
    }
    out = Paint{std::move(g)};
    return true;
}

inline bool readAnchor(textnum::TokenReader& t, Anchor& a)
{
    int flags = 0; // 1: smooth, 2: a live corner follows (its radius and type)
    if (!(t.readReal(a.pos.x) && t.readReal(a.pos.y) && t.readReal(a.in.x) && t.readReal(a.in.y) &&
          t.readReal(a.out.x) && t.readReal(a.out.y) && t.readInt(flags)) ||
        flags < 0 || flags > 3)
        return false;
    a.smooth = (flags & 1) != 0;
    if ((flags & 2) == 0)
        return true;
    int type = 0;
    if (!t.readReal(a.radius) || !t.readInt(type) || !(a.radius > 0) || !std::isfinite(a.radius) || type < 1 || type > 3)
        return false;
    a.corner = static_cast<shape::CornerType>(type - 1);
    return true;
}

inline bool readPath(textnum::TokenReader& t, Path& path)
{
    std::size_t anchorCount = 0;
    if (!readFlag(t, path.closed) || !t.readSize(anchorCount))
        return false;
    path.anchors.reserve(std::min<std::size_t>(anchorCount, 65536)); // don't trust the count
    for (std::size_t i = 0; i < anchorCount; ++i)
    {
        Anchor a;
        if (!readAnchor(t, a))
            return false;
        path.anchors.push_back(a);
    }
    return true;
}

inline bool readShape(textnum::TokenReader& t, Shape& s)
{
    int rule = 0, cap = 0, join = 0, align = 0, fit = 0;
    std::size_t pathCount = 0;
    float opacity = 1.0f;
    if (!t.readInt(rule) || !readPaint(t, s.style.fill) ||
        !readPaint(t, s.style.stroke) || !t.readReal(s.style.strokeWidth) || s.style.strokeWidth < 0.0f ||
        !t.readInt(cap) || !t.readInt(join) || !t.readReal(s.style.miterLimit) || !t.readInt(align) ||
        !t.readInt(fit) || !t.readReal(s.style.dashOffset) || !t.readReal(s.style.dash) || !t.readReal(s.style.gap) ||
        !t.readReal(s.style.dash2) || !t.readReal(s.style.gap2) || !t.readReal(s.style.dash3) ||
        !t.readReal(s.style.gap3) || !t.readReal(opacity) || !t.readSize(pathCount))
        return false;
    if (rule < 0 || rule > 1 || cap < 0 || cap > 2 || join < 0 || join > 2 || align < 0 || align > 2 || fit < 0 || fit > 1)
        return false; // a value this version does not know: refuse, never guess
    if (s.style.miterLimit < kMinMiterLimit || s.style.dashOffset < 0.0f ||
        std::min({s.style.dash, s.style.gap, s.style.dash2, s.style.gap2, s.style.dash3, s.style.gap3}) < 0.0f)
        return false;
    s.fillRule = static_cast<ShapeFillRule>(rule);
    s.style.cap = static_cast<StrokeCap>(cap);
    s.style.join = static_cast<StrokeJoin>(join);
    s.style.align = static_cast<StrokeAlign>(align);
    s.style.fitDashes = fit != 0;
    s.style.opacity = std::clamp(opacity, 0.0f, 1.0f);
    if (!readLive(t, s.live))
        return false;
    s.subpaths.reserve(std::min<std::size_t>(pathCount, 4096)); // don't trust the count
    for (std::size_t i = 0; i < pathCount; ++i)
    {
        Path path;
        if (!readPath(t, path))
            return false;
        s.subpaths.push_back(std::move(path));
    }
    return true;
}
} // namespace detail
} // namespace litevector
