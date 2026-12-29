// Making a shape's paths, or a frame's letters, from its text.
#pragma once
#include <utility>
#include <vector>
#include "core/text/flow.hpp"

// Gives `s` the text. Point text replaces the paths; a frame text keeps them as
// its frame. False, with `s` untouched, when there is nothing to hold: point
// text that draws nothing (empty, or only spaces), or a frame text with no text.
inline bool setText(Shape& s, const GlyphOutliner& fonts, TextObject text)
{
    if (text.flow != TextFlow::Point)
    {
        if (text.text.empty() || s.subpaths.empty())
            return false;
        text.outlines = 0;
        s.text = std::move(text);
        reflow(s, fonts);
        return true;
    }
    const TextOutlines laid = fonts.outline(text.text, text.font);
    const Affine place = text.placement.after(Affine::translation({0, -laid.firstBaseline}));
    std::vector<Path> paths;
    for (const PlacedGlyph& glyph : laid.glyphs)
        for (const Path& path : glyph.paths)
            paths.push_back(transformed(path, place));
    if (paths.empty())
        return false;
    s.subpaths = std::move(paths);
    s.fillRule = ShapeFillRule::NonZero;
    s.live.reset();
    text.outlines = outlineHash(s.subpaths);
    s.text = std::move(text);
    return true;
}
