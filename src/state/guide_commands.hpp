#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>
#include "state/app_state.hpp"

// Guides, as functions of the state: pulled out of a ruler, moved, put back on the
// ruler to take them away. The change is made once, when the button is let go, so a
// whole drag is ONE undo step.
namespace guidecmd
{
// How close (screen units) a press must be to a guide to take hold of it.
inline constexpr double kGrabPx = 4;

// The guide a press at this position (in document units, `px` document units to a
// screen unit) takes hold of, if any: the nearest one within kGrabPx.
inline std::optional<int> guideAt(const AppState& s, Point p, double px)
{
    if (!s.showGuides)
        return std::nullopt;
    std::optional<int> best;
    double bestDist = kGrabPx * px;
    const std::vector<Guide>& guides = s.drawing.document().guides;
    for (std::size_t i = 0; i < guides.size(); ++i)
    {
        const double d = std::fabs((guides[i].vertical ? p.x : p.y) - guides[i].pos);
        if (d <= bestDist)
        {
            bestDist = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

// Starts a new guide (`index` -1) or takes hold of an old one.
inline void begin(AppState& s, bool vertical, int index, double pos)
{
    s.guideDrag = {true, index, vertical, pos, false};
    ++s.guideRevision;
}

// The pointer moved: `overRuler` when it is on a ruler (or off the canvas).
inline void move(AppState& s, double pos, bool overRuler)
{
    if (!s.guideDrag.active)
        return;
    s.guideDrag.pos = pos;
    s.guideDrag.overRuler = overRuler;
    ++s.guideRevision;
}

// The button was let go: a new guide is added, an old one moved, or taken away when
// it was put back on a ruler. False when nothing changed.
inline bool end(AppState& s)
{
    if (!s.guideDrag.active)
        return false;
    const AppState::GuideDrag d = s.guideDrag;
    s.guideDrag = {};
    ++s.guideRevision;
    std::vector<Guide> guides = s.drawing.document().guides;
    const bool known = d.index >= 0 && static_cast<std::size_t>(d.index) < guides.size();
    if (d.index >= 0 && !known)
        return false; // the guide went away meanwhile
    if (known && d.overRuler)
        guides.erase(guides.begin() + d.index);
    else if (known)
        guides[static_cast<std::size_t>(d.index)].pos = d.pos;
    else if (!d.overRuler)
        guides.push_back({d.vertical, d.pos});
    return s.drawing.setGuides(guides);
}

inline void cancel(AppState& s)
{
    s.guideDrag = {};
    ++s.guideRevision;
}

inline bool clearAll(AppState& s) { return s.drawing.setGuides({}); }

inline void toggleRulers(AppState& s) { s.showRulers = !s.showRulers; }
inline void toggleGuides(AppState& s) { s.showGuides = !s.showGuides; }
inline void toggleGrid(AppState& s) { s.showGrid = !s.showGrid; }
inline void toggleSnap(AppState& s) { s.snapEnabled = !s.snapEnabled; }
} // namespace guidecmd
