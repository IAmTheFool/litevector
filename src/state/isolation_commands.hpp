#pragma once
#include "core/document/layer_rows.hpp"
#include "state/app_state.hpp"

// Working inside a group (isolation mode), as functions of the state so the tests
// run what the canvas runs. Whenever the scope changes the selection is cleared:
// what was selected may now be out of reach.
namespace isocmd
{
// Double-click at a document point: when it is on a shape inside a group (of the
// current scope), enter that group and select the shape that was clicked, as the
// unit it now is. False (nothing changes) when it is on nothing, or on a shape
// that is in no group.
inline bool enterAt(AppState& s, Point p)
{
    const ToolContext ctx = s.toolContext();
    const std::optional<NodeId> hit = ctx.hit(p);
    if (!hit)
        return false;
    const NodeId unit = ctx.unitOf(*hit);
    if (unit == 0 || !s.scope.enter(s.drawing.document(), unit))
        return false;
    s.finishTool();
    s.selection.clear();
    const NodeId inner = selectionUnit(s.drawing.document(), *hit, unit);
    if (inner != 0)
        s.selection.only(inner);
    ++s.layersRevision;
    return true;
}

// Out of one group, into the one around it (or out of isolation). Esc does this.
// False when not inside a group.
inline bool leave(AppState& s)
{
    if (!s.scope.leave(s.drawing.document()))
        return false;
    s.finishTool();
    s.selection.clear();
    ++s.layersRevision;
    return true;
}

// Straight to a group on the breadcrumb, or with 0 out of isolation.
inline bool goTo(AppState& s, NodeId group)
{
    if (group == 0)
    {
        if (s.scope.isolationRoot == 0)
            return false;
        s.scope.isolationRoot = 0;
    }
    else if (group == s.scope.isolation(s.drawing.document()) || !s.scope.enter(s.drawing.document(), group))
        return false;
    s.finishTool();
    s.selection.clear();
    ++s.layersRevision;
    return true;
}
} // namespace isocmd
