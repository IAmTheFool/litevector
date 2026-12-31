#pragma once
#include <cmath>
#include <string>
#include "state/app_state.hpp"

// What the status bar says about the state. Presentation, so it lives beside
// AppState and not in it: the state classes hold data and operations only.

// The zoom as a percentage, e.g. "75%".
inline std::string zoomText(const Viewport& viewport)
{
    return std::to_string(std::lround(viewport.zoom() * 100.0)) + "%";
}

// "x, y" in the preferred unit. In px it is the pixel under the pointer, so the page's
// top left pixel is "0, 0". Outside the page the numbers are negative or past the size.
// Empty when the pointer is not over the canvas.
inline std::string cursorText(const AppState& state)
{
    if (!state.hoverValid())
        return "";
    const Point p = state.hoverDoc();
    if (state.units != LengthUnit::Px)
        return units::format(p.x, state.units) + ", " + units::format(p.y, state.units);
    return std::to_string(static_cast<long>(std::floor(p.x))) + ", " + std::to_string(static_cast<long>(std::floor(p.y)));
}

// One line about the document: "* title  -  816 x 1056 px  -  75%  -  12 shapes (2 selected)".
// (The star means unsaved changes.)
inline std::string statusText(const AppState& state)
{
    const size_t n = state.drawing.shapes().size();
    const size_t picked = state.selection.shapeIds(state.drawing.document()).size(); // shapes, a group counts for its shapes
    return std::string(state.dirty() ? "* " : "") + state.title + "  -  " +
           units::format(state.currentArtboard().width, state.units) + " x " +
           units::format(state.currentArtboard().height, state.units) + " " + units::name(state.units) + "  -  " + zoomText(state.viewport) + "  -  " +
           std::to_string(n) + (n == 1 ? " shape" : " shapes") +
           (picked > 0 ? " (" + std::to_string(picked) + " selected)" : "");
}
