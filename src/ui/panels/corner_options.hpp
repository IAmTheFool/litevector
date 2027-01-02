#pragma once
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/option_editing.hpp"
#include "ui/widgets/toggle_button.hpp"

// The Rectangle tool's choices beside its corner radius: which corner the controls
// change, and how it is cut. Both show for selected rectangles too.
inline View cornerGroup(AppState& state)
{
    View group;
    group.style.direction = FlexDirection::Row;
    group.style.alignItems = Align::Center;
    group.style.gap = 4;
    group.style.flexShrink = 0;
    group.style.display = [&state] { return optionedit::barTool(state, state) == ToolId::Rect ? Display::Flex : Display::None; };
    return group;
}

inline View makeCornerChoice(AppState& state)
{
    View group = cornerGroup(state);
    const auto add = [&](const char* label, int corner, const char* tip)
    {
        group.addChild(makeToggleButton(
            label, [&state, corner] { return state.options.corner == corner; },
            [&state, corner] { state.options.corner = corner; }, tip));
    };
    add("All", 0, "Change all four corners");
    add("TL", 1, "Top left corner");
    add("TR", 2, "Top right corner");
    add("BR", 3, "Bottom right corner");
    add("BL", 4, "Bottom left corner");
    return group;
}

inline View makeCornerTypes(AppState& state)
{
    View group = cornerGroup(state);
    const auto add = [&](const char* label, shape::CornerType type, const char* tip)
    {
        group.addChild(makeToggleButton(
            label, [&state, type] { return state.options.shownCorner().type == type; },
            [&state, type]
            {
                state.options.editCorners([type](shape::Corner& c) { c.type = type; });
                optionedit::apply(state, state, ToolId::Rect);
            },
            tip));
    };
    add("Round", shape::CornerType::Round, "Rounded corner");
    add("Inverted", shape::CornerType::Inverted, "Corner rounded inward");
    add("Chamfer", shape::CornerType::Chamfer, "Corner cut straight");
    return group;
}
