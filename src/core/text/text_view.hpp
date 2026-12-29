// Where things are in a text being edited, in document coordinates: the one
// thing the Text tool needs to know about point, area and path text.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "core/document/path_geometry.hpp"
#include "core/text/flow.hpp"

using Quad = std::array<Point, 4>;

class TextView
{
public:
    TextView() = default;
    TextView(const TextView&) = delete;
    TextView& operator=(const TextView&) = delete;
    virtual ~TextView() = default;

    virtual std::pair<Point, Point> caret(std::size_t at) const = 0;
    virtual std::size_t hit(Point p) const = 0;
    virtual std::vector<Quad> highlight(std::size_t a, std::size_t b) const = 0;
    virtual double column(std::size_t at) const = 0; // what Up and Down try to keep
    virtual std::size_t move(std::size_t from, CaretMove how, double column) const = 0;
    virtual bool contains(Point p) const = 0; // a click here is a click in this text
};

inline Quad quadOf(const Affine& m, const Bounds& b)
{
    return {m.apply({b.x0, b.y0}), m.apply({b.x1, b.y0}), m.apply({b.x1, b.y1}), m.apply({b.x0, b.y1})};
}

class PointView final : public TextView
{
public:
    PointView(const GlyphOutliner& fonts, const TextObject& t)
        : geometry_(fonts.geometry(t.text, t.font)),
          toDoc_(t.placement.after(Affine::translation({0, -geometry_->firstBaseline()}))), slack_(t.font.size / 4)
    {
    }
    std::pair<Point, Point> caret(std::size_t at) const override
    {
        const CaretBox c = geometry_->caret(at);
        return {toDoc_.apply({c.x, c.y}), toDoc_.apply({c.x, c.y + c.height})};
    }
    std::size_t hit(Point p) const override
    {
        const auto back = toDoc_.inverse();
        return back ? geometry_->hit(back->apply(p)) : 0;
    }
    std::vector<Quad> highlight(std::size_t a, std::size_t b) const override
    {
        std::vector<Quad> out;
        for (const Bounds& r : geometry_->highlight(a, b))
            out.push_back(quadOf(toDoc_, r));
        return out;
    }
    double column(std::size_t at) const override { return geometry_->caret(at).x; }
    std::size_t move(std::size_t from, CaretMove how, double x) const override { return geometry_->move(from, how, x); }
    bool contains(Point p) const override // the whole layout box, not only the ink
    {
        const auto back = toDoc_.inverse();
        if (!back)
            return false;
        const Point q = back->apply(p);
        const Bounds box = geometry_->box();
        return q.x >= box.x0 - slack_ && q.x <= box.x1 + slack_ && q.y >= box.y0 && q.y <= box.y1;
    }

private:
    std::unique_ptr<TextGeometry> geometry_;
    Affine toDoc_;
    double slack_;
};

inline std::size_t wordStep(const std::string& text, std::size_t at, bool left)
{
    const auto space = [&text](std::size_t i) { return text[i] == ' ' || text[i] == '\n'; };
    if (left)
    {
        while (at > 0 && space(at - 1))
            --at;
        while (at > 0 && !space(at - 1))
            --at;
        return at;
    }
    while (at < text.size() && !space(at))
        ++at;
    while (at < text.size() && space(at))
        ++at;
    return at;
}

class AreaView final : public TextView
{
public:
    AreaView(const GlyphOutliner& fonts, const TextObject& t, const std::vector<Path>& frame, ShapeFillRule rule)
        : text_(t.text), turn_(textTurn(t.placement)), back_(turn_.inverse().value_or(Affine{})),
          frame_(turned(frame, back_)), rule_(rule), flow_(flowArea(fonts, t.text, t.font, frame_, rule))
    {
        for (const FlowLine& line : flow_.lines)
            geometry_.push_back(fonts.geometry(std::string_view(text_).substr(line.start, line.end - line.start), t.font));
    }
    std::pair<Point, Point> caret(std::size_t at) const override
    {
        const Bounds b = caretBox(at);
        return {turn_.apply({b.x0, b.y0}), turn_.apply({b.x0, b.y1})};
    }
    std::size_t hit(Point p) const override
    {
        if (flow_.lines.empty())
            return 0;
        const Point q = back_.apply(p);
        std::size_t line = 0;
        while (line + 1 < flow_.lines.size() && q.y >= flow_.lines[line + 1].top)
            ++line;
        return hitLine(line, q.x);
    }
    std::vector<Quad> highlight(std::size_t a, std::size_t b) const override
    {
        std::vector<Quad> out;
        for (std::size_t i = 0; i < flow_.lines.size(); ++i)
        {
            const FlowLine& l = flow_.lines[i];
            const std::size_t from = std::max(a, l.start), to = std::min(b, l.end);
            if (from < to)
                for (const Bounds& r : geometry_[i]->highlight(from - l.start, to - l.start))
                    out.push_back(quadOf(turn_.after(Affine::translation({l.x, l.top})), r));
        }
        return out;
    }
    double column(std::size_t at) const override { return caretBox(at).x0; }
    std::size_t move(std::size_t from, CaretMove how, double x) const override
    {
        switch (how)
        {
        case CaretMove::Left:
            return prevChar(text_, from);
        case CaretMove::Right:
            return nextChar(text_, from);
        case CaretMove::WordLeft:
            return wordStep(text_, from, true);
        case CaretMove::WordRight:
            return wordStep(text_, from, false);
        default:
            break;
        }
        if (flow_.lines.empty())
            return from;
        const std::size_t line = lineOf(from);
        if (how == CaretMove::LineStart)
            return flow_.lines[line].start;
        if (how == CaretMove::LineEnd)
            return flow_.lines[line].end;
        if (how == CaretMove::Up)
            return line == 0 ? from : hitLine(line - 1, x);
        return line + 1 >= flow_.lines.size() ? from : hitLine(line + 1, x);
    }
    bool contains(Point p) const override { return pathsContain(frame_, rule_, back_.apply(p)); }

private:
    std::size_t lineOf(std::size_t at) const
    {
        std::size_t line = 0;
        while (line + 1 < flow_.lines.size() && flow_.lines[line + 1].start <= at)
            ++line;
        return line;
    }
    std::size_t hitLine(std::size_t i, double x) const
    {
        const FlowLine& l = flow_.lines[i];
        return l.start + geometry_[i]->hit({x - l.x, flow_.lineHeight / 2});
    }
    // In unturned coordinates, zero wide.
    Bounds caretBox(std::size_t at) const
    {
        if (flow_.lines.empty())
        {
            const Bounds b = pathsBounds(frame_).value_or(Bounds{});
            return Bounds{b.x0, b.y0, b.x0, b.y0 + flow_.lineHeight};
        }
        const std::size_t i = lineOf(at);
        const FlowLine& l = flow_.lines[i];
        const CaretBox c = geometry_[i]->caret(std::clamp(at, l.start, l.end) - l.start);
        return Bounds{l.x + c.x, l.top + c.y, l.x + c.x, l.top + c.y + c.height};
    }

