#include "core/viewport/view_geometry.hpp"
#include <algorithm>

ViewGeometry computeViewGeometry(double docW, double docH, double pxScale, double viewW, double viewH,
                                 const ScrollReach& reach)
{
    ViewGeometry g;
    g.cw = docW * pxScale + 2.0 * kViewMargin;
    g.ch = docH * pxScale + 2.0 * kViewMargin;
    // The bars the page itself needs. A bar eats space on the other axis, which
    // can make that bar necessary too, so settle it in two passes. 0.5 px of
    // slack avoids a bar appearing from double rounding when the page exactly fits.
    bool hbar = false, vbar = false;
    for (int pass = 0; pass < 2; ++pass)
    {
        const double w = std::max(0.0, viewW - (vbar ? kScrollbarSize : 0.0));
        const double h = std::max(0.0, viewH - (hbar ? kScrollbarSize : 0.0));
        hbar = g.cw > w + 0.5;
        vbar = g.ch > h + 0.5;
    }
    const double pageW = std::max(0.0, viewW - (vbar ? kScrollbarSize : 0.0));
    const double pageH = std::max(0.0, viewH - (hbar ? kScrollbarSize : 0.0));
    g.offX = std::max(0.0, (pageW - g.cw) / 2.0);
    g.offY = std::max(0.0, (pageH - g.ch) / 2.0);

    // The scroll range, and the bars it needs: those can only be more.
    g.hbar = hbar;
    g.vbar = vbar;
    for (int pass = 0; pass < 3; ++pass)
    {
        g.availW = std::max(0.0, viewW - (g.vbar ? kScrollbarSize : 0.0));
        g.availH = std::max(0.0, viewH - (g.hbar ? kScrollbarSize : 0.0));
        g.minX = std::min(0.0, reach.scrollX);
        g.minY = std::min(0.0, reach.scrollY);
        g.maxX = std::max({0.0, g.cw - g.availW, reach.scrollX});
        g.maxY = std::max({0.0, g.ch - g.availH, reach.scrollY});
        if (reach.art)
        {
            g.minX = std::min(g.minX, reach.art->x0 + g.offX);
            g.minY = std::min(g.minY, reach.art->y0 + g.offY);
            g.maxX = std::max(g.maxX, reach.art->x1 + 2.0 * kViewMargin - g.availW + g.offX);
            g.maxY = std::max(g.maxY, reach.art->y1 + 2.0 * kViewMargin - g.availH + g.offY);
        }
        g.hbar = g.maxX - g.minX > 0.5;
        g.vbar = g.maxY - g.minY > 0.5;
    }
    return g;
}

Thumb scrollbarThumb(double track, double content, double scroll, double maxScroll)
{
    // A track shorter than the minimum gives the whole track to the thumb.
    // std::clamp needs lo <= hi, so the floor can never be above the track.
    const double minLen = std::min(kMinThumbLen, track);
    const double len = std::clamp(track * track / std::max(1.0, content), minLen, track);
    const double pos = maxScroll > 0 ? scroll / maxScroll * (track - len) : 0.0;
    return {pos, len};
}