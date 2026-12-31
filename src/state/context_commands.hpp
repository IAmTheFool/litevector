#pragma once
#include "state/app_state.hpp"
#include "state/text_commands.hpp"

// What a right click on the canvas does before its menu opens.
namespace contextcmd
{
// Makes the menu act on what was clicked: a shape that is not selected becomes
// the selection (its group, as a click would). A click on the selection or on
// nothing leaves it. Text being typed is ended first.
inline void prepare(AppState& state, Point p)
{
    if (textcmd::editing(state))
        state.finishTool();
    ToolContext ctx = state.toolContext();
    const auto hit = ctx.hit(p);
    if (!hit)
        return;
    const NodeId unit = ctx.unitOf(*hit);
    if (!state.selection.has(unit) && !state.selection.covers(state.drawing.document(), *hit))
        state.selection.only(unit);
}
} // namespace contextcmd
