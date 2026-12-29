// What the Text tool needs besides its session.
#pragma once
#include <string>
#include <string_view>
#include "core/document/drawing.hpp"
#include "core/document/hit_test.hpp"
#include "core/document/node_name.hpp"
#include "core/text/text_shape.hpp"
#include "core/text/text_view.hpp"

enum class TextKey
{
    Left,
    Right,
    Up,
    Down,
    Home,
    End,
    Backspace,
    Delete,
    Enter,
    SelectAll,
};

// Typed or pasted text as a text object holds it: '\n' between lines, a tab as
// four spaces, no other control characters.
inline std::string cleanText(std::string_view typed)
{
    std::string out;
    for (const char c : typed)
        if (c == '\t')
            out += "    ";
        else if (c == '\n' || (static_cast<unsigned char>(c) >= 0x20 && c != 0x7f))
            out += c;
    return out;
}

// A new text looks like the current style, except that the untouched default
// (white with a dark outline, made for shapes) gives plain black letters.
inline ShapeStyle textStyleFor(const ShapeStyle& current)
{
    if (!(current == ShapeStyle{}))
        return current;
    ShapeStyle s = current;
    s.fill = Paint{Rgba8{0, 0, 0, 255}};
    s.stroke.reset();
    return s;
}

// The topmost text a click at `p` goes into (of those that may be edited), or 0.
inline NodeId textAt(const Drawing& drawing, const GlyphOutliner& fonts, Point p, NodeId isolation)
{
    const auto& shapes = drawing.shapes();
    for (std::size_t i = shapes.size(); i-- > 0;)
    {
        const Shape& s = shapes[i];
        const TextObject* text = textOf(s);
        if (text && isSelectable(drawing.document(), s.id, isolation) && makeTextView(fonts, *text, s)->contains(p))
            return s.id;
    }
    return 0;
}

// The topmost ordinary path whose line is under `p`, to put text in or on, or 0.
inline NodeId pathAt(const Drawing& drawing, Point p, double tolerance, NodeId isolation)
{
    const auto& shapes = drawing.shapes();
    for (std::size_t i = shapes.size(); i-- > 0;)
    {
        const Shape& s = shapes[i];
        if (!s.text.has_value() && isSelectable(drawing.document(), s.id, isolation) && !isClipMask(drawing.document(), s.id) &&
            distanceToPaths(s.subpaths, p) <= tolerance)
            return s.id;
    }
    return 0;
}

// Where along the path a click at `p` starts the text, 0 to 1.
inline double startOn(const Path& path, Point p)
{
    const PathSampler sampler(path);
    return sampler.total() > 0 ? std::clamp(sampler.nearest(p) / sampler.total(), 0.0, 1.0) : 0.0;
}
