#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "io/text_numbers.hpp"

// The .litevector file: the page size and the shape list as plain
// whitespace-separated text, one shape per block:
//   LITEVECTOR1
//   <width> <height>
//   <shapeCount>
//   <group> <closed> <hasFill> <r> <g> <b> <a> <hasStroke> <r> <g> <b> <a> <strokeWidth> <cap> <join> <opacity> <anchorCount>
//   <x> <y> <inX> <inY> <outX> <outY> <smooth>
//   ...
// repeated per shape (one anchor line per anchor). Coordinates are in document
// units, the handles are offsets from their anchor. Numbers are written in the
// shortest form that reads back as exactly the same number, the same way on every
// machine (see io/text_numbers.hpp). The format is documented in
// docs/file-format.md. Depends on core/ only.
namespace litevector
{
// The version written, and the oldest still read. A file says which one it is in
// its first word, "LITEVECTOR" and the number.
inline constexpr int kOldestVersion = 1;
inline constexpr int kCurrentVersion = 1;

namespace detail
{
inline constexpr std::string_view kMagicPrefix = "LITEVECTOR";

// The version a magic word names, or 0 when it is not one: "LITEVECTOR" and the
// number written plainly (no sign, no leading zero, no other text).
//
// A released version never changes. When the layout changes, raise
// kCurrentVersion, add a table of what each version has (a version-to-features
// function, so reading code asks "does this version have X?") and keep reading every older one; never test "is
// this the current version".
inline int versionOf(std::string_view magic)
{
    if (magic.size() <= kMagicPrefix.size() || magic.substr(0, kMagicPrefix.size()) != kMagicPrefix)
        return 0;
    const std::string_view digits = magic.substr(kMagicPrefix.size());
    if (digits.size() > 4 || digits[0] == '0')
        return 0;
    int version = 0;
    for (char c : digits)
    {
        if (c < '0' || c > '9')
            return 0;
        version = version * 10 + (c - '0');
    }
    return version;
}

inline void putColor(std::ostream& out, const std::optional<Rgba8>& c)
{
    const Rgba8 v = c.value_or(Rgba8{0, 0, 0, 255});
    textnum::putInt(out, c ? 1 : 0);
    for (const int channel : {v.r, v.g, v.b, v.a})
    {
        out.put(' ');
        textnum::putInt(out, channel);
    }
}

// Writes the whole document: the one body behind every write().
inline void writeDocument(std::ostream& out, int width, int height, const std::vector<Shape>& shapes)
{
    out.write(kMagicPrefix.data(), static_cast<std::streamsize>(kMagicPrefix.size()));
    textnum::putInt(out, kCurrentVersion);
    out.put('\n');
    textnum::putInt(out, width);
    out.put(' ');
    textnum::putInt(out, height);
    out.put('\n');
    textnum::putSize(out, shapes.size());
    out.put('\n');
    for (const Shape& s : shapes)
    {
        textnum::putInt(out, s.group);
        out.put(' ');
        textnum::putInt(out, static_cast<int>(s.fillRule));
        out.put(' ');
        putColor(out, s.style.fill);
        out.put(' ');
        putColor(out, s.style.stroke);
        out.put(' ');
        textnum::putReal(out, s.style.strokeWidth);
        out.put(' ');
        textnum::putInt(out, static_cast<int>(s.style.cap));
        out.put(' ');
        textnum::putInt(out, static_cast<int>(s.style.join));
        out.put(' ');
        textnum::putReal(out, s.style.opacity);
        out.put(' ');
        textnum::putSize(out, s.subpaths.size());
        out.put('\n');
        for (const Path& path : s.subpaths)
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
                textnum::putInt(out, a.smooth ? 1 : 0);
                out.put('\n');
            }
        }
    }
}
} // namespace detail

// A drawing, or a snapshot of one (what a worker thread writes, see
// Drawing::snapshot): the same bytes either way.
inline void write(std::ostream& out, const Drawing& drawing)
{
    detail::writeDocument(out, drawing.width(), drawing.height(), drawing.shapes());
}
inline void write(std::ostream& out, const DrawingSnapshot& snapshot)
{
    detail::writeDocument(out, snapshot.page.width, snapshot.page.height, snapshot.page.shapes);
}
} // namespace litevector
