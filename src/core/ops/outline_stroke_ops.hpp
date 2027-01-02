#pragma once
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/stroke_outline.hpp"

// Outline Stroke: the stroke of each selected shape becomes a filled shape that
// can be edited and combined like any other.
namespace selops
{
enum class OutlineOutcome : std::uint8_t
{
    Done,
    NoStroke, // nothing selected has a stroke to outline
    Failed,   // too many dashes, or the engine could not do it; nothing changed
};

namespace detail
{
// A mask is left alone: its stroke is not painted.
inline bool hasStroke(const Shape& s) { return s.style.stroke.has_value() && !s.clipping; }

// Whether filling the paths could paint anything: a straight line cannot.
inline bool enclosesArea(const Shape& s)
{
    for (const Path& p : s.subpaths)
        if (p.anchors.size() > 2 || (p.anchors.size() == 2 && !p.segment(0).isStraight()))
            return true;
    return false;
}
} // namespace detail

inline bool canOutlineStroke(const Drawing& d, const Selection& sel)
{
    for (const NodeId id : structure::editableShapes(d.document(), sel.shapeIds(d.document())))
        if (detail::hasStroke(*d.find(id)))
            return true;
    return false;
}

// One undo step. A shape with a fill keeps it, and its stroke becomes a new
// shape just above; without a fill the shape itself turns into the outline. The
// outlines are what ends up selected.
inline OutlineOutcome outlineStrokes(Drawing& d, Selection& sel)
{
    std::vector<Shape> changed;
    std::vector<Placed> added;
    std::vector<NodeId> replaced;
    for (const NodeId id : structure::editableShapes(d.document(), sel.shapeIds(d.document())))
    {
        const Shape& before = *d.find(id);
        if (!detail::hasStroke(before))
            continue;
        std::optional<std::vector<Path>> paths = 
            isFrameText(before) ? stroke::outline(outlinePaths(before).inExpression(), before.style)
                                : stroke::outline(before);
        if (!paths)
            return OutlineOutcome::Failed;
        if (paths->empty())
            continue;
        Shape line = before;
        line.subpaths = std::move(*paths);
        line.fillRule = ShapeFillRule::NonZero;
        line.live.reset();
        line.style.fill = before.style.stroke;
        line.style.stroke.reset();
        line.style.dash = line.style.gap = line.style.dash2 = line.style.gap2 = 0.0f;
        line.style.dash3 = line.style.gap3 = line.style.dashOffset = 0.0f;
        line.style.align = StrokeAlign::Center;
        line.style.fitDashes = false;
        line.style.startArrow = line.style.endArrow = Arrowhead::None; // they are paths now
        if (before.style.fill && detail::enclosesArea(before))
        {
            Shape body = before;
            body.style.stroke.reset();
            changed.push_back(std::move(body));
            added.push_back({id, true, std::move(line)});
        }
        else
        {
            changed.push_back(std::move(line));
            replaced.push_back(id);
        }
    }
    if (changed.empty())
        return OutlineOutcome::NoStroke;
    std::vector<NodeId> outlines = d.insertBeside(changed, std::move(added));
    outlines.insert(outlines.end(), replaced.begin(), replaced.end());
    sel.set(outlines);
    return OutlineOutcome::Done;
}
} // namespace selops
