#pragma once
#include <string>
#include "liteui.hpp"
#include "ui/panels/arrow_options.hpp"
#include "core/tools/tool_registry.hpp"
#include "state/app_state.hpp"
#include "state/option_editing.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/artboard_options.hpp"
#include "ui/panels/corner_options.hpp"
#include "ui/panels/text_options.hpp"
#include "ui/panels/wand_options.hpp"
#include "ui/panels/width_options.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/widgets/number_field.hpp"
#include "ui/widgets/slider.hpp"

// Third toolbar: the options of the active tool, a slider and its value for each
// (corner radius and type, pie angles, polygon sides and so on). Built from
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
                               state.activeTool == ToolId::Artboard || styleedit::offersArrows(state, state.activeTool) ||
                               styleedit::offersWidths(state, state)
                           ? Display::None
                           : Display::Flex; };
        bar_.addChild(std::move(none));
        const NumberRing ring = makeNumberRing();
        for (const OptionDef& def : kOptionDefs)
        {
            if (def.tool == ToolId::Rect)
                bar_.addChild(makeCornerChoice(state)); // before the radius it applies to
            bar_.addChild(makeOption(state, damage, ring, def));
            if (def.tool == ToolId::Rect)
                bar_.addChild(makeCornerTypes(state));
        }
        bar_.addChild(makeWandOptions(state));
        bar_.addChild(makeTextOptions(state, damage, ring));
        bar_.addChild(makeArtboardOptions(state));
        bar_.addChild(makeArrowOptions(state, damage, ring));
        bar_.addChild(makeWidthOptions(state));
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

    // "Sides", a slider and a number box, shown while the option's tool is active.
    static View makeOption(AppState& state, DamagePoller& damage, const NumberRing& ring, const OptionDef& def)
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
            [&state, &def](float t) { optionedit::set(state, state, def, std::round(def.min + static_cast<double>(t) * (def.max - def.min))); },
            [&state] { optionedit::beginGesture(state); }, [&state] { optionedit::endGesture(state); }));
        std::string unit = def.unit; // " px" in the table, "px" to the box
        if (!unit.empty() && unit.front() == ' ')
            unit.erase(0, 1);
        group.addChild(makeNumberField(
            damage, 58, ring, {def.min, def.max, 1, unit},
            {.get = [&state, &def] { return def.get(state.options); },
             .set = [&state, &def](double v) { optionedit::set(state, state, def, v); },
             .begin = [&state] { optionedit::beginGesture(state); },
             .end = [&state] { optionedit::endGesture(state); },
             .release = [&state] { state.releaseFocus(); },
             .shown = [&state, &def] { return optionedit::barTool(state, state) == def.tool; },
             .units = [&state, &def] { return def.length ? state.units : LengthUnit::Px; }}));
        return group;
    }

    View bar_;
};
