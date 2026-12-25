#pragma once
#include <cmath>
#include <cstddef>
#include "core/document/live_shape.hpp"
#include "core/document/shape.hpp"

// Moving a whole shape, and asking whether it still is what it was made from.

// Applies the transform to every path of the shape and keeps its LiveShape (if any)
// in step. Every edit that moves, scales, rotates or flips whole shapes goes here
// rather than transforming `subpaths` by itself.
inline void transformShape(Shape& s, const Affine& m)
{
    s.subpaths = transformed(s.subpaths, m);
    if (s.live)
        s.live->placement = m.after(s.live->placement);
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