    std::string text_;
    Affine turn_, back_;
    std::vector<Path> frame_; // unturned
    ShapeFillRule rule_;
    AreaFlow flow_;
    std::vector<std::unique_ptr<TextGeometry>> geometry_;
};

class OnPathView final : public TextView
{
public:
    OnPathView(const GlyphOutliner& fonts, const TextObject& t, const Path& path)
        : text_(t.text), geometry_(fonts.geometry(pathLine(t.text), t.font)), sampler_(path),
          from_(t.start * sampler_.total()), size_(t.font.size)
    {
    }
    std::pair<Point, Point> caret(std::size_t at) const override
    {
        const PathSampler::At here = sampler_.at(from_ + geometry_->caret(at).x);
        const Point down{-here.dir.y, here.dir.x};
        const double above = geometry_->firstBaseline(), below = geometry_->box().y1 - above;
        return {here.pos - Point{down.x * above, down.y * above}, here.pos + Point{down.x * below, down.y * below}};
    }
    std::size_t hit(Point p) const override
    {
        std::size_t best = 0;
        double score = std::numeric_limits<double>::max();
        for (std::size_t i = 0;; i = nextChar(text_, i))
        {
            const auto c = caret(i);
            const double away = length(Point{(c.first.x + c.second.x) / 2, (c.first.y + c.second.y) / 2} - p);
            if (away < score)
                score = away, best = i;
            if (i >= text_.size())
                return best;
        }
    }
    std::vector<Quad> highlight(std::size_t a, std::size_t b) const override
    {
        std::vector<Quad> out;
        for (std::size_t i = a; i < b; i = nextChar(text_, i))
        {
            const auto from = caret(i), to = caret(nextChar(text_, i));
            out.push_back({from.first, to.first, to.second, from.second});
        }
        return out;
    }
    double column(std::size_t) const override { return 0; }
    std::size_t move(std::size_t from, CaretMove how, double) const override
    {
        switch (how)
        {
        case CaretMove::Left:
            return prevChar(text_, from);
        case CaretMove::Right:
            return nextChar(text_, from);
        case CaretMove::WordLeft:
            return wordStep(text_, from, true);
        case CaretMove::WordRight:
            return wordStep(text_, from, false);
        case CaretMove::LineStart:
            return 0;
        case CaretMove::LineEnd:
            return text_.size();
        default:
            return from; // one line: no up or down
        }
    }
    bool contains(Point p) const override // near the letters
    {
        const auto c = caret(hit(p));
        return length(Point{(c.first.x + c.second.x) / 2, (c.first.y + c.second.y) / 2} - p) <= size_ / 2;
    }

private:
    std::string text_;
    std::unique_ptr<TextGeometry> geometry_;
    PathSampler sampler_;
    double from_, size_;
};

// The view of `t`, whose frame (if it has one) is `frame`.
inline std::unique_ptr<TextView> makeTextView(const GlyphOutliner& fonts, const TextObject& t, const Shape& frame)
{
    if (t.flow == TextFlow::Area)
        return std::make_unique<AreaView>(fonts, t, frame.subpaths, frame.fillRule);
    if (t.flow == TextFlow::Path && !frame.subpaths.empty())
        return std::make_unique<OnPathView>(fonts, t, frame.subpaths.front());
    return std::make_unique<PointView>(fonts, t);
}
