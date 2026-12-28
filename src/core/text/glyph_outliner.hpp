// Text as paths, asked for through an interface: core/ never includes
// liteui.hpp, so the code that knows about fonts is handed in from ui/
// (ui/text/liteui_glyph_outliner.hpp).
#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include "core/document/path.hpp"
#include "core/geometry/point.hpp"

struct FontSpec
{
    std::string family;  // empty = the platform's default font
    double size = 72;    // the em size, in document units; 1 or more
    int weight = 400;    // 100 (thin) to 900 (black); 700 is bold
    bool italic = false;
};

// One glyph. Not always one letter: a ligature covers several characters, and
// an accented letter can be two glyphs.
struct PlacedGlyph
{
    std::size_t start = 0;   // byte offset of its first character in the text
    Point origin;            // on the baseline
    double advance = 0;      // how far the pen moves past it
    std::vector<Path> paths; // closed; fill them together with ShapeFillRule::NonZero
};

// Coordinates are in document units with y down, from the top-left corner of the
// text's layout box. Lines break at '\n' only.
struct TextOutlines
{
    std::vector<PlacedGlyph> glyphs; // only those that draw something
    double firstBaseline = 0;        // y of the first line's baseline
};

class GlyphOutliner
{
public:
    GlyphOutliner() = default;
    GlyphOutliner(const GlyphOutliner&) = delete;
    GlyphOutliner& operator=(const GlyphOutliner&) = delete;
    virtual ~GlyphOutliner() = default;

    virtual TextOutlines outline(std::string_view utf8, const FontSpec& font) const = 0;
};
