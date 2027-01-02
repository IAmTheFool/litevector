#pragma once
#include <functional>
#include <string>
#include <utility>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/stroke_editing.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/widgets/number_field.hpp"
#include "ui/widgets/toggle_button.hpp"

// Under the stroke bar (which is full at the default width): alignment, up to
// three dash and gap pairs, the dash offset, fitting to corners and the miter
// limit. As there, a change goes to new shapes and the selection.
class StrokeStyleBar
{
public:
    StrokeStyleBar(AppState& state, DamagePoller& damage) : bar_(makeBar(34))
    {
        bar_.style.gap = 6;
        addText([] { return std::string("Align"); }, kLabel, 34.0f);
        for (const auto& [name, align] : {std::pair{"Center", StrokeAlign::Center},
                                          std::pair{"Inside", StrokeAlign::Inside},
                                          std::pair{"Outside", StrokeAlign::Outside}})
            bar_.addChild(makeToggleButton(
                name, [&state, align] { return state.style.align == align; },
                [&state, align] { styleedit::setAlign(state, state, align); },
                std::string("Stroke of a closed path: ") + name));
        addText([] { return std::string("Dash, gap"); }, kLabel, 62.0f);
        for (int i = 0; i < 6; ++i)
            addNumber(
                state, damage, 42, {0, kMaxDash, 0.5, "", i == 0 ? "solid" : (i % 2 == 0 ? "-" : "=")},
                [&state, i] { return static_cast<double>(styleedit::dashSlot(state.style, i)); },
                [&state, i](double v) { styleedit::setDashSlot(state, state, i, static_cast<float>(v)); });
        addText([] { return std::string("Offset"); }, kLabel, 40.0f);
        addNumber(
            state, damage, 48, {0, static_cast<double>(kMaxDashOffset), 0.5, ""},
            [&state] { return static_cast<double>(state.style.dashOffset); },
            [&state](double v) { styleedit::setDashOffset(state, state, static_cast<float>(v)); });
        bar_.addChild(makeToggleButton(
            "Fit corners", [&state] { return state.style.fitDashes; },
            [&state] { styleedit::setFitDashes(state, state, !state.style.fitDashes); },
            std::string("Center a dash on every corner and end")));
        addText([] { return std::string("Miter"); }, kLabel, 36.0f);
        addNumber(
            state, damage, 42, {kMinMiterLimit, kMaxMiterLimit, 0.5, ""},
            [&state] { return static_cast<double>(state.style.miterLimit); },
            [&state](double v) { styleedit::setMiterLimit(state, state, static_cast<float>(v)); });
    }
    StrokeStyleBar(const StrokeStyleBar&) = delete;
    StrokeStyleBar& operator=(const StrokeStyleBar&) = delete;

    View& view() { return bar_; }

private:
    void addText(std::function<std::string()> label, Color color, float width)
    {
        View box;
        box.style.width = Size::pixel(width);
        box.style.flexShrink = 0;
        Text t;
        t.label = std::move(label);
        t.fontSize = 13;
        t.color = color;
        box.addChild(t);
        bar_.addChild(std::move(box));
    }
    void addNumber(AppState& state, DamagePoller& damage, float width, NumberSpec spec, std::function<double()> value,
                   std::function<void(double)> setValue)
    {
        bar_.addChild(makeNumberField(damage, width, ring_, std::move(spec),
                                      {.get = std::move(value),
                                       .set = std::move(setValue),
                                       .begin = [&state] { styleedit::beginGesture(state); },
                                       .end = [&state] { styleedit::endGesture(state); },
                                       .release = [&state] { state.releaseFocus(); },
                                       .units = [&state] { return state.units; }}));
    }
    static constexpr Color kLabel{170, 170, 175};
    NumberRing ring_ = makeNumberRing();
    View bar_;
};
