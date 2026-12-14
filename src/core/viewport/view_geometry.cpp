#include "core/viewport/view_geometry.hpp"
#include <algorithm>

ViewGeometry computeViewGeometry(double docW, double docH, double pxScale, double viewW, double viewH)
{
    ViewGeometry g;
    g.cw = docW * pxScale + 2.0 * kViewMargin;
    g.ch = docH * pxScale + 2.0 * kViewMargin;
    g.availW = viewW;
    g.availH = viewH;
    // A bar eats space on the other axis, which can make that bar necessary
    // too, so settle it in two passes. 0.5 px of slack avoids a bar
    // appearing from double rounding when the page exactly fits.
    for (int pass = 0; pass < 2; ++pass)
    {
        g.availW = std::max(0.0, viewW - (g.vbar ? kScrollbarSize : 0.0));
        g.availH = std::max(0.0, viewH - (g.hbar ? kScrollbarSize : 0.0));
        g.hbar = g.cw > g.availW + 0.5;
        g.vbar = g.ch > g.availH + 0.5;
    }
    g.availW = std::max(0.0, viewW - (g.vbar ? kScrollbarSize : 0.0));
    g.availH = std::max(0.0, viewH - (g.hbar ? kScrollbarSize : 0.0));
    g.maxX = std::max(0.0, g.cw - g.availW);
    g.maxY = std::max(0.0, g.ch - g.availH);
    g.offX = std::max(0.0, (g.availW - g.cw) / 2.0);
    g.offY = std::max(0.0, (g.availH - g.ch) / 2.0);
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