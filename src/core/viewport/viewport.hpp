#pragma once
#include "core/viewport/zoom_view.hpp"

// Scrollbar and pan dragging on top of ZoomView: what the pointer does to the
// view. Still pure arithmetic, no liteui.

enum class ViewDrag
{
    None,
    Pan,
    VThumb,
    HThumb
};

class Viewport : public ZoomView
{
public:
    using ZoomView::ZoomView;

    ViewDrag drag() const { return drag_; }

    // ---- Scrollbars and panning ---------------------------------------------

    Thumb verticalThumb(const ViewGeometry& g) const
    {
        return scrollbarThumb(g.availH, g.ch, scrollY_, g.maxY);
    }
    Thumb horizontalThumb(const ViewGeometry& g) const
    {
        return scrollbarThumb(g.availW, g.cw, scrollX_, g.maxX);
    }

    // A press on a scrollbar starts a thumb drag, or pages on the track.
    // Returns true if the press landed on a scrollbar and was consumed.
    bool pressScrollbar(double x, double y)
    {
        const ViewGeometry g = geometry();
        if (g.vbar && x >= viewW_ - kScrollbarSize && y < g.availH)
        {
            const Thumb t = verticalThumb(g);
            if (y >= t.pos && y <= t.pos + t.len)
            {
                drag_ = ViewDrag::VThumb;
                dragY_ = y;
                dragScrollY_ = scrollY_;
            }
            else // click on the track: one page up/down
            {
                scrollY_ += (y < t.pos ? -g.availH : g.availH);
                clampScroll();
                touch();
            }
            return true;
        }
        if (g.hbar && y >= viewH_ - kScrollbarSize && x < g.availW)
        {
            const Thumb t = horizontalThumb(g);
            if (x >= t.pos && x <= t.pos + t.len)
            {
                drag_ = ViewDrag::HThumb;
                dragX_ = x;
                dragScrollX_ = scrollX_;
            }
            else
            {
                scrollX_ += (x < t.pos ? -g.availW : g.availW);
                clampScroll();
                touch();
            }
            return true;
        }
        return false;
    }

    void beginPan(double x, double y)
    {
        drag_ = ViewDrag::Pan;
        dragX_ = x;
        dragY_ = y;
        dragScrollX_ = scrollX_;
        dragScrollY_ = scrollY_;
    }

    void dragTo(double x, double y)
    {
        if (drag_ == ViewDrag::None)
            return;
        const ViewGeometry g = geometry();
        switch (drag_)
        {
        case ViewDrag::Pan:
            scrollX_ = dragScrollX_ - (x - dragX_);
            scrollY_ = dragScrollY_ - (y - dragY_);
            break;
        case ViewDrag::VThumb:
        {
            const Thumb t = verticalThumb(g);
            const double range = g.availH - t.len;
            if (range > 0)
                scrollY_ = dragScrollY_ + (y - dragY_) / range * g.maxY;
            break;
        }
        case ViewDrag::HThumb:
        {
            const Thumb t = horizontalThumb(g);
            const double range = g.availW - t.len;
            if (range > 0)
                scrollX_ = dragScrollX_ + (x - dragX_) / range * g.maxX;
            break;
        }
        default:
            break;
        }
        clampScroll();
        touch();
    }

    void endDrag() { drag_ = ViewDrag::None; }

private:
    ViewDrag drag_ = ViewDrag::None;
    double dragX_ = 0, dragY_ = 0;
    double dragScrollX_ = 0, dragScrollY_ = 0;
};
