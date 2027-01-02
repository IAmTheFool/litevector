#pragma once
#include "core/ops/anchor_ops.hpp"
#include "core/tools/tool.hpp"

// Adds an anchor on the shape's segment nearest to `p`, if one is within `tol`.
inline bool addAnchorAt(ToolContext& ctx, NodeId id, Point p, double tol)
{
    const Shape* found = ctx.drawing.find(id);
    if (!found)
        return false;
    for (const Path& path : found->subpaths)
        if (hitAnchor(path, p, tol))
            return false; // on an anchor: never a second one on top of it
    const auto at = nearestSegment(*found, p, tol);
    if (!at)
        return false;
    Shape s = *found;
    Path next = anchorops::insertAnchor(s.subpaths[at->subpath], at->segment, at->t);
    if (next == s.subpaths[at->subpath])
        return false; // at the very end of the segment
    s.subpaths[at->subpath] = std::move(next);
    s.live.reset();
    ctx.drawing.replaceShapes({s});
    if (!ctx.selection.has(id))
        ctx.selection.only(id);
    ctx.selection.onlyAnchor(AnchorRef{id, at->subpath, at->segment + 1});
    return true;
}
