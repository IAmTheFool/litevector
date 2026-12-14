#pragma once
#include <algorithm>
#include <cmath>
#include "core/geometry/point.hpp"
#include "core/viewport/view_geometry.hpp"

// Zoom, scrolling and scrollbar math for a page shown in a canvas. Pure
// arithmetic: no liteui, so it is unit-tested without a window.
//
// Units
//   zoom      device pixels per document unit (1.0 = pixel-exact on any display)
//   dpr       device pixels per logical unit, reported by the canvas on paint
//   pxScale() logical units per document unit = zoom / dpr
//   scroll*   top-left of the visible part, in zoomed-content logical units
// The scrollable content is the page plus kViewMargin on every side. An axis on
// which the content fits is centered and its scroll stays 0. The arithmetic that
// needs no state (where the bars are, how long a thumb is) is in view_geometry.hpp.

inline constexpr double kMinZoom = 0.05;
inline constexpr double kMaxZoom = 32.0;
inline constexpr double kWheelZoomStep = 1.1;   // per wheel notch
inline constexpr double kButtonZoomStep = 1.25; // per -/+ button or shortcut

enum class ViewDrag
{
    None,
    Pan,
    VThumb,
    HThumb
};

class Viewport
{
public:
    Viewport(double docW, double docH) : docW_(docW), docH_(docH) {}

    double docW() const { return docW_; }
    double docH() const { return docH_; }
    double zoom() const { return zoom_; }
    double dpr() const { return dpr_; }
    double scrollX() const { return scrollX_; }
    double scrollY() const { return scrollY_; }
    double viewW() const { return viewW_; }
    double viewH() const { return viewH_; }
    ViewDrag drag() const { return drag_; }
    // Bumped on every change, so a canvas can repaint by comparing revisions.
    unsigned revision() const { return revision_; }

    double pxScale() const { return zoom_ / dpr_; }

    ViewGeometry geometry() const { return computeViewGeometry(docW_, docH_, pxScale(), viewW_, viewH_); }

    // Canvas-local position -> document units. Mirrors where the canvas puts
    // the page (ignoring the sub-pixel device rounding it applies).
    Point toDoc(double x, double y) const
    {
        const ViewGeometry g = geometry();
        const double k = pxScale();
        return {(x + scrollX_ - g.offX - kViewMargin) / k,
                (y + scrollY_ - g.offY - kViewMargin) / k};
    }

    // ---- Zoom ---------------------------------------------------------------

    // Changes the zoom so that the document point under the canvas-local
    // position (ax, ay) stays under it.
    void zoomAbout(double newZoom, double ax, double ay)
    {
        const ViewGeometry a = geometry();
        // Keep the anchor inside the visible area, so a pointer over a
        // scrollbar or the edge still behaves sensibly.
        ax = std::clamp(ax, 0.0, a.availW);
        ay = std::clamp(ay, 0.0, a.availH);
        // Document point under the anchor. offX is 0 on an overflowing axis and
        // scroll is 0 on a fitting one, so one formula covers both. It may lie
        // outside the page when the pointer is over the margin.
        const double dx = (scrollX_ + ax - a.offX - kViewMargin) / pxScale();
        const double dy = (scrollY_ + ay - a.offY - kViewMargin) / pxScale();

        zoom_ = std::clamp(newZoom, kMinZoom, kMaxZoom);

        const ViewGeometry b = geometry();
        scrollX_ = dx * pxScale() + kViewMargin - (ax - b.offX);
        scrollY_ = dy * pxScale() + kViewMargin - (ay - b.offY);
        clampScroll();
        touch();
    }

    // Zooms about the middle of the visible area (buttons and shortcuts).
    void zoomAboutCenter(double newZoom)
    {
        const ViewGeometry g = geometry();
        zoomAbout(newZoom, g.availW / 2.0, g.availH / 2.0);
    }

    // A notched wheel steps by kWheelZoomStep per event; a trackpad (precise)
    // zooms continuously in proportion to the pixel delta. +dy = wheel down =
    // zoom out. (x, y) is the canvas-local pointer position.
    void zoomWithWheel(double dy, bool precise, double x, double y)
    {
        if (dy == 0.0)
            return;
        const double factor = precise ? std::pow(kWheelZoomStep, -dy / 40.0)
                                     : (dy < 0 ? kWheelZoomStep : 1.0 / kWheelZoomStep);
        zoomAbout(zoom_ * factor, x, y);
    }

    // Shrinks the page to fit the view (never enlarges past 100%). If the view
    // size is not known yet the fit stays pending and runs on setViewSize().
    void requestFit()
    {
        needFit_ = true;
        fit();
    }

    // The page changed size (New, Open): the view fits the new page, like Fit.
    // Does nothing when the size is the same, so the user's zoom is kept.
    void setDocSize(double w, double h)
    {
        if (w == docW_ && h == docH_)
            return;
        docW_ = w;
        docH_ = h;
        requestFit();
    }

    // ---- Canvas reports -------------------------------------------------------

    // Call from the canvas's layout callback with its final size.
    void setViewSize(double w, double h)
    {
        const bool resized = w != viewW_ || h != viewH_;
        viewW_ = w;
        viewH_ = h;
        if (needFit_)
            fit();
        else if (resized)
        {
            clampScroll();
            touch();
        }
    }

    // Call from the canvas's paint callback. The display scale is only known
    // there, so on the first paint, or after the window moves to a monitor with
    // another scale, adapt: keep the same document point scrolled into view and
    // run a pending fit now that the view's size in device pixels is known.
    void setDpr(double dpr)
    {
        if (dpr <= 0.0 || (dprKnown_ && dpr == dpr_))
            return;
        const double r = dpr_ / dpr; // logical size of the page scales by this
        scrollX_ *= r;
        scrollY_ *= r;
        dpr_ = dpr;
        dprKnown_ = true;
        if (needFit_)
            fit();
        clampScroll();
        touch();
    }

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
    void touch() { ++revision_; }

    void clampScroll()
    {
        const ViewGeometry g = geometry();
        scrollX_ = std::clamp(scrollX_, 0.0, g.maxX);
        scrollY_ = std::clamp(scrollY_, 0.0, g.maxY);
    }

    void fit()
    {
        if (viewW_ <= 0 || viewH_ <= 0)
            return;
        // The view is viewW x viewH logical units = viewW*dpr x viewH*dpr device
        // pixels, and zoom is in device pixels.
        const double f = std::min({1.0,
                                  (viewW_ - 2.0 * kViewMargin) * dpr_ / docW_,
                                  (viewH_ - 2.0 * kViewMargin) * dpr_ / docH_});
        zoom_ = std::max(kMinZoom, f);
        scrollX_ = scrollY_ = 0;
        needFit_ = false;
        touch();
    }

    double docW_, docH_;
    double zoom_ = 1.0;
    double dpr_ = 1.0;
    bool dprKnown_ = false;
    double scrollX_ = 0, scrollY_ = 0;
    double viewW_ = 0, viewH_ = 0;
    bool needFit_ = true;
    ViewDrag drag_ = ViewDrag::None;
    double dragX_ = 0, dragY_ = 0;
    double dragScrollX_ = 0, dragScrollY_ = 0;
    unsigned revision_ = 0;
};
