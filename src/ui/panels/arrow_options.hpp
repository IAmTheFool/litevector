#pragma once
// The arrowhead controls in the tool options bar: a head and its size for each
// end of an open path, a swap, and where the tip sits.
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/stroke_editing.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/number_field.hpp"
#include "ui/widgets/toggle_button.hpp"

namespace arrowoptions
{
// A button that names the head of one end; each click picks the next one.
inline View makeHeadButton(AppState& state, bool start)
{
    const auto current = [&state, start] { return start ? state.style.startArrow : state.style.endArrow; };
    Text t;
    t.label = std::function<std::string()>(
        [current, start]
        { return std::string(start ? "Start: " : "End: ") + kArrowheadNames[static_cast<int>(current())]; });
    t.fontSize = 12;
    t.color = Color{225, 225, 230};
    View b;
    b.style.width = Size::pixel(100);
    b.style.padding = EdgeInsets{4, 8, 4, 8};
    b.style.backgroundColor = Color{70, 70, 75, 255};
    b.style.hoverColor = Color{90, 90, 96, 255};
    b.style.borderRadius = 4.0f;
    b.style.borderWidth = 1.0f;
    b.style.borderColor = Color{90, 90, 95, 255};
    b.style.flexShrink = 0;
    b.style.cursor = Cursor::Pointer;
    b.tooltip = std::string(start ? "Arrowhead at the start of an open path"
                                  : "Arrowhead at the end of an open path");
    b.onClick = [&state, start, current](PointerEvent&)
    {
        const int next = (static_cast<int>(current()) + 1) % kArrowheadCount;
        styleedit::setArrow(state, state, start, static_cast<Arrowhead>(next));
    };
    b.addChild(t);
    return b;
}
} // namespace arrowoptions

inline View makeArrowOptions(AppState& state, DamagePoller& damage, const NumberRing& ring)
{
    View group;
    group.style.direction = FlexDirection::Row;
    group.style.alignItems = Align::Center;
    group.style.gap = 6;
    group.style.flexShrink = 0;
    group.style.display = [&state]
    { return styleedit::offersArrows(state, state.activeTool) ? Display::Flex : Display::None; };
    const auto size = [&state, &damage, &ring](bool start)
    {
        return makeNumberField(
            damage, 48, ring, {kMinArrowScale * 100, kMaxArrowScale * 100, 10, "%"},
            {.get = [&state, start]
             { return static_cast<double>(start ? state.style.startArrowScale : state.style.endArrowScale) * 100; },
             .set = [&state, start](double v)
             { styleedit::setArrowScale(state, state, start, static_cast<float>(v / 100)); },
             .begin = [&state] { styleedit::beginGesture(state); },
             .end = [&state] { styleedit::endGesture(state); },
             .release = [&state] { state.releaseFocus(); },
             .units = [&state] { return state.units; }});
    };
    group.addChild(arrowoptions::makeHeadButton(state, true));
    group.addChild(size(true));
    group.addChild(makeToggleButton(
        "Swap", [] { return false; }, [&state] { styleedit::swapArrows(state, state); }, "Swap the two ends"));
    group.addChild(arrowoptions::makeHeadButton(state, false));
    group.addChild(size(false));
    group.addChild(makeToggleButton(
        "Tip past end", [&state] { return state.style.arrowTip == ArrowTip::Beyond; },
        [&state]
        {
            styleedit::setArrowTip(state, state,
                                   state.style.arrowTip == ArrowTip::Beyond ? ArrowTip::AtEnd : ArrowTip::Beyond);
        },
        "Add the head beyond the end of the path"));
    return group;
}
