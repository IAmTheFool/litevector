#pragma once
#include <cmath>
#include "core/viewport/viewport.hpp"
#include "ui/to_float.hpp"

// Where the page sits on the canvas, in logical units: its top-left corner, the
// document-to-canvas scale and its size. One definition for the code that
// paints the page and the code that says which part of it changed, so the two
// cannot disagree by a pixel.
// What surrounds the pages.
inline constexpr Color kBackdrop{30, 30, 30};

struct PageGeometry
{
    ViewGeometry view;
    float ox = 0, oy = 0; // where the document's (0, 0) is on the canvas
    float k = 1;          // logical units per document unit
    // ox and oy before narrowing: far from the origin a float is too coarse to
    // tell whether the picture moved by whole pixels.
    double exactX = 0, exactY = 0;
};

inline PageGeometry pageGeometry(const Viewport& vp)
{
    PageGeometry p;
    p.view = vp.geometry();
    p.k = toF(vp.pxScale());
    // Page origin. Rounded in DEVICE pixels (not logical units) so a 100% page
    // lands exactly on the pixel grid at any display scale, including
    // fractional ones like 125% / 150%.
    const double d = vp.dpr();
    p.exactX = (std::floor(p.view.offX * d) - std::round(vp.scrollX() * d)) / d + kViewMargin - vp.originX() * vp.pxScale();
    p.exactY = (std::floor(p.view.offY * d) - std::round(vp.scrollY() * d)) / d + kViewMargin - vp.originY() * vp.pxScale();
    p.ox = toF(p.exactX);
    p.oy = toF(p.exactY);
    return p;
}
