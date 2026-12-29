// The Text tool: a click starts point text (or goes into the text under it),
// typing changes it, a drag selects. Every change is applied to the document at
// once, and the changes of one session are merged into one undo step: the tool
// takes its own last step back and makes the new one. When something else has
// changed the document in between (a color, say), a new step starts.
#pragma once
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include "core/text/text_edit.hpp"
#include "core/tools/tool.hpp"

class TextTool : public Tool
{
public:
    bool editing() const { return editing_; }
    NodeId shape() const { return present_ ? id_ : 0; }
    const std::string& text() const { return text_; }
    std::size_t caret() const { return caret_; }
    std::string selectedText() const { return text_.substr(from(), to() - from()); }

    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (info.button != PointerButton::Left || !ctx.fonts)
            return;
        sync(ctx);
        if (editing_ && contains(p))
        {
            place(hitAt(p), info.mods.shift);
            dragging_ = true;
            return;
        }
        end();
        if (const NodeId id = textAt(ctx.drawing, *ctx.fonts, p, ctx.isolation()))
        {
            edit(ctx, id, p);
            dragging_ = editing_;
            return;
        }
        if (ctx.insertParent() == 0)
            return;
        editing_ = true;
        text_.clear();
        font_ = ctx.font;
        placement_ = Affine::translation(p);
        style_ = textStyleFor(ctx.style);
        ctx.selection.clear();
        revision_ = ctx.drawing.revision();
        relayout(ctx);
        place(0, false);
    }

    void pointerMove(ToolContext&, Point p, const PointerInfo&) override
    {
        if (dragging_ && editing_)
            place(hitAt(p), true);
    }
    void pointerUp(ToolContext&, Point, const PointerInfo&) override { dragging_ = false; }
    void cancel(ToolContext&) override { dragging_ = false; }
    void finish(ToolContext&) override { end(); }

    // Goes into the text shape `id`, with the caret at `p`.
    void edit(ToolContext& ctx, NodeId id, Point p)
    {
        const Shape* s = ctx.drawing.find(id);
        const TextObject* object = s ? textOf(*s) : nullptr;
        if (!object || !ctx.fonts || !ctx.pickable(id))
            return;
        editing_ = present_ = true;
        id_ = id;
        merge_ = false;
        load(*object, s->style);
        ctx.selection.set({id});
        revision_ = ctx.drawing.revision();
        relayout(ctx);
        place(hitAt(p), false);
    }

    // Replaces the selected part (or inserts at the caret).
    void type(ToolContext& ctx, std::string_view typed)
    {
        sync(ctx);
        if (!editing_)
            return;
        std::string add = cleanText(typed);
        const std::size_t room = kMaxTextBytes - std::min(kMaxTextBytes, text_.size() - (to() - from()));
        if (add.size() > room)
        {
            std::size_t n = room;
            while (n > 0 && isUtf8Continuation(add[n]))
                --n;
            add.resize(n);
        }
        if (add.empty() && from() == to())
            return;
        const std::size_t at = from();
        text_.replace(at, to() - at, add);
        caret_ = anchor_ = at + add.size();
        apply(ctx);
    }

    void key(ToolContext& ctx, TextKey k, bool shift, bool ctrl)
    {
        sync(ctx);
        if (!editing_)
            return;
        switch (k)
        {
        case TextKey::Enter:
            type(ctx, "\n");
            return;
        case TextKey::Backspace:
        case TextKey::Delete:
            if (from() == to()) // one character back (so a mark comes off its letter), or one cluster on
                anchor_ = k == TextKey::Backspace ? prevChar(text_, caret_) : geometry_->move(caret_, CaretMove::Right, 0);
            type(ctx, "");
            return;
        case TextKey::SelectAll:
            anchor_ = 0;
            caret_ = text_.size();
            ++preview_;
            return;
        case TextKey::Up:
        case TextKey::Down:
        {
            if (preferredX_ < 0)
                preferredX_ = geometry_->caret(caret_).x;
            const double x = preferredX_;
            place(geometry_->move(caret_, k == TextKey::Up ? CaretMove::Up : CaretMove::Down, x), shift);
            preferredX_ = x;
            return;
        }
        case TextKey::Left:
        case TextKey::Right:
        {
            const bool left = k == TextKey::Left;
            if (!shift && from() != to()) // a selection collapses to its end that way
                place(left ? from() : to(), false);
            else
                place(geometry_->move(caret_, left ? (ctrl ? CaretMove::WordLeft : CaretMove::Left)
                                                   : (ctrl ? CaretMove::WordRight : CaretMove::Right), 0),
                      shift);
            return;
        }
        case TextKey::Home:
        case TextKey::End:
            place(geometry_->move(caret_, k == TextKey::Home ? CaretMove::LineStart : CaretMove::LineEnd, 0), shift);
            return;
        }
    }

    // Changes the font of the text being edited.
    void setFont(ToolContext& ctx, const FontSpec& font)
    {
        sync(ctx);
        if (!editing_ || font == font_)
            return;
        font_ = font;
        apply(ctx);
    }
    const FontSpec& font() const { return font_; }

    // Catches up with changes made by others (undo, the Layers panel, a new
    // document). Cheap when there are none.
    void sync(ToolContext& ctx)
    {
        if (!editing_)
            return;
        const bool changed = ctx.drawing.revision() != revision_;
        if (present_ ? !ctx.selection.has(id_) : (changed || !ctx.selection.empty()))
            return end();
        if (!changed)
            return;
        const Shape* s = ctx.drawing.find(id_);
        const TextObject* object = s ? textOf(*s) : nullptr;
        if (!object || !ctx.pickable(id_))
            return end();
        merge_ = false;
        revision_ = ctx.drawing.revision();
        if (object->text == text_ && object->font == font_ && object->placement == placement_)
            return; // only its look changed
        load(*object, s->style);
        relayout(ctx);
        place(std::min(caret_, text_.size()), false);
    }

    void overlay(ToolOverlay& o) const override
    {
        if (!editing_ || !geometry_)
            return;
        const Affine m = toDocument();
        const CaretBox c = geometry_->caret(caret_);
        o.textCaret = std::pair{m.apply({c.x, c.y}), m.apply({c.x, c.y + c.height})};
        for (const Bounds& b : geometry_->highlight(from(), to()))
            o.textSelection.push_back({m.apply({b.x0, b.y0}), m.apply({b.x1, b.y0}), m.apply({b.x1, b.y1}), m.apply({b.x0, b.y1})});
    }
    unsigned previewRevision() const override { return preview_; }

