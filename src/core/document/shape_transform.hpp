#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include "core/document/live_shape.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/shape.hpp"

// Moving a whole shape, and asking whether it still is what it was made from.

// Places the gradients of the shape that have no place yet on its bounds (see
// fitGradient). Gradients that are placed stay where they are.
inline void fitGradients(Shape& s)
{
    const auto bounds = pathsBounds(s.subpaths);
    if (!bounds)
        return;
    for (auto* paint : {&s.style.fill, &s.style.stroke})
        if (*paint)
            if (Gradient* g = (*paint)->gradient())
                fitGradient(*g, *bounds);
}

// Takes the places away, leaving the look: what a style new shapes get holds.
inline void unplaceGradients(ShapeStyle& s)
{
    for (auto* paint : {&s.fill, &s.stroke})
        if (*paint)
            if (Gradient* g = (*paint)->gradient())
                g->start = g->end = Point{};
}

// The shape has a TextObject and its paths are still the ones made from it.
// (A frame text stays one however its frame is edited: the letters follow.)
inline bool isText(const Shape& s)
{
    return s.text && !s.subpaths.empty() && (s.text->flow != TextFlow::Point || s.text->outlines == outlineHash(s.subpaths));
}

// The shape's TextObject if isText(), else nothing.
inline const TextObject* textOf(const Shape& s) { return isText(s) && s.text.has_value() ? &s.text.value() : nullptr; }

// Applies the transform to every path of the shape and keeps its LiveShape (if any)
// in step. Every edit that moves, scales, rotates or flips whole shapes goes here
// rather than transforming `subpaths` by itself.
// With `scaleStrokes` the width and the dashes grow as much as the shape does (the
// geometric mean when it is stretched unevenly), within their limits.
inline void transformShape(Shape& s, const Affine& m, bool scaleStrokes = false)
{
    if (scaleStrokes)
    {
        const double k = std::sqrt(std::fabs(m.a * m.d - m.b * m.c));
        // turns, mirrors and moves leave k at 1 (give or take rounding)
        if (std::isfinite(k) && k > 0 && std::fabs(k - 1) > 1e-9)
        {
            const auto times = [k](float v, float lo, float hi) { return std::clamp(static_cast<float>(static_cast<double>(v) * k), lo, hi); };
            s.style.strokeWidth = times(s.style.strokeWidth, kMinStrokeWidth, kMaxStrokeWidth);
            s.style.dash = times(s.style.dash, 0.0f, kMaxDash);
            s.style.gap = times(s.style.gap, 0.0f, kMaxDash);
            for (float* v : {&s.style.dash2, &s.style.gap2, &s.style.dash3, &s.style.gap3})
                *v = times(*v, 0.0f, kMaxDash);
            s.style.dashOffset = times(s.style.dashOffset, 0.0f, kMaxDashOffset);
        }
    }
    if (m.a * m.d - m.b * m.c < 0) // mirrored: left is right now
        width::swapSides(s.style.widths);
    const bool wasText = isText(s);
    s.subpaths = transformed(s.subpaths, m);
    for (auto* paint : {&s.style.fill, &s.style.stroke})
        if (*paint)
            if (Gradient* g = (*paint)->gradient())
                transformGradient(*g, m);
    if (s.live)
        s.live->placement = m.after(s.live->placement);
    if (wasText && s.text.has_value())
    {
        s.text->placement = m.after(s.text->placement); // a frame text keeps its angle from this
        if (s.text->flow == TextFlow::Point)
            s.text->outlines = outlineHash(s.subpaths);
    }
}

namespace shape_detail
{
inline bool near(double a, double b) { return std::fabs(a - b) <= 1e-6 + 1e-9 * std::fabs(b); }
inline bool near(Point a, Point b) { return near(a.x, b.x) && near(a.y, b.y); }
} // namespace shape_detail

// The shape has a LiveShape and its path is still what that describes. A path that
// was edited anchor by anchor, or by something that forgot to keep `placement` in
// step, is not live: its options cannot be changed.
inline bool isLive(const Shape& s)
{
    if (!s.live || s.subpaths.size() != 1 || !liveSane(*s.live))
        return false;
    const Path want = livePath(*s.live);
    const Path& have = s.subpaths.front();
    if (want.closed != have.closed || want.anchors.size() != have.anchors.size())
        return false;
    for (std::size_t i = 0; i < want.anchors.size(); ++i)
    {
        const Anchor &w = want.anchors[i], &h = have.anchors[i];
        if (w.smooth != h.smooth || !shape_detail::near(w.pos, h.pos) || !shape_detail::near(w.in, h.in) ||
            !shape_detail::near(w.out, h.out))
            return false;
    }
    return true;
}

// The shape's LiveShape if isLive(), else nothing.
inline const LiveShape* liveOf(const Shape& s) { return isLive(s) && s.live.has_value() ? &s.live.value() : nullptr; }
