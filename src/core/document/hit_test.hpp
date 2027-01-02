#pragma once
#include <cstddef>
#include <optional>
#include <set>
#include "core/document/stroke_geometry.hpp"
#include "core/document/clip.hpp"
#include "core/document/drawing.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/scope.hpp"
#include "core/document/selection.hpp"

// What is under a point. All distances are in document units; a tool turns its
// screen tolerance (a few pixels) into these with the current zoom.

// What counts as being on a shape.
//   Painted  what is drawn: inside the fill, or on the stroke (half its width plus
//            the tolerance). A shape with neither fill nor stroke draws nothing, so
//            it only counts on its path line, and only where no visible shape is.
//   Outline  outline view draws every path as a hairline, so only the line counts:
//            not the fill, and not how wide the stroke is.
enum class HitMode
{
    Painted,
    Outline,
};

// A quick test that rules most shapes out before the exact ones: whether the point
// is within `reach` of the box around the anchors and handles. A curve never
// leaves that box.
inline bool nearPaths(const std::vector<Path>& paths, Point p, double reach)
{
    bool left = false, right = false, above = false, below = false; // is any point that side of p?
    for (const Path& path : paths)
        for (const Anchor& a : path.anchors)
            for (const double dx : {0.0, a.in.x, a.out.x})
                left |= a.pos.x + dx <= p.x + reach, right |= a.pos.x + dx >= p.x - reach;
    for (const Path& path : paths)
        for (const Anchor& a : path.anchors)
            for (const double dy : {0.0, a.in.y, a.out.y})
                above |= a.pos.y + dy <= p.y + reach, below |= a.pos.y + dy >= p.y - reach;
    return left && right && above && below;
}

// Whether a click at `p` could hit the shape at all.
inline bool mayHit(const Shape& s, Point p, double tolerance)
{
    const double reach = tolerance + (s.style.stroke ? strokeReach(s) : 0.0);
    return nearPaths(outlinePaths(s).inExpression(), p, reach) || (isFrameText(s) && nearPaths(drawnPaths(s).inExpression(), p, reach));
}

// Whether the point is on the shape's path line, within `tolerance`.
inline bool onPathLine(const Shape& s, Point p, double tolerance)
{
    return distanceToPaths(outlinePaths(s).inExpression(), p) <= tolerance;
}

