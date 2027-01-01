#pragma once
// Whether what the artwork canvas shows only moved or was zoomed, so that its
// pixels can be used again (docs/canvas-cache.md).

#include <cmath>
#include <optional>
#include "core/geometry/point.hpp"

// How the artwork was last painted. Logical units, except dpr (device pixels
// per logical unit).
struct ShownView
{
    double ox = 0, oy = 0; // where the document's (0, 0) is on the canvas
    double k = 1;          // logical units per document unit
    double availW = 0, availH = 0;
    double dpr = 1;
    double viewW = 0, viewH = 0; // the whole canvas, scrollbars included
};

// The painted picture stretched: a point p of it belongs at p * scale + offset.
struct Stretch
{
    double scale = 1;
    Point offset;
};

// How to stretch what was painted as `was` so that it stands where `now` would
// paint it; nothing when the canvas itself changed.
inline std::optional<Stretch> zoomStretch(const ShownView& was, const ShownView& now)
{
    if (was.viewW != now.viewW || was.viewH != now.viewH || was.dpr != now.dpr || was.k <= 0 || now.k <= 0)
        return std::nullopt;
    const double s = now.k / was.k;
    return Stretch{s, {now.ox - was.ox * s, now.oy - was.oy * s}};
}

// How far the picture moved, when `now` is `was` moved by a whole number of
// device pixels and some of it is still in view; nothing otherwise.
inline std::optional<Point> panDelta(const ShownView& was, const ShownView& now)
{
    if (was.k != now.k || was.availW != now.availW || was.availH != now.availH || was.dpr != now.dpr)
        return std::nullopt;
    const double x = (now.ox - was.ox) * now.dpr, y = (now.oy - was.oy) * now.dpr;
    const double wx = std::round(x), wy = std::round(y);
    // Positions come from floats: a hundredth of a pixel is their rounding.
    if (std::abs(x - wx) > 0.01 || std::abs(y - wy) > 0.01)
        return std::nullopt;
    if (std::abs(wx) >= now.availW * now.dpr || std::abs(wy) >= now.availH * now.dpr)
        return std::nullopt;
    return Point{wx / now.dpr, wy / now.dpr};
}

// A zoom step shows the stretched picture only if a repaint is too slow to do at
// every step (30 frames a second), and the picture fills the whole canvas.
// Zooming out usually leaves blank edges until the repaint, which flashes.
inline bool previewsZoom(const Stretch& s, double viewW, double viewH, double repaintMs)
{
    constexpr double kSlowMs = 33, kSlack = 0.5;
    return repaintMs > kSlowMs && s.offset.x <= kSlack && s.offset.y <= kSlack &&
           s.offset.x + viewW * s.scale >= viewW - kSlack && s.offset.y + viewH * s.scale >= viewH - kSlack;
}
