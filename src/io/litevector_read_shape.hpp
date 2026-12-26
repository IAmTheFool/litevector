#pragma once
#include <algorithm>
#include <optional>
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

// A flag and four channels; the channels are clamped to 0..255.
inline bool readColor(textnum::TokenReader& t, std::optional<Rgba8>& out)
{
    bool has = false;
    int c[4] = {0, 0, 0, 255};
    if (!readFlag(t, has) || !t.readInt(c[0]) || !t.readInt(c[1]) || !t.readInt(c[2]) || !t.readInt(c[3]))
        return false;
    auto byte = [](int v) { return static_cast<uint8_t>(std::clamp(v, 0, 255)); };
    out = has ? std::optional<Rgba8>(Rgba8{byte(c[0]), byte(c[1]), byte(c[2]), byte(c[3])}) : std::nullopt;
    return true;
}

inline bool readAnchor(textnum::TokenReader& t, Anchor& a)
{
    return t.readReal(a.pos.x) && t.readReal(a.pos.y) && t.readReal(a.in.x) && t.readReal(a.in.y) &&
           t.readReal(a.out.x) && t.readReal(a.out.y) && readFlag(t, a.smooth);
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

// What a shape was drawn as (see putLive): 0, or a kind and its numbers. A kind
// this version does not know, or numbers a document cannot hold, refuse the file.
inline bool readLive(textnum::TokenReader& t, std::optional<LiveShape>& live)
{
    int kind = 0;
    if (!t.readInt(kind) || kind < 0 || kind > 3)
        return false;
    if (kind == 0)
        return true;
    LiveShape l;
    l.kind = static_cast<LiveKind>(kind);
    Affine& m = l.placement;
    if (!t.readReal(l.width) || !t.readReal(l.height) || !t.readReal(l.radius) || !t.readInt(l.count) ||
        !t.readInt(l.innerPercent) || !t.readReal(m.a) || !t.readReal(m.b) || !t.readReal(m.c) || !t.readReal(m.d) ||
        !t.readReal(m.e) || !t.readReal(m.f) || !liveSane(l))
        return false;
    live = l;
    return true;
}

inline bool readShape(textnum::TokenReader& t, Shape& s)
{
    int rule = 0, cap = 0, join = 0;
    std::size_t pathCount = 0;
    float opacity = 1.0f;
    if (!t.readInt(rule) || !readColor(t, s.style.fill) ||
        !readColor(t, s.style.stroke) || !t.readReal(s.style.strokeWidth) || s.style.strokeWidth < 0.0f ||
        !t.readInt(cap) || !t.readInt(join) || !t.readReal(s.style.miterLimit) || !t.readReal(s.style.dash) ||
        !t.readReal(s.style.gap) || !t.readReal(opacity) || !t.readSize(pathCount))
        return false;
    if (rule < 0 || rule > 1 || cap < 0 || cap > 2 || join < 0 || join > 2)
        return false; // a value this version does not know: refuse, never guess
    if (s.style.miterLimit < kMinMiterLimit || s.style.dash < 0.0f || s.style.gap < 0.0f)
        return false;
    s.fillRule = static_cast<ShapeFillRule>(rule);
    s.style.cap = static_cast<StrokeCap>(cap);
    s.style.join = static_cast<StrokeJoin>(join);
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
