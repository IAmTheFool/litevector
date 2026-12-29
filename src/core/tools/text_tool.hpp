// The Text tool: a click starts point text (or goes into the text under it), a
// drag on empty canvas makes a text box, a click on a closed path fills it with
// text, a click on an open path (or Alt-click on a closed one) types along it. Every change is applied to the document at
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
#include "core/text/text_view.hpp"
#include "core/tools/tool.hpp"

class TextTool : public Tool
{
public:
    bool editing() const { return editing_; }
    NodeId shape() const { return present_ ? id_ : 0; }
    const std::string& text() const { return object_.text; }
    std::size_t caret() const { return caret_; }
    std::string selectedText() const { return object_.text.substr(from(), to() - from()); }

    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (info.button != PointerButton::Left || !ctx.fonts)
            return;
        sync(ctx);
        if (editing_ && view_->contains(p))
        {
            place(view_->hit(p), info.mods.shift);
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
        if (const NodeId id = pathAt(ctx.drawing, p, ctx.docDistance(kHitTolerance), ctx.isolation()))
        {
            startInPath(ctx, id, p, info.mods.alt);
            return;
        }
        pressing_ = true; // a click or a drag: decided on release
        press_ = drag_ = p;
    }

    void pointerMove(ToolContext&, Point p, const PointerInfo&) override
    {
        if (pressing_)
            drag_ = p, ++preview_;
        else if (dragging_ && editing_)
            place(view_->hit(p), true);
    }
    void pointerUp(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        dragging_ = false;
        if (!std::exchange(pressing_, false))
            return;
        const double least = ctx.docDistance(4);
        if (std::abs(p.x - press_.x) > least && std::abs(p.y - press_.y) > least)
        {
            Shape box;
            Path& path = box.subpaths.emplace_back();
            for (const Point c : {press_, Point{p.x, press_.y}, p, Point{press_.x, p.y}})
                path.anchors.push_back(Anchor{c, {}, {}, false});
            path.closed = true;
            start(ctx, TextFlow::Area, std::move(box), Affine{});
        }
        else
            start(ctx, TextFlow::Point, Shape{}, Affine::translation(press_));
    }
    void cancel(ToolContext&) override
    {
        dragging_ = pressing_ = false;
        ++preview_;
    }
    void finish(ToolContext&) override
    {
        pressing_ = false;
        end();
    }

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
        object_ = *object;
        frame_ = *s;
        ctx.selection.set({id});
        revision_ = ctx.drawing.revision();
        relayout(ctx);
        place(view_->hit(p), false);
    }

    // Replaces the selected part (or inserts at the caret).
    void type(ToolContext& ctx, std::string_view typed)
    {
        sync(ctx);
        if (!editing_)
            return;
        std::string add = cleanText(typed);
        const std::size_t room = kMaxTextBytes - std::min(kMaxTextBytes, object_.text.size() - (to() - from()));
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
        object_.text.replace(at, to() - at, add);
        caret_ = anchor_ = at + add.size();
        apply(ctx);
    }

    // A key that edits or moves (text_tool_keys.hpp).
    void key(ToolContext& ctx, TextKey k, bool shift, bool ctrl);

    // Changes the font of the text being edited.
    void setFont(ToolContext& ctx, const FontSpec& font)
    {
        sync(ctx);
        if (!editing_ || font == object_.font)
            return;
        object_.font = font;
        apply(ctx);
    }
    const FontSpec& font() const { return object_.font; }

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
        const bool same = object->text == object_.text && object->font == object_.font &&
                          object->placement == object_.placement &&
                          (object->flow == TextFlow::Point || s->subpaths == frame_.subpaths);
        frame_ = *s;
        if (same)
            return; // only its look changed
        object_ = *object;
        relayout(ctx);
        place(std::min(caret_, object_.text.size()), false);
    }

    void overlay(ToolOverlay& o) const override
    {
        if (pressing_)
            o.marquee = Bounds{std::min(press_.x, drag_.x), std::min(press_.y, drag_.y), std::max(press_.x, drag_.x),
                               std::max(press_.y, drag_.y)};
        if (!editing_ || !view_)
            return;
        o.textCaret = view_->caret(caret_);
        o.textSelection = view_->highlight(from(), to());
        o.textInFrame = object_.flow != TextFlow::Point;
    }
    unsigned previewRevision() const override { return preview_; }

