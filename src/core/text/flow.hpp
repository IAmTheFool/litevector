// Frame text: breaking it into the lines a shape has room for, or setting it
// along a path. Lines break between words; a word wider than the whole frame
// breaks between characters. Text that does not fit is not shown (`overflow`).
#pragma once
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>
#include "core/document/node_name.hpp"
#include "core/document/shape_transform.hpp"
#include "core/text/frame_spans.hpp"
#include "core/text/glyph_outliner.hpp"
#include "core/text/path_sampler.hpp"

// The turn a text placement gives a frame text (its scale reflows instead).
inline Affine textTurn(const Affine& placement)
{
    const double flip = placement.a * placement.d - placement.b * placement.c < 0 ? -1 : 1;
    const double len = std::hypot(placement.a, placement.b);
    if (len == 0)
        return Affine{};
    const double c = flip * placement.a / len, s = flip * placement.b / len;
    return Affine{c, s, -s, c, 0, 0};
}

struct FlowLine
{
    std::size_t start = 0, end = 0; // the bytes on the line
    double x = 0, top = 0;          // in the frame's unturned coordinates
};

struct AreaFlow
{
    std::vector<FlowLine> lines;
    double lineHeight = 0;
    bool overflow = false;
};

inline std::vector<Path> turned(const std::vector<Path>& paths, const Affine& m)
{
    std::vector<Path> out;
    out.reserve(paths.size());
    for (const Path& p : paths)
        out.push_back(transformed(p, m));
    return out;
}

// `frame` is unturned.
inline AreaFlow flowArea(const GlyphOutliner& fonts, const std::string& text, const FontSpec& font,
                         const std::vector<Path>& frame, ShapeFillRule rule)
{
    AreaFlow out;
    out.lineHeight = fonts.geometry("", font)->box().y1;
    const auto bounds = pathsBounds(frame);
    if (!bounds || out.lineHeight <= 0)
    {
        out.overflow = !text.empty();
        return out;
    }
    const FrameSpans spans(frame, rule);
    const auto width = [&](std::size_t a, std::size_t b)
    { return fonts.geometry(std::string_view(text).substr(a, b - a), font)->box().x1; };
    const double slack = 0.01;

    std::size_t pos = 0;
    bool more = true; // a line is still owed: text left, or an empty last line
    double top = bounds->y0;
    while (more && top + out.lineHeight <= bounds->y1 + slack)
    {
        const auto span = spans.widest(top, out.lineHeight);
        const std::size_t newline = text.find('\n', pos);
        const std::size_t stop = newline == std::string::npos ? text.size() : newline;
        std::size_t fit = pos; // the end of what goes on this line
        bool fits = false;
        if (span)
        {
            std::size_t word = text.find_first_not_of(' ', pos);
            if (word >= stop) // nothing but spaces
                fit = stop, fits = true;
            while (word < stop)
            {
                const std::size_t space = std::min(text.find(' ', word), stop);
                if (width(pos, space) > span->width() + slack)
                    break;
                fit = space, fits = true;
                word = text.find_first_not_of(' ', space);
            }
            // A word no line could hold is broken.
            if (!fits && width(pos, std::min(text.find(' ', text.find_first_not_of(' ', pos)), stop)) > bounds->x1 - bounds->x0)
                for (std::size_t next = nextChar(text, pos); next <= stop && width(pos, next) <= span->width() + slack;
                     next = nextChar(text, next))
                {
                    fit = next, fits = true;
                    if (next == stop)
                        break;
                }
        }
        if (!fits)
        {
            top += out.lineHeight * (out.lines.empty() ? 0.25 : 1.0); // a round top: look a little lower
            continue;
        }
        std::size_t end = fit;
        while (end < stop && text[end] == ' ') // spaces hang off the end of their line
            ++end;
        out.lines.push_back(FlowLine{pos, end, span->x0, top});
        top += out.lineHeight;
        more = end < text.size();
        pos = end;
        if (more && text[end] == '\n')
            ++pos; // after a last newline there is still an empty line
    }
    out.overflow = more && pos < text.size();
    return out;
}

// The paths of a text, letter by letter. A mark with no width (an accent, a
// vowel sign) stays with the letter before it.
using Letters = std::vector<std::vector<Path>>;

