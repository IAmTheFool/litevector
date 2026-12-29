// What the Text tool needs besides its session.
#pragma once
#include <string>
#include <string_view>
#include "core/document/drawing.hpp"
#include "core/document/hit_test.hpp"
#include "core/document/node_name.hpp"
#include "core/text/text_shape.hpp"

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

// From the coordinates of a text's layout to the document.
inline Affine textToDocument(const Affine& placement, const TextGeometry& geometry)
{
    return placement.after(Affine::translation({0, -geometry.firstBaseline()}));
}

// The topmost text whose layout box holds the point and that may be edited, or
// 0. The whole box counts, not only the letters' ink.
inline NodeId textAt(const Drawing& drawing, const GlyphOutliner& fonts, Point p, NodeId isolation)
{
    const auto& shapes = drawing.shapes();
    for (std::size_t i = shapes.size(); i-- > 0;)
    {
        const Shape& s = shapes[i];
        const TextObject* text = textOf(s);
        if (!text || !isSelectable(drawing.document(), s.id, isolation))
            continue;
        const auto geometry = fonts.geometry(text->text, text->font);
        const auto back = textToDocument(text->placement, *geometry).inverse();
        if (!back)
            continue;
        const Point q = back->apply(p);
        const Bounds box = geometry->box();
        if (q.x >= box.x0 && q.x <= box.x1 && q.y >= box.y0 && q.y <= box.y1)
            return s.id;
    }
    return 0;
}
