#pragma once
#include <cmath>
#include <string>
#include "core/ops/outline_ops.hpp"
#include "core/text/number_input.hpp"
#include "state/app_state.hpp"

// Object > Simplify and Offset Path. The menu opens a dialog for one number;
// confirming it runs the command and says what happened.
namespace pathcmd
{
using Command = UiState::PathCommand;

inline constexpr double kMaxAmount = 1000; // document units

inline void open(AppState& s, Command command)
{
    if (s.selection.empty())
        return;
    s.finishTool(); // a path still being drawn becomes a shape first
    s.pathCommand = command;
    s.openOverlay(Overlay::PathDialog);
}

// The number the dialog starts with.
inline double lastValue(const AppState& s)
{
    return s.pathCommand == Command::Simplify ? s.simplifyTolerance : s.offsetDistance;
}

// That number as the dialog shows it, in the preferred unit.
inline std::string lastText(const AppState& s) { return units::format(lastValue(s), s.units); }

// Runs the command with what was typed. False, and the dialog stays, when that is
// not a usable number.
inline bool confirm(AppState& s, const std::string& text)
{
    std::optional<double> v = numinput::evaluate(text, units::name(s.units));
    if (v)
        *v *= units::factor(s.units);
    if (text == lastText(s))
        v = lastValue(s); // untouched: no rounding from the unit shown
    const bool simplify = s.pathCommand == Command::Simplify;
    if (!v || std::fabs(*v) > kMaxAmount || (simplify ? *v <= 0 : *v == 0))
    {
        const std::string max = units::format(kMaxAmount, s.units) + " " + units::name(s.units);
        s.notice.set(simplify ? "Enter a tolerance above 0, up to " + max : "Enter a distance from -" + max + " to " + max + ", not 0");
        return false;
    }
    s.closeOverlay(Overlay::PathDialog);
    if (simplify)
    {
        s.simplifyTolerance = *v;
        const auto r = selops::simplify(s.drawing, s.selection, *v);
        s.selection.clearAnchors(); // the indices mean other anchors now
        s.notice.set(r.after < r.before ? "Simplified: " + std::to_string(r.before) + " to " + std::to_string(r.after) + " anchors"
                                        : std::string("Nothing to simplify at this tolerance"));
    }
    else
    {
        s.offsetDistance = *v;
        if (selops::offsetShapes(s.drawing, s.selection, *v) == 0)
            s.notice.set("Nothing left at this distance");
    }
    s.pruneToDocument();
    return true;
}
} // namespace pathcmd
