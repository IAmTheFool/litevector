#pragma once
#include <cstddef>
#include <optional>
#include <set>
#include "core/document/drawing.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/selection.hpp"

// What is under a point. All distances are in document units; a tool turns its
// screen tolerance (a few pixels) into these with the current zoom.

// The topmost shape the point touches: inside its fill (when it has one), or
// within half its stroke width plus `tolerance` of its line (when it has one). A
// shape with neither is invisible and cannot be hit.
inline std::optional<ShapeId> hitShape(const Drawing& drawing, Point p, double tolerance)
{
    const auto& shapes = drawing.shapes();
    for (std::size_t i = shapes.size(); i-- > 0;)
    {
        const Shape& s = shapes[i];
        const bool onFill = s.style.fill && pathContains(s.path, p);
        const bool onStroke =
            s.style.stroke && distanceToPath(s.path, p) <= static_cast<double>(s.style.strokeWidth) / 2 + tolerance;
        if (onFill || onStroke)
            return s.id;
    }
    return std::nullopt;
}

// The anchor of the path within `tolerance` of the point; the topmost (last) one
// when several overlap.
inline std::optional<std::size_t> hitAnchor(const Path& path, Point p, double tolerance)
{
    for (std::size_t i = path.anchors.size(); i-- > 0;)
        if (distance(path.anchors[i].pos, p) <= tolerance)
            return i;
    return std::nullopt;
}

enum class HandleSide
{
    In,
    Out,
};

struct HandleHit
{
    AnchorRef anchor;
    HandleSide side = HandleSide::Out;
};

// The Bézier handle of a SELECTED anchor under the point. Only handles that have
// a length can be hit (a corner's zero handle sits on the anchor itself).
inline std::optional<HandleHit> hitHandle(const Drawing& drawing, const Selection& sel, Point p, double tolerance)
{
    for (const AnchorRef& ref : sel.anchors())
    {
        const Shape* s = drawing.find(ref.shape);
        if (!s || ref.index >= s->path.anchors.size())
            continue;
        const Anchor& a = s->path.anchors[ref.index];
        if (!isZero(a.out) && distance(a.pos + a.out, p) <= tolerance)
            return HandleHit{ref, HandleSide::Out};
        if (!isZero(a.in) && distance(a.pos + a.in, p) <= tolerance)
            return HandleHit{ref, HandleSide::In};
    }
    return std::nullopt;
}

// Whether the shape's drawn outline or its filled area meets the box (the
// marquee of the Selection tool).
inline bool shapeTouchesBounds(const Shape& s, const Bounds& box)
{
    if (pathTouchesBounds(s.path, box))
        return true;
    if (!s.style.fill)
        return false;
    // The box may lie entirely inside the fill.
    return pathContains(s.path, box.center());
}