private:
    std::size_t from() const { return std::min(caret_, anchor_); }
    std::size_t to() const { return std::max(caret_, anchor_); }

    // A session for a text that is not in the document yet. `frame` holds the
    // path of an Area or Path text.
    void start(ToolContext& ctx, TextFlow flow, Shape frame, const Affine& placement)
    {
        editing_ = true;
        object_ = TextObject{};
        object_.font = ctx.font;
        object_.flow = flow;
        object_.placement = placement;
        frame_ = std::move(frame);
        style_ = textStyleFor(ctx.style);
        ctx.selection.clear();
        revision_ = ctx.drawing.revision();
        relayout(ctx);
        place(0, false);
    }

    // The path `id` becomes the frame of a text (once something is typed).
    void startInPath(ToolContext& ctx, NodeId id, Point p, bool along)
    {
        const Shape* s = ctx.drawing.find(id);
        if (!s || s->subpaths.empty())
            return;
        const bool onPath = along || !s->subpaths.front().closed;
        Shape frame = *s;
        const double start = onPath ? startOn(s->subpaths.front(), p) : 0;
        this->start(ctx, onPath ? TextFlow::Path : TextFlow::Area, std::move(frame), Affine{});
        id_ = id;
        object_.start = start;
        relayout(ctx);
    }

    void relayout(const ToolContext& ctx) { view_ = makeTextView(*ctx.fonts, object_, frame_); }

    void place(std::size_t at, bool extend)
    {
        caret_ = at;
        if (!extend)
            anchor_ = at;
        column_.reset();
        ++preview_;
    }

    // Writes object_ into the document.
    void apply(ToolContext& ctx)
    {
        Drawing& d = ctx.drawing;
        if (merge_ && d.revision() == revision_)
            d.undo(); // take back our last step; the one below replaces it
        const unsigned before = d.revision();
        const Shape* old = id_ ? d.find(id_) : nullptr;
        Shape next = old ? *old : frame_;
        if (!old || !old->text) // a new shape, or a plain path becoming a frame
        {
            if (!id_)
                style_ = textStyleFor(ctx.style);
            next.style = style_;
        }
        const bool draws = setText(next, *ctx.fonts, object_);
        if (old && draws)
            d.replaceShapes({next});
        else if (old && isFrameText(*old)) // emptied: the path stays, as a plain path
        {
            next.text.reset();
            d.replaceShapes({next});
        }
        else if (old && old->text)
            d.removeShapes({id_});
        else if (!old && draws)
            id_ = d.addShape(std::move(next), ctx.insertParent());
        present_ = draws && id_ != 0;
        if (present_)
            ctx.selection.set({id_});
        else
            ctx.selection.clear();
        merge_ = d.revision() != before;
        revision_ = d.revision();
        relayout(ctx);
        column_.reset();
        ++preview_;
    }

    void end()
    {
        if (!editing_)
            return;
        editing_ = present_ = merge_ = dragging_ = false;
        id_ = 0;
        object_ = TextObject{};
        frame_ = Shape{};
        caret_ = anchor_ = 0;
        view_.reset();
        ++preview_;
    }

    bool editing_ = false, present_ = false, merge_ = false, dragging_ = false, pressing_ = false;
    NodeId id_ = 0; // kept while the text is emptied, so undoing that finds it
    TextObject object_; // what is being typed (its caches unused)
    Shape frame_;       // the frame of an Area or Path text
    ShapeStyle style_;
    Point press_, drag_;
    std::size_t caret_ = 0, anchor_ = 0;
    std::optional<double> column_;
    unsigned revision_ = 0, preview_ = 0;
    std::unique_ptr<TextView> view_;
};

#include "core/tools/text_tool_keys.hpp"
