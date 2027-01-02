// The text of a text shape: a prefix before its S or M line,
//   T <text> <family> <size> <weight> <italic> <a> <b> <c> <d> <e> <f>
// with both strings as "<length in bytes> <the bytes>". A frame text has F
// instead, and after <f>: <flow> <start> <overflow> <count> and that many paths,
// its letters. The shape's own paths follow on its lines as for any shape, so
// no font is needed to open a file.
#pragma once
#include <algorithm>
#include <ostream>
#include <string>
#include "core/document/text_object.hpp"
#include "io/litevector_read_shape.hpp"
#include "io/text_numbers.hpp"

namespace litevector::detail
{
inline constexpr std::size_t kMaxFamilyBytes = 256;

inline void putString(std::ostream& out, const std::string& s)
{
    textnum::putSize(out, s.size());
    out.put(' ');
    out.write(s.data(), static_cast<std::streamsize>(s.size()));
}

inline void putPath(std::ostream& out, const Path& path)
{
    textnum::putInt(out, path.closed ? 1 : 0);
    out.put(' ');
    textnum::putSize(out, path.anchors.size());
    out.put('\n');
    for (const Anchor& a : path.anchors)
    {
        for (const double v : {a.pos.x, a.pos.y, a.in.x, a.in.y, a.out.x, a.out.y})
        {
            textnum::putReal(out, v);
            out.put(' ');
        }
        const bool rounded = a.radius > 0;
        textnum::putInt(out, (a.smooth ? 1 : 0) + (rounded ? 2 : 0));
        if (rounded) // anchors without a live corner are written as they always were
        {
            out.put(' ');
            textnum::putReal(out, a.radius);
            out.put(' ');
            textnum::putInt(out, static_cast<int>(a.corner) + 1);
        }
        out.put('\n');
    }
}

inline void putText(std::ostream& out, const TextObject& t)
{
    out.write(t.flow == TextFlow::Point ? "T " : "F ", 2);
    putString(out, t.text);
    out.put(' ');
    putString(out, t.font.family);
    out.put(' ');
    textnum::putReal(out, t.font.size);
    out.put(' ');
    textnum::putInt(out, t.font.weight);
    out.put(' ');
    textnum::putInt(out, t.font.italic ? 1 : 0);
    for (const double v : {t.placement.a, t.placement.b, t.placement.c, t.placement.d, t.placement.e, t.placement.f})
    {
        out.put(' ');
        textnum::putReal(out, v);
    }
    out.put(' ');
    if (t.flow == TextFlow::Point)
        return;
    textnum::putInt(out, static_cast<int>(t.flow));
    out.put(' ');
    textnum::putReal(out, t.start);
    out.put(' ');
    textnum::putInt(out, t.overflow ? 1 : 0);
    out.put(' ');
    textnum::putSize(out, t.glyphs.size());
    for (const Path& path : t.glyphs)
    {
        out.put(' ');
        putPath(out, path);
    }
    out.put(' ');
}

// What follows the "T" or "F". `outlines` is left for the caller, who has the
// paths.
inline bool readText(textnum::TokenReader& t, TextObject& out, bool framed)
{
    const auto readString = [&t](std::string& s, std::size_t most, bool lines)
    {
        std::size_t n = 0;
        return t.readSize(n) && n <= most && t.readBytes(n, s) &&
               std::none_of(s.begin(), s.end(), [lines](char c)
                            { return (static_cast<unsigned char>(c) < 0x20 && !(lines && c == '\n')) || c == 0x7f; });
    };
    int italic = 0;
    Affine& m = out.placement;
    if (!readString(out.text, kMaxTextBytes, true) || !readString(out.font.family, kMaxFamilyBytes, false) ||
        !t.readReal(out.font.size) || !t.readInt(out.font.weight) || !t.readInt(italic) || !t.readReal(m.a) ||
        !t.readReal(m.b) || !t.readReal(m.c) || !t.readReal(m.d) || !t.readReal(m.e) || !t.readReal(m.f))
        return false;
    out.font.italic = italic == 1;
    if ((italic != 0 && italic != 1) || out.font.size < kMinFontSize || out.font.size > kMaxFontSize ||
        out.font.weight < 100 || out.font.weight > 900)
        return false;
    if (!framed)
        return true;
    int flow = 0, overflow = 0;
    std::size_t count = 0;
    if (!t.readInt(flow) || !t.readReal(out.start) || !t.readInt(overflow) || !t.readSize(count) || flow < 1 || flow > 2 ||
        out.start < 0 || out.start > 1 || overflow < 0 || overflow > 1)
        return false;
    out.flow = static_cast<TextFlow>(flow);
    out.overflow = overflow == 1;
    for (std::size_t i = 0; i < count; ++i) // no reserve: a lying count just runs out of file
        if (!readPath(t, out.glyphs.emplace_back()))
            return false;
    return true;
}
} // namespace litevector::detail