private:
    std::size_t from() const { return std::min(caret_, anchor_); }
    std::size_t to() const { return std::max(caret_, anchor_); }

    void load(const TextObject& object, const ShapeStyle& style)
    {
        text_ = object.text;
        font_ = object.font;
        placement_ = object.placement;
        style_ = style;
    }

    void relayout(const ToolContext& ctx) { geometry_ = ctx.fonts->geometry(text_, font_); }

    Affine toDocument() const { return textToDocument(placement_, *geometry_); }

    std::size_t hitAt(Point p) const
    {
        const auto back = toDocument().inverse();
        return back ? geometry_->hit(back->apply(p)) : caret_;
    }

    bool contains(Point p) const
    {
        const auto back = toDocument().inverse();
        if (!back)
            return false;
        const Point q = back->apply(p);
        const Bounds box = geometry_->box();
        const double slack = font_.size / 4; // the box of an empty line has no width
        return q.x >= box.x0 - slack && q.x <= box.x1 + slack && q.y >= box.y0 && q.y <= box.y1;
    }

    void place(std::size_t at, bool extend)
    {
        caret_ = at;
        if (!extend)
            anchor_ = at;
        preferredX_ = -1;
        ++preview_;
    }

    // Writes text_ and font_ into the document.
    void apply(ToolContext& ctx)
    {
        Drawing& d = ctx.drawing;
        if (merge_ && d.revision() == revision_)
            d.undo(); // take back our last step; the one below replaces it
        const unsigned before = d.revision();
        const Shape* old = present_ || id_ ? d.find(id_) : nullptr;
        Shape next = old ? *old : Shape{};
        if (!old)
            next.style = style_;
        const bool draws = setText(next, *ctx.fonts, TextObject{text_, font_, placement_, 0});
        if (old && draws)
            d.replaceShapes({next});
        else if (old)
            d.removeShapes({id_});
        else if (draws)
            id_ = d.addShape(std::move(next), ctx.insertParent());
        present_ = draws && id_ != 0;
        if (present_)
            ctx.selection.set({id_});
        else
            ctx.selection.clear();
        merge_ = d.revision() != before;
        revision_ = d.revision();
        relayout(ctx);
        preferredX_ = -1;
        ++preview_;
    }

    void end()
    {
        if (!editing_)
            return;
        editing_ = present_ = merge_ = dragging_ = false;
        id_ = 0;
        text_.clear();
        caret_ = anchor_ = 0;
        geometry_.reset();
        ++preview_;
    }

    bool editing_ = false, present_ = false, merge_ = false, dragging_ = false;
    NodeId id_ = 0; // kept while the text is emptied, so undoing that finds it
    std::string text_;
    FontSpec font_;
    Affine placement_;
    ShapeStyle style_;
    std::size_t caret_ = 0, anchor_ = 0;
    double preferredX_ = -1;
    unsigned revision_ = 0, preview_ = 0;
    std::unique_ptr<TextGeometry> geometry_;
};
