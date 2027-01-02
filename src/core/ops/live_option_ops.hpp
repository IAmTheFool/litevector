#pragma once
#include <cmath>
#include <optional>
#include "core/document/shape_transform.hpp"
#include "core/tools/option_defs.hpp"

// Connects the tool options to shapes that were drawn with them (LiveShape): reading
// a shape's values into the options, and writing the options into a shape.
namespace liveopt
{
// The tool whose options a shape of this kind has.
inline ToolId toolFor(LiveKind k)
{
    switch (k)
    {
    case LiveKind::Rect:
        return ToolId::Rect;
    case LiveKind::Polygon:
        return ToolId::Polygon;
    case LiveKind::Star:
        return ToolId::Star;
    case LiveKind::Ellipse:
        return ToolId::Ellipse;
    }
    return ToolId::Select;
}

// How much the shape's units are stretched in the document: a corner radius of 5
// in the shape's own units looks 5 * this long.
inline double unitScale(const LiveShape& l) { return std::sqrt(std::fabs(l.placement.a * l.placement.d - l.placement.b * l.placement.c)); }

// The tool whose options this shape has, if it still is what it was drawn as.
inline std::optional<ToolId> toolOf(const Shape& s)
{
    const LiveShape* l = liveOf(s);
    if (!l)
        return std::nullopt;
    return toolFor(l->kind);
}

// Copies the shape's own values into the options (the ones of its kind). False when
// the shape is not live.
inline bool read(ToolOptions& o, const Shape& s)
{
    const LiveShape* l = liveOf(s);
    if (!l)
        return false;
    switch (l->kind)
    {
    case LiveKind::Rect:
        o.corners = l->corners;
        for (shape::Corner& c : o.corners)
            c.radius *= unitScale(*l);
        break;
    case LiveKind::Ellipse:
        o.pieStart = static_cast<int>(std::lround(l->pieStart));
        o.pieEnd = static_cast<int>(std::lround(l->pieEnd));
        break;
    case LiveKind::Polygon:
        o.polygonSides = l->count;
        break;
    case LiveKind::Star:
        o.starPoints = l->count;
        o.starInnerPercent = l->innerPercent;
        break;
    }
    return true;
}

// Live corners survive a change of options: anchor by anchor while their number
// stays, else (more or fewer sides) when all of them were rounded alike.
inline void keepCorners(Path& next, const Path& old)
{
    if (old.anchors.empty())
        return;
    const Anchor& first = old.anchors.front();
    const bool alike = std::all_of(old.anchors.begin(), old.anchors.end(),
                                   [&](const Anchor& a) { return a.radius == first.radius && a.corner == first.corner; });
    const bool same = old.anchors.size() == next.anchors.size();
    if (!same && !alike)
        return;
    for (std::size_t i = 0; i < next.anchors.size(); ++i)
    {
        next.anchors[i].radius = old.anchors[same ? i : 0].radius;
        next.anchors[i].corner = old.anchors[same ? i : 0].corner;
    }
}

// Gives the shape the options of its kind and makes its path again, in the same
// place, size and angle. False (nothing changed) when the shape is not live or the
// tool is not the one for its kind.
inline bool write(Shape& s, ToolId tool, const ToolOptions& o)
{
    const LiveShape* current = liveOf(s);
    if (!current || toolFor(current->kind) != tool)
        return false;
    LiveShape l = *current;
    switch (l.kind)
    {
    case LiveKind::Rect:
        if (const double k = unitScale(l); k > 0)
        {
            l.corners = o.corners;
            for (shape::Corner& c : l.corners)
                c.radius /= k;
        }
        break;
    case LiveKind::Ellipse:
        l.pieStart = std::clamp(o.pieStart, 0, 360);
        l.pieEnd = std::clamp(o.pieEnd, 0, 360);
        break;
    case LiveKind::Polygon:
        l.count = std::clamp(o.polygonSides, kMinLiveCount, kMaxLiveCount);
        break;
    case LiveKind::Star:
        l.count = std::clamp(o.starPoints, kMinLiveCount, kMaxLiveCount);
        l.innerPercent = std::clamp(o.starInnerPercent, 1, 99);
        break;
    }
    s.live = l;
    Path next = livePath(l);
    keepCorners(next, s.subpaths.front());
    s.subpaths = {std::move(next)};
    return true;
}
} // namespace liveopt
