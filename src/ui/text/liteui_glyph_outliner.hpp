// The GlyphOutliner that asks liteui (Pango on Linux, DirectWrite on Windows).
// Use it on the UI thread.
#pragma once
#include <algorithm>
#include <memory>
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
        const liteui_text::TextLayout layout(std::string(utf8), toFont(spec));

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

    std::unique_ptr<TextGeometry> geometry(std::string_view utf8, const FontSpec& spec) const override
    {
        return std::make_unique<Geometry>(std::string(utf8), toFont(spec));
    }

private:
    class Geometry final : public TextGeometry
    {
    public:
        Geometry(const std::string& text, const liteui_text::TextFont& font) : layout_(text, font) {}

        double firstBaseline() const override
        {
            return layout_.lines().empty() ? 0.0 : static_cast<double>(layout_.lines().front().baseline);
        }
        Bounds box() const override
        {
            return Bounds{0, 0, static_cast<double>(layout_.width()), static_cast<double>(layout_.height())};
        }
        CaretBox caret(std::size_t at) const override
        {
            const auto r = layout_.caretRect({at, false});
            return CaretBox{r.x, r.y, r.height};
        }
        std::size_t hit(Point p) const override
        {
            return layout_.hitTest(static_cast<float>(p.x), static_cast<float>(p.y)).index;
        }
        std::vector<Bounds> highlight(std::size_t a, std::size_t b) const override
        {
            std::vector<Bounds> out;
            for (const auto& r : layout_.selectionRects(a, b))
                out.push_back(Bounds{r.x, r.y, r.x + r.width, r.y + r.height});
            return out;
        }
        std::size_t move(std::size_t from, CaretMove how, double preferredX) const override
        {
            const liteui_text::TextPosition at{from, false};
            const float x = static_cast<float>(preferredX);
            switch (how)
            {
            case CaretMove::Left:
                return layout_.previous(at).index;
            case CaretMove::Right:
                return layout_.next(at).index;
            case CaretMove::WordLeft:
                return layout_.previousWord(at).index;
            case CaretMove::WordRight:
                return layout_.nextWord(at).index;
            case CaretMove::Up:
                return layout_.moveLines(at, -1, x).index;
            case CaretMove::Down:
                return layout_.moveLines(at, 1, x).index;
            case CaretMove::LineStart:
                return layout_.lineHome(at).index;
            case CaretMove::LineEnd:
                return layout_.lineEnd(at).index;
            }
            return from;
        }

    private:
        liteui_text::TextLayout layout_;
    };

    static liteui_text::TextFont toFont(const FontSpec& spec)
    {
        liteui_text::TextFont font;
        font.family = spec.family;
        font.size = static_cast<float>(spec.size);
        font.weight = static_cast<FontWeight>(std::clamp(spec.weight, 100, 900));
        font.style = spec.italic ? FontStyle::Italic : FontStyle::Normal;
        return font;
    }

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
