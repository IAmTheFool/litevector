// The GlyphOutliner that asks liteui (Pango on Linux, DirectWrite on Windows).
// Use it on the UI thread.
#pragma once
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include "core/text/glyph_outliner.hpp"
#include "core/text/outline_builder.hpp"
#include "liteui.hpp"

class LiteUiGlyphOutliner final : public GlyphOutliner
{
public:
    TextOutlines outline(std::string_view utf8, const FontSpec& spec) const override
    {
        liteui_text::TextFont font;
        font.family = spec.family;
        font.size = static_cast<float>(spec.size);
        font.weight = static_cast<FontWeight>(std::clamp(spec.weight, 100, 900));
        font.style = spec.italic ? FontStyle::Italic : FontStyle::Normal;
        const liteui_text::TextLayout layout(std::string(utf8), font);

        TextOutlines result;
        if (!layout.lines().empty())
            result.firstBaseline = static_cast<double>(layout.lines().front().baseline);
        OutlineBuilder builder;
        for (const liteui_text::GlyphOutline& glyph : layout.outlines())
        {
            for (const liteui_text::OutlineSegment& s : glyph.segments)
                add(builder, s);
            PlacedGlyph placed{glyph.start, Point{glyph.x, glyph.y}, glyph.advance, builder.take()};
            if (!placed.paths.empty())
                result.glyphs.push_back(std::move(placed));
        }
        return result;
    }

private:
    static void add(OutlineBuilder& builder, const liteui_text::OutlineSegment& s)
    {
        using Kind = liteui_text::OutlineSegment::Kind;
        switch (s.kind)
        {
        case Kind::Move:
            builder.moveTo(Point{s.x, s.y});
            break;
        case Kind::Line:
            builder.lineTo(Point{s.x, s.y});
            break;
        case Kind::Cubic:
            builder.cubicTo(Point{s.c1x, s.c1y}, Point{s.c2x, s.c2y}, Point{s.x, s.y});
            break;
        case Kind::Close:
            builder.close();
            break;
        }
    }
};
