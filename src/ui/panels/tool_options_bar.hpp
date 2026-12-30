#pragma once
#include <cmath>
#include <string>
#include "liteui.hpp"
#include "core/tools/tool_registry.hpp"
#include "state/app_state.hpp"
#include "state/option_editing.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/artboard_options.hpp"
#include "ui/panels/text_options.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/widgets/slider.hpp"

// Third toolbar: the options of the active tool, a slider and its value for each
// (corner radius, polygon sides, star points and inner radius). Built from
// kOptionDefs (core/tools/option_defs.hpp): every option has its controls here all
// the time and shows only while its tool is the active one, so the bar keeps its
// height. The values apply to shapes drawn from now on and to the selected shapes
// that were drawn with them (option_editing.hpp); with the Selection tool the bar
// shows the options of the selected shape.
class ToolOptionsBar
{
public:
    ToolOptionsBar(AppState& state, DamagePoller& damage) : bar_(makeBar(34))
    {
        bar_.style.gap = 8;
        bar_.addChild(makeText([&state] { return std::string(toolName(optionedit::barTool(state, state))); }, Color{170, 170, 175}, 70));
        View none = makeText([] { return std::string("no options"); }, Color{110, 110, 115}, 100);
        none.style.display = [&state] { return hasOptions(optionedit::barTool(state, state)) || showsTextOptions(state) ||
                               state.activeTool == ToolId::Artboard
                           ? Display::None
                           : Display::Flex; };
        bar_.addChild(std::move(none));
        for (const OptionDef& def : kOptionDefs)
            bar_.addChild(makeOption(state, damage, def));
        bar_.addChild(makeTextOptions(state, damage));
        bar_.addChild(makeArtboardOptions(state));
    }
    ToolOptionsBar(const ToolOptionsBar&) = delete;
    ToolOptionsBar& operator=(const ToolOptionsBar&) = delete;

    View& view() { return bar_; }

private:
    static View makeText(std::function<std::string()> label, Color color, float width)
    {
        View box;
        box.style.width = Size::pixel(width);
        box.style.flexShrink = 0;
        Text t;
        t.label = std::move(label);
        t.fontSize = 13;
        t.color = color;
        box.addChild(t);
        return box;
    }

    // "Sides", a slider and the value, shown while the option's tool is active.
    static View makeOption(AppState& state, DamagePoller& damage, const OptionDef& def)
    {
        View group;
        group.style.direction = FlexDirection::Row;
        group.style.alignItems = Align::Center;
        group.style.gap = 8;
        group.style.flexShrink = 0;
        group.style.display = [&state, &def] { return optionedit::barTool(state, state) == def.tool ? Display::Flex : Display::None; };
        group.addChild(makeText([&def] { return std::string(def.label); }, Color{170, 170, 175}, 90));
        group.addChild(makeSlider(
            damage, 160, [&state, &def] { return static_cast<float>(optionFraction(state.options, def)); },
            [&state, &def](float t) { optionedit::set(state, state, def, def.min + static_cast<double>(t) * (def.max - def.min)); },
            [&state] { optionedit::beginGesture(state); }, [&state] { optionedit::endGesture(state); }));
        group.addChild(makeText(
            [&state, &def] { return std::to_string(static_cast<int>(std::lround(def.get(state.options)))) + def.unit; },
            Color{220, 220, 225}, 52));
        return group;
    }

    View bar_;
};