// Adds a glyph's paths, moved by `place`, to the letters.
inline void addGlyph(Letters& letters, const PlacedGlyph& g, const Affine& place)
{
    if (g.advance > 0 || letters.empty())
        letters.emplace_back();
    for (const Path& p : g.paths)
        letters.back().push_back(transformed(p, place));
}

// One line along a path: newlines read as spaces (the byte positions stay).
inline std::string pathLine(std::string text)
{
    std::replace(text.begin(), text.end(), '\n', ' ');
    return text;
}

inline Letters flowOnPath(const GlyphOutliner& fonts, const std::string& text, const FontSpec& font,
                                    const Path& path, double start, bool& overflow)
{
    overflow = false;
    Letters out;
    const PathSampler sampler(path);
    const TextOutlines laid = fonts.outline(pathLine(text), font);
    const double from = start * sampler.total();
    // An open path ends; a closed one holds one turn.
    const double room = sampler.closed() ? sampler.total() : sampler.total() - from;
    Affine place;
    bool shown = false;
    for (const PlacedGlyph& g : laid.glyphs)
    {
        if (g.advance > 0 || !shown) // a mark with no width rides on the letter before
        {
            const double middle = g.origin.x + g.advance / 2;
            shown = sampler.total() > 0 && middle >= 0 && middle <= room;
            if (!shown)
            {
                overflow = true;
                continue;
            }
            const PathSampler::At at = sampler.at(from + middle);
            place = Affine::translation(at.pos)
                        .after(Affine{at.dir.x, at.dir.y, -at.dir.y, at.dir.x, 0, 0})
                        .after(Affine::translation({-middle, -laid.firstBaseline}));
        }
        addGlyph(out, g, place);
    }
    return out;
}

// Everything a frame text's letters depend on.
inline std::uint64_t frameKey(const Shape& s, const TextObject& t)
{
    std::uint64_t h = outlineHash(s.subpaths);
    const auto add = [&h](std::uint64_t v) { h = (h ^ v) * 1099511628211ULL; };
    for (const char c : t.text)
        add(static_cast<unsigned char>(c));
    add(t.text.size());
    for (const char c : t.font.family)
        add(static_cast<unsigned char>(c));
    const Affine turn = textTurn(t.placement);
    for (const double v : {t.font.size, t.start, turn.a, turn.b})
        add(std::bit_cast<std::uint64_t>(v));
    add(static_cast<std::uint64_t>(t.font.weight) * 8 + (t.font.italic ? 4U : 0U) + static_cast<std::uint64_t>(t.flow));
    add(static_cast<std::uint64_t>(s.fillRule));
    return h;
}

// The letters of a frame text, laid into or along the shape's paths.
inline Letters layFrame(const Shape& s, const TextObject& t, const GlyphOutliner& fonts, bool& overflow)
{
    if (t.flow == TextFlow::Path)
        return flowOnPath(fonts, t.text, t.font, s.subpaths.front(), t.start, overflow);
    const Affine turn = textTurn(t.placement);
    const std::vector<Path> frame = turned(s.subpaths, turn.inverse().value_or(Affine{}));
    const AreaFlow flow = flowArea(fonts, t.text, t.font, frame, s.fillRule);
    overflow = flow.overflow;
    Letters out;
    for (const FlowLine& line : flow.lines)
    {
        const TextOutlines laid = fonts.outline(std::string_view(t.text).substr(line.start, line.end - line.start), t.font);
        const Affine place = turn.after(Affine::translation({line.x, line.top}));
        for (const PlacedGlyph& g : laid.glyphs)
            addGlyph(out, g, place);
    }
    return out;
}

// Lays a frame text's letters out again if anything they depend on changed.
inline bool reflow(Shape& s, const GlyphOutliner& fonts)
{
    if (!s.text.has_value() || s.text->flow == TextFlow::Point || s.subpaths.empty())
        return false;
    TextObject& t = *s.text;
    const std::uint64_t key = frameKey(s, t);
    if (key == t.outlines)
        return false;
    t.outlines = key;
    t.glyphs.clear();
    for (std::vector<Path>& letter : layFrame(s, t, fonts, t.overflow))
        for (Path& p : letter)
            t.glyphs.push_back(std::move(p));
    return true;
}
