#pragma once
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"

// Make and Release Compound Path on the selection (see compound_ops.hpp). The
// result is what ends up selected.
namespace selops
{
// Two or more shapes (a group counts for its shapes) can be made one.
inline bool canMakeCompound(const Drawing& d, const Selection& sel) { return sel.shapeIds(d.document()).size() >= 2; }

// Some selected shape has more than one path.
inline bool canReleaseCompound(const Drawing& d, const Selection& sel)
{
    for (NodeId id : sel.shapeIds(d.document()))
        if (const Shape* s = d.find(id); s && s->subpaths.size() > 1)
            return true;
    return false;
}

// Joins the selected shapes into one and selects it. Returns whether it did.
inline bool makeCompound(Drawing& d, Selection& sel)
{
    const NodeId id = d.makeCompound(sel.ids());
    if (id == 0)
        return false;
    sel.only(id);
    return true;
}

// Splits the selected compound shapes and selects all the pieces. Returns whether
// anything was split.
inline bool releaseCompound(Drawing& d, Selection& sel)
{
    const std::vector<NodeId> made = d.releaseCompound(sel.ids());
    if (made.empty())
        return false;
    sel.set(made);
    return true;
}
} // namespace selops
