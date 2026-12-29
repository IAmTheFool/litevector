// Making a shape's paths from its text.
#pragma once
#include <utility>
#include <vector>
#include "core/document/shape_transform.hpp"
#include "core/text/glyph_outliner.hpp"

// Gives `s` the paths of `text`. False, with `s` untouched, when the text draws
// nothing (empty, or only spaces).
inline bool setText(Shape& s, const GlyphOutliner& fonts, TextObject text)
{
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
