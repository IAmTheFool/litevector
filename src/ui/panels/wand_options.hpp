#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/widgets/toggle_button.hpp"

// What the Magic Wand compares: a toggle for each, shown with that tool.
inline View makeWandOptions(AppState& state)
{
    View group;
    group.style.direction = FlexDirection::Row;
    group.style.alignItems = Align::Center;
    group.style.gap = 6;
    group.style.flexShrink = 0;
    group.style.display = [&state] { return state.activeTool == ToolId::MagicWand ? Display::Flex : Display::None; };
    const auto add = [&](const char* label, bool ToolOptions::*field, const char* tip)
    {
        group.addChild(makeToggleButton(
            label, [&state, field] { return state.options.*field; },
            [&state, field] { state.options.*field = !(state.options.*field); }, tip));
    };
    add("Fill", &ToolOptions::wandFill, "Same fill color");
    add("Stroke", &ToolOptions::wandStroke, "Same stroke color");
    add("Width", &ToolOptions::wandWidth, "Same stroke width");
    add("Opacity", &ToolOptions::wandOpacity, "Same opacity");
    add("Blend", &ToolOptions::wandBlend, "Same blend mode");
    return group;
}
