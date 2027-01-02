#pragma once
// The width profile controls in the tool options bar: the profile (a click picks
// the next), save or forget it, and flip it.
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/stroke_editing.hpp"
#include "ui/widgets/toggle_button.hpp"

inline View makeWidthOptions(AppState& state)
{
    View group;
    group.style.direction = FlexDirection::Row;
    group.style.alignItems = Align::Center;
    group.style.gap = 6;
    group.style.flexShrink = 0;
    group.style.display = [&state]
    { return styleedit::offersWidths(state, state) ? Display::Flex : Display::None; };

    Text t;
    t.label = std::function<std::string()>(
        [&state] { return "Profile: " + styleedit::profileName(state, state.style.widths); });
    t.fontSize = 12;
    t.color = Color{225, 225, 230};
    View pick;
    pick.style.width = Size::pixel(140);
    pick.style.padding = EdgeInsets{4, 8, 4, 8};
    pick.style.backgroundColor = Color{70, 70, 75, 255};
    pick.style.hoverColor = Color{90, 90, 96, 255};
    pick.style.borderRadius = 4.0f;
    pick.style.flexShrink = 0;
    pick.style.cursor = Cursor::Pointer;
    pick.tooltip = std::string("Width profile of the stroke: click for the next");
    pick.onClick = [&state](PointerEvent&)
    { styleedit::setWidthProfile(state, state, styleedit::nextProfile(state, state.style.widths)); };
    pick.addChild(t);
    group.addChild(pick);

    group.addChild(makeToggleButton(
        "Saved",
        [&state] { return styleedit::profileName(state, state.style.widths).rfind("Saved", 0) == 0; },
        [&state] { styleedit::toggleSavedProfile(state); }, "Keep this profile for other paths, or forget it"));
    group.addChild(makeToggleButton(
        "Flip", [] { return false; }, [&state] { styleedit::flipProfile(state, state); },
        "Run the profile the other way along the path"));
    return group;
}