// The topmost shape the point is on (see HitMode). Shapes that are hidden or locked
// are never hit, and with `isolationRoot` set only the shapes inside that group are
// (see isSelectable).
inline std::optional<NodeId> hitShape(const Drawing& drawing, Point p, double tolerance, HitMode mode = HitMode::Painted,
                                      NodeId isolationRoot = 0)
{
    const auto& shapes = drawing.shapes();
    const Document& doc = drawing.document();
    auto pickable = [&](const Shape& s) { return isSelectable(doc, s.id, isolationRoot); };
    if (mode == HitMode::Outline)
    {
        for (std::size_t i = shapes.size(); i-- > 0;)
            if (mayHit(shapes[i], p, tolerance) && pickable(shapes[i]) && onPathLine(shapes[i], p, tolerance))
                return shapes[i].id;
        return std::nullopt;
    }
    for (std::size_t i = shapes.size(); i-- > 0;)
    {
        const Shape& s = shapes[i];
        if (!mayHit(s, p, tolerance) || !pickable(s) || !insideClips(doc, s.id, p))
            continue;
        if (const LivePaintResult* live = enclosingLivePaint(doc, s.id))
        {
            // Members show no fill of their own: their lines and the painted faces count.
            if (onPathLine(s, p, tolerance) || faceAt(*live, p, true))
                return s.id;
            continue;
        }
        if (const Shape* whole = enclosingCompoundShape(doc, s.id))
        {
            // A member is hit on its outline, or where it and the result overlap.
            if (onPathLine(s, p, tolerance) || (pathsContain(drawnPaths(s).inExpression(), drawnFillRule(s), p) &&
                                                pathsContain(whole->subpaths, whole->fillRule, p)))
                return s.id;
            continue;
        }
        if (isClipMask(doc, s.id)) // its paint is not drawn: only its line is there
        {
            if (onPathLine(s, p, tolerance))
                return s.id;
            continue;
        }
        const DrawnPaths drawn = drawnPaths(s);
        const bool onFill = s.style.fill && pathsContain(drawn.get(), drawnFillRule(s), p);
        bool onStroke = false;
        if (s.style.stroke)
            for (const StrokePart& part : strokeParts(s, false)) // dashes count as a whole line
                onStroke = onStroke ||
                           distanceToPaths(part.paths.get(), p) <= static_cast<double>(part.width) / 2 + tolerance;
        if (s.style.stroke && !onStroke)
        {
            const std::vector<Path> heads = strokeFills(s, false);
            onStroke = !heads.empty() && (pathsContain(heads, ShapeFillRule::NonZero, p) ||
                                          distanceToPaths(heads, p) <= tolerance);
        }
        if (onFill || onStroke || (isFrameText(s) && onPathLine(s, p, tolerance))) // a frame also by its path
            return s.id;
    }
    // Nothing visible here: a shape with no paint can still be picked by its line,
    // otherwise it could only be selected with a marquee.
    for (std::size_t i = shapes.size(); i-- > 0;)
        if (!shapes[i].style.fill && !shapes[i].style.stroke && mayHit(shapes[i], p, tolerance) && pickable(shapes[i]) &&
            onPathLine(shapes[i], p, tolerance))
            return shapes[i].id;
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

// A place along one of a shape's segments.
struct SegmentHit
{
    std::size_t subpath = 0;
    std::size_t segment = 0;
    double t = 0;
};

// The place on the shape's paths nearest to the point, within `tolerance`.
inline std::optional<SegmentHit> nearestSegment(const Shape& s, Point p, double tolerance)
{
    std::optional<SegmentHit> hit;
    double best = tolerance;
    for (std::size_t sp = 0; sp < s.subpaths.size(); ++sp)
        for (std::size_t i = 0; i < s.subpaths[sp].segmentCount(); ++i)
        {
            const auto near = bezier::nearest(s.subpaths[sp].segment(i), p);
            if (near.distance <= best)
                best = near.distance, hit = SegmentHit{sp, i, near.t};
        }
    return hit;
}

// The anchor of a SELECTED shape under the point (anchors of shapes that are not
// selected are not shown, so they cannot be grabbed); the topmost shape first.
inline std::optional<AnchorRef> hitSelectedAnchor(const Drawing& drawing, const Selection& sel, Point p, double tolerance)
{
    const auto& shapes = drawing.shapes();
    for (std::size_t i = shapes.size(); i-- > 0;)
        if (sel.has(shapes[i].id))
            for (std::size_t sp = shapes[i].subpaths.size(); sp-- > 0;)
                if (const auto idx = hitAnchor(shapes[i].subpaths[sp], p, tolerance))
                    return AnchorRef{shapes[i].id, sp, *idx};
    return std::nullopt;
}

// The Bézier handle of a SELECTED anchor under the point. Only handles that have
// a length can be hit (a corner's zero handle sits on the anchor itself).
inline std::optional<HandleHit> hitHandle(const Drawing& drawing, const Selection& sel, Point p, double tolerance)
{
    for (const AnchorRef& ref : sel.anchors())
    {
        const Shape* s = drawing.find(ref.shape);
        if (!s || ref.subpath >= s->subpaths.size() || ref.index >= s->subpaths[ref.subpath].anchors.size())
            continue;
        const Anchor& a = s->subpaths[ref.subpath].anchors[ref.index];
        if (!isZero(a.out) && distance(a.pos + a.out, p) <= tolerance)
            return HandleHit{ref, HandleSide::Out};
        if (!isZero(a.in) && distance(a.pos + a.in, p) <= tolerance)
            return HandleHit{ref, HandleSide::In};
    }
    return std::nullopt;
}

// Whether the shape's drawn outline or its filled area meets the box (the
// marquee of the Selection tool). In outline view the fill is not drawn, so only
// the path line counts.
inline bool shapeTouchesBounds(const Shape& s, const Bounds& box, HitMode mode = HitMode::Painted)
{
    if (pathsTouchBounds(s.subpaths, box))
        return true;
    if (mode == HitMode::Outline || !s.style.fill)
        return false;
    // The box may lie entirely inside the fill.
    return pathsContain(s.subpaths, s.fillRule, box.center());
}
