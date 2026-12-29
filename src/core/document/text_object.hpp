// What a text shape was typed as. The shape's paths are the real geometry (they
// are painted, hit, exported and saved like any other), so a document looks the
// same where the font is missing. `outlines` is a fingerprint of those paths:
// once a point is edited it no longer matches, and the shape is just paths.
// Undo brings both back together.
#pragma once
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "core/document/path.hpp"
#include "core/geometry/affine.hpp"
#include "core/text/font_spec.hpp"

inline constexpr std::size_t kMaxTextBytes = 5000;

// Point text: the paths ARE the letters. Area and Path text: the paths are the
// frame the user edits, and `glyphs` (laid into it, or along it) is what shows.
enum class TextFlow : std::uint8_t
{
    Point,
    Area,
    Path,
};

struct TextObject
{
    std::string text; // UTF-8, lines separated by '\n'
    FontSpec font;
    Affine placement;           // from the text (start of the first baseline at 0, 0) to the document
    // Point: outlineHash of the paths made from the above. Area and Path: the key
    // of everything `glyphs` was made from (flow.hpp). Not saved.
    std::uint64_t outlines = 0;
    TextFlow flow = TextFlow::Point;
    double start = 0;         // Path: where the text begins, 0 to 1 along the path
    std::vector<Path> glyphs; // Area and Path: the letters, in the document
    bool overflow = false;    // Area and Path: some of the text did not fit

    friend bool operator==(const TextObject&, const TextObject&) = default;
};

// FNV-1a over the exact bits of every anchor, which the file format keeps.
inline std::uint64_t outlineHash(const std::vector<Path>& paths)
{
    std::uint64_t h = 1469598103934665603ULL;
    const auto add = [&h](std::uint64_t v) { h = (h ^ v) * 1099511628211ULL; };
    for (const Path& path : paths)
    {
        add(path.closed ? 2U : 1U);
        add(path.anchors.size());
        for (const Anchor& a : path.anchors)
            for (const double v : {a.pos.x, a.pos.y, a.in.x, a.in.y, a.out.x, a.out.y})
                add(std::bit_cast<std::uint64_t>(v));
    }
    return h;
}
