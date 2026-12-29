// Text as paths, asked for through an interface: core/ never includes
// liteui.hpp, so the code that knows about fonts is handed in from ui/
// (ui/text/liteui_glyph_outliner.hpp).
#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "core/document/path.hpp"
#include "core/geometry/bounds.hpp"
#include "core/geometry/point.hpp"
#include "core/text/font_spec.hpp"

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

// Where the caret goes, in the same coordinates as TextOutlines.
struct CaretBox
{
    double x = 0, y = 0, height = 0;
};

enum class CaretMove
{
    Left,
    Right,
    WordLeft,
    WordRight,
    Up,
    Down,
    LineStart,
    LineEnd,
};

// The layout of one text, for editing it. Positions are byte offsets.
class TextGeometry
{
public:
    TextGeometry() = default;
    TextGeometry(const TextGeometry&) = delete;
    TextGeometry& operator=(const TextGeometry&) = delete;
    virtual ~TextGeometry() = default;

    virtual double firstBaseline() const = 0;
    virtual Bounds box() const = 0; // the layout box, from (0, 0)
    virtual CaretBox caret(std::size_t at) const = 0;
    virtual std::size_t hit(Point p) const = 0;
    virtual std::vector<Bounds> highlight(std::size_t a, std::size_t b) const = 0;
    // Up and Down aim for `preferredX`, so a short line does not lose the column.
    virtual std::size_t move(std::size_t from, CaretMove how, double preferredX) const = 0;
};

class GlyphOutliner
{
public:
    GlyphOutliner() = default;
    GlyphOutliner(const GlyphOutliner&) = delete;
    GlyphOutliner& operator=(const GlyphOutliner&) = delete;
    virtual ~GlyphOutliner() = default;

    virtual TextOutlines outline(std::string_view utf8, const FontSpec& font) const = 0;
    virtual std::unique_ptr<TextGeometry> geometry(std::string_view utf8, const FontSpec& font) const = 0;
};
