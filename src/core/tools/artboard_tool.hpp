#pragma once
// The Artboard tool: drag on empty canvas to make an artboard, drag inside one
// to move it, drag a handle to resize it. A click makes it the active one. The
// artwork stays where it is. Nothing changes until the pointer is released, so
// each gesture is one undo step.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "core/tools/select_handles.hpp"
#include "core/tools/snap_session.hpp"

class ArtboardTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (info.button != PointerButton::Left)
            return;
        const Document& doc = ctx.drawing.document();
        index_ = artboardIndex(doc, ctx.scope.artboard);
        handle_ = boxhandle::hit(artboardBounds(doc.artboards[index_]), docPos, ctx.docDistance(1.0));
        if (handle_ == BoxHandle::Rotate) // artboards do not turn
            handle_ = BoxHandle::None;
        if (handle_ != BoxHandle::None)
            mode_ = Mode::Resize;
        else if (const auto at = artboardAt(doc, docPos, index_))
        {
            index_ = *at;
            ctx.scope.artboard = index_;
            mode_ = Mode::Move;
        }
        else
            mode_ = Mode::Create;
        original_ = doc.artboards[index_];
        // What moves must not snap to itself.
        snap_.begin(ctx, {}, mode_ == Mode::Create ? kNoArtboard : index_);
        start_ = mode_ == Mode::Create ? snap_.point(docPos) : docPos;
        ++revision_;
    }

    void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (mode_ == Mode::None)
            return;
        if (!preview_ && distance(start_, docPos) < ctx.docDistance(kDragThreshold))
            return;
        switch (mode_)
        {
        case Mode::Create: preview_ = created(snap_.point(docPos), info.mods.shift); break;
        case Mode::Move: preview_ = moved(docPos); break;
        case Mode::Resize: preview_ = resized(snap_.point(docPos)); break;
        case Mode::None: break;
        }
        ++revision_;
    }

    void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        pointerMove(ctx, docPos, info);
        if (preview_)
            commit(ctx, *preview_);
        reset();
    }

    void cancel(ToolContext&) override { reset(); }

    void overlay(ToolOverlay& out) const override
    {
        if (preview_)
            out.artboard = artboardBounds(*preview_);
        if (mode_ != Mode::None)
            out.snapMarks = snap_.marks();
    }
    unsigned previewRevision() const override { return revision_ + snap_.revision(); }

private:
    enum class Mode
    {
        None,
        Create,
        Move,
        Resize,
    };

    static int whole(double v)
    {
        return static_cast<int>(std::lround(std::clamp(v, -double{kMaxArtboardPos}, double{kMaxArtboardPos})));
    }
    static Artboard between(Artboard a, double x0, double y0, double x1, double y1)
    {
        a.x = whole(std::min(x0, x1));
        a.y = whole(std::min(y0, y1));
        a.width = std::clamp(whole(std::max(x0, x1)) - a.x, kMinPageSize, kMaxPageSize);
        a.height = std::clamp(whole(std::max(y0, y1)) - a.y, kMinPageSize, kMaxPageSize);
        return a;
    }

    Artboard created(Point to, bool square) const
    {
        if (square)
        {
            const double side = std::max(std::fabs(to.x - start_.x), std::fabs(to.y - start_.y));
            to = {start_.x + std::copysign(side, to.x - start_.x), start_.y + std::copysign(side, to.y - start_.y)};
        }
        return between({}, start_.x, start_.y, to.x, to.y);
    }
    Artboard moved(Point to)
    {
        const Point by = snap_.moved(artboardBounds(original_), to - start_);
        Artboard a = original_;
        a.x = whole(original_.x + by.x);
        a.y = whole(original_.y + by.y);
        return a;
    }
    // The dragged side or corner follows the pointer; the rest stays.
    Artboard resized(Point to) const
    {
        Bounds b = artboardBounds(original_);
        const auto is = [this](BoxHandle a, BoxHandle c, BoxHandle d)
        { return handle_ == a || handle_ == c || handle_ == d; };
        if (is(BoxHandle::NW, BoxHandle::W, BoxHandle::SW))
            b.x0 = std::min(to.x, b.x1 - 1);
        if (is(BoxHandle::NE, BoxHandle::E, BoxHandle::SE))
            b.x1 = std::max(to.x, b.x0 + 1);
        if (is(BoxHandle::NW, BoxHandle::N, BoxHandle::NE))
            b.y0 = std::min(to.y, b.y1 - 1);
        if (is(BoxHandle::SW, BoxHandle::S, BoxHandle::SE))
            b.y1 = std::max(to.y, b.y0 + 1);
        return between(original_, b.x0, b.y0, b.x1, b.y1);
    }

    void commit(ToolContext& ctx, Artboard next)
    {
        std::vector<Artboard> list = ctx.drawing.document().artboards;
        if (mode_ == Mode::Create)
        {
            const double least = ctx.docDistance(kShapeMinDrag);
            if (next.width < least || next.height < least || list.size() >= kMaxArtboards)
                return;
            next.name = nextArtboardName(list);
            list.push_back(next);
            index_ = list.size() - 1;
        }
        else if (index_ < list.size())
            list[index_] = next;
        ctx.drawing.setArtboards(std::move(list));
        ctx.scope.artboard = index_;
    }

    void reset()
    {
        mode_ = Mode::None;
        preview_.reset();
        snap_.end();
        ++revision_;
    }

    Mode mode_ = Mode::None;
    std::size_t index_ = 0;
    BoxHandle handle_ = BoxHandle::None;
    Artboard original_;
    std::optional<Artboard> preview_;
    Point start_;
    SnapSession snap_;
    unsigned revision_ = 0;
};
