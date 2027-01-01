#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include "core/geometry/bounds.hpp"
#include "core/viewport/view_geometry.hpp"

// Zoom, fit and scroll position of a page shown in a canvas. Pure arithmetic: no
// liteui, so it is unit-tested without a window. Viewport (viewport.hpp) adds
// scrollbar and pan dragging on top of this.
//
// Units
//   zoom      device pixels per document unit (1.0 = pixel-exact on any display)
//   dpr       device pixels per logical unit, reported by the canvas on paint
//   pxScale() logical units per document unit = zoom / dpr
//   scroll*   top-left of the visible part, in zoomed-content logical units
// The scrollable content is the page plus kViewMargin on every side. An axis on
// which the content fits is centered at scroll 0. Artwork outside the page widens
// the scroll range (below 0 to the left and above). The arithmetic that
// needs no state (where the bars are, how long a thumb is) is in view_geometry.hpp.

inline constexpr double kMinZoom = 0.05;
inline constexpr double kMaxZoom = 32.0;
inline constexpr double kWheelZoomStep = 1.1;   // per wheel notch
inline constexpr double kButtonZoomStep = 1.25; // per -/+ button or shortcut

class ZoomView
{
public:
    ZoomView(double docW, double docH) : docW_(docW), docH_(docH) {}

    double docW() const { return docW_; }
    double docH() const { return docH_; }
    double zoom() const { return zoom_; }
    double dpr() const { return dpr_; }
    double scrollX() const { return scrollX_; }
    double scrollY() const { return scrollY_; }
    double viewW() const { return viewW_; }
    double viewH() const { return viewH_; }
    // Bumped on every change, so a canvas can repaint by comparing revisions.
    unsigned revision() const { return revision_; }

    double pxScale() const { return zoom_ / dpr_; }

    // The range covers the page, the artwork, and where the view already is.
    ViewGeometry geometry() const { return geometryAt(scrollX_, scrollY_); }

    // The box around all artwork, in document units: scrolling reaches it. What
    // is on screen stays where it is.
    void setReach(const std::optional<Bounds>& art)
    {
        const auto same = [](const Bounds& a, const Bounds& b)
        { return a.x0 == b.x0 && a.y0 == b.y0 && a.x1 == b.x1 && a.y1 == b.y1; };
        if (art.has_value() == art_.has_value() && (!art || same(*art, *art_)))
            return;
        art_ = art;
        touch();
    }

    // Canvas-local position -> document units. Mirrors where the canvas puts
    // the page (ignoring the sub-pixel device rounding it applies).
    Point toDoc(double x, double y) const
    {
        const ViewGeometry g = geometry();
        const double k = pxScale();
        return {(x + scrollX_ - g.offX - kViewMargin) / k + originX_,
                (y + scrollY_ - g.offY - kViewMargin) / k + originY_};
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
        // Document point under the anchor. It may lie outside the page when the
        // pointer is over the margin or the pasteboard.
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
    // The document rectangle the view scrolls over starts at (originX, originY).
    double originX() const { return originX_; }
    double originY() const { return originY_; }

    // One page of this size at the origin, fitted. Same size: the view is kept.
    void setDocSize(double w, double h)
    {
        if (originX_ == 0 && originY_ == 0 && w == docW_ && h == docH_)
            return;
        showArea(Bounds{0, 0, w, h}, Bounds{0, 0, w, h});
    }

    // A new document: the view scrolls over `area` and shows `focus` whole.
    void showArea(const Bounds& area, const Bounds& focus)
    {
        originX_ = area.x0;
        originY_ = area.y0;
        docW_ = area.width();
        docH_ = area.height();
        focusOn(focus);
    }

    // Fits `focus` into the view, now or when the view gets a size.
    void focusOn(const Bounds& focus)
    {
        focus_ = focus;
        requestFit();
    }

    // The area changed under the user's hands: what was on screen stays put, as
    // far as the scroll limits allow.
    void keepArea(const Bounds& area)
    {
        if (area.x0 == originX_ && area.y0 == originY_ && area.width() == docW_ && area.height() == docH_)
            return;
        const ViewGeometry a = geometry();
        const double atX = a.offX - scrollX_ - originX_ * pxScale();
        const double atY = a.offY - scrollY_ - originY_ * pxScale();
        originX_ = area.x0;
        originY_ = area.y0;
        docW_ = area.width();
        docH_ = area.height();
        const ViewGeometry b = geometry();
        scrollX_ = b.offX - originX_ * pxScale() - atX;
        scrollY_ = b.offY - originY_ * pxScale() - atY;
        clampScroll();
        touch();
    }

    // Scrolls to (x, y), as far as the scroll limits allow.
    void scrollTo(double x, double y)
    {
        moveScroll(x, y);
        touch();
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

protected:
    void touch() { ++revision_; }

    ViewGeometry geometryAt(double scrollX, double scrollY) const
    {
        const double k = pxScale();
        ScrollReach reach{std::nullopt, scrollX, scrollY};
        if (art_)
            reach.art = Bounds{(art_->x0 - originX_) * k, (art_->y0 - originY_) * k, (art_->x1 - originX_) * k,
                               (art_->y1 - originY_) * k};
        return computeViewGeometry(docW_, docH_, k, viewW_, viewH_, reach);
    }

    // Back inside the range of the page and the artwork.
    void clampScroll()
    {
        const ViewGeometry g = geometryAt(0, 0);
        scrollX_ = std::clamp(scrollX_, g.minX, g.maxX);
        scrollY_ = std::clamp(scrollY_, g.minY, g.maxY);
    }

    // Scrolling by hand. A view left beyond the range (the artwork there was
    // deleted) may stay or come back, but not go further.
    void moveScroll(double x, double y)
    {
        const ViewGeometry g = geometryAt(0, 0);
        scrollX_ = std::clamp(x, std::min(g.minX, scrollX_), std::max(g.maxX, scrollX_));
        scrollY_ = std::clamp(y, std::min(g.minY, scrollY_), std::max(g.maxY, scrollY_));
    }

    void fit()
    {
        if (viewW_ <= 0 || viewH_ <= 0)
            return;
        // The view is viewW x viewH logical units = viewW*dpr x viewH*dpr device
        // pixels, and zoom is in device pixels.
        const bool whole = !(focus_.width() > 0 && focus_.height() > 0); // nothing chosen
        const double w = whole ? docW_ : focus_.width(), h = whole ? docH_ : focus_.height();
        const double f = std::min({1.0, (viewW_ - 2.0 * kViewMargin) * dpr_ / w,
                                   (viewH_ - 2.0 * kViewMargin) * dpr_ / h});
        zoom_ = std::max(kMinZoom, f);
        scrollX_ = scrollY_ = 0;
        if (!whole) // the focus in the middle
        {
            const ViewGeometry g = geometry();
            scrollX_ = (focus_.center().x - originX_) * pxScale() + kViewMargin + g.offX - g.availW / 2;
            scrollY_ = (focus_.center().y - originY_) * pxScale() + kViewMargin + g.offY - g.availH / 2;
            clampScroll();
        }
        needFit_ = false;
        touch();
    }

    double docW_, docH_;
    double originX_ = 0, originY_ = 0;
    Bounds focus_{}; // what fit() shows; empty: the whole area
    std::optional<Bounds> art_; // see setReach
    double zoom_ = 1.0;
    double dpr_ = 1.0;
    bool dprKnown_ = false;
    double scrollX_ = 0, scrollY_ = 0;
    double viewW_ = 0, viewH_ = 0;
    bool needFit_ = true;
    unsigned revision_ = 0;
};
