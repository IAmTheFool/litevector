#pragma once
// How the artwork canvas gets from one frame to the next (docs/canvas-cache.md):
// a pan keeps its pixels and paints what comes into view, a zoom shows them
// stretched and repaints sharp once the zooming stops, an edit repaints its area.

#include <optional>
#include "liteui.hpp"
#include "core/document/artwork_cache.hpp"
#include "core/viewport/pan_reuse.hpp"
#include "core/viewport/viewport.hpp"
#include "ui/panels/artboard_paint.hpp"
#include "ui/panels/page_geometry.hpp"

class ArtworkRepaint
{
public:
    static constexpr int kSettleMs = 150; // after the last zoom step

    // What onPaint has to paint with. A pan paints strips beside kept pixels, so
    // it is the geometry report() measured from, even if the view moved since.
    const PageGeometry& geometry(const Viewport& vp, bool fullRepaint)
    {
        if (fullRepaint || !shown_)
            shown_ = shownNow(vp);
        return shown_->page;
    }

    // Tells how long a full repaint took.
    void fullRepaintTook(double ms) { repaintMs_ = ms; }

    // Once per frame. `all`: something besides the view and `edit` changed.
    void report(CanvasDamage& damage, const Viewport& vp, const ArtworkCache::Damage& edit, bool all)
    {
        const bool moved = revisionSeen_ != vp.revision();
        revisionSeen_ = vp.revision();
        const Shown now = shownNow(vp);
        const bool zoomed = moved && now.view.k != zoomSeen_;
        zoomSeen_ = now.view.k;
        all = all || !shown_ || edit.full || settled_ || (previewing_ && edit.area);
        // While zooming, shown_ stays what was painted sharp.
        if (!all && moved && (previewing_ || now.view.k != shown_->view.k))
        {
            const auto stretch = zoomStretch(shown_->view, now.view);
            if (stretch && !edit.area && LiteUI::current() &&
                previewsZoom(*stretch, now.view.viewW, now.view.viewH, repaintMs_))
            {
                damage.preview(toF(stretch->scale), toF(stretch->offset.x), toF(stretch->offset.y), kBackdrop);
                previewing_ = true;
                if (zoomed) // a pan meanwhile does not put the sharp picture off
                    restartTimer();
                return;
            }
            all = true;
        }
        if (all)
        {
            stopTimer();
            previewing_ = settled_ = false;
            damage.invalidateAll();
        }
        else if (previewing_)
            return; // nothing new to show
        else
        {
            // The view can change without the picture moving (the scroll range
            // grew): then only the edit is repainted.
            const std::optional<Point> by = moved ? panDelta(shown_->view, now.view) : std::optional<Point>{Point{}};
            const bool shifted = by && (by->x != 0 || by->y != 0);
            if (!by || (shifted && edit.area))
                damage.invalidateAll();
            else if (shifted) // keep the pixels, paint what comes into view
                damage.scroll({0, 0, toF(now.view.availW), toF(now.view.availH)}, toF(by->x), toF(by->y));
            else if (edit.area)
            {
                const CanvasRect r = onCanvas(now.page, *edit.area);
                damage.invalidate(r.x - 2, r.y - 2, r.w + 4, r.h + 4); // room for soft edges
            }
        }
        shown_ = now;
    }

private:
    // Where the page is, as painted and as compared.
    struct Shown
    {
        PageGeometry page;
        ShownView view;
    };
    static Shown shownNow(const Viewport& vp)
    {
        const PageGeometry p = pageGeometry(vp);
        return {p, ShownView{p.exactX, p.exactY, vp.pxScale(),
                             p.view.availW, p.view.availH, vp.dpr(), vp.viewW(), vp.viewH()}};
    }

    // liteui's timers repeat: this one removes itself when it fires.
    void restartTimer()
    {
        stopTimer();
        timer_ = LiteUI::current()->addInterval(kSettleMs,
                                                [this]
                                                {
                                                    // Removing destroys this lambda: nothing of it is used after.
                                                    ArtworkRepaint* self = this;
                                                    self->stopTimer();
                                                    self->settled_ = true;
                                                });
    }
    void stopTimer()
    {
        const int timer = timer_;
        timer_ = -1;
        if (timer >= 0 && LiteUI::current())
            LiteUI::current()->removeInterval(timer);
    }

    std::optional<Shown> shown_; // how the canvas was last painted or scrolled to
    unsigned revisionSeen_ = 0;  // of the viewport
    double zoomSeen_ = 0;
    double repaintMs_ = 0; // of the last full repaint
    bool previewing_ = false, settled_ = false;
    int timer_ = -1;
};
