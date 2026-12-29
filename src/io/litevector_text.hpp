// The text of a text shape: a prefix before its S or M line,
//   T <text> <family> <size> <weight> <italic> <a> <b> <c> <d> <e> <f>
// with both strings as "<length in bytes> <the bytes>". The paths follow on the
// shape's own lines as for any shape, so no font is needed to open a file.
#pragma once
#include <algorithm>
#include <ostream>
#include <string>
#include "core/document/text_object.hpp"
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

inline void putText(std::ostream& out, const TextObject& t)
{
    out.write("T ", 2);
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
}

// What follows the "T". `outlines` is left for the caller, who has the paths.
inline bool readText(textnum::TokenReader& t, TextObject& out)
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
    return (italic == 0 || italic == 1) && out.font.size >= kMinFontSize && out.font.size <= kMaxFontSize &&
           out.font.weight >= 100 && out.font.weight <= 900;
}
} // namespace litevector::detail
