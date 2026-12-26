#pragma once
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/style_editing.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/widgets/slider.hpp"

// Under the stroke bar (which is full at the default width): dash, gap and miter
// limit. As there, a change goes to new shapes and the selection, one undo step
// per drag.
class StrokeStyleBar
{
public:
    StrokeStyleBar(AppState& state, DamagePoller& damage) : bar_(makeBar(34))
    {
        bar_.style.gap = 8;
        add(
            state, damage, "Dash", [&state] { return dashToSlider(state.style.dash); },
            [&state](float t) { styleedit::setDash(state, state, sliderToDash(t)); },
            [&state] { return state.style.dash > 0.0f ? numberText(state.style.dash) : std::string("solid"); });
        add(
            state, damage, "Gap", [&state] { return dashToSlider(state.style.gap); },
            [&state](float t) { styleedit::setGap(state, state, sliderToDash(t)); },
            [&state] { return state.style.gap > 0.0f ? numberText(state.style.gap) : std::string("= dash"); });
        add(
            state, damage, "Miter limit", [&state] { return miterLimitToSlider(state.style.miterLimit); },
            [&state](float t) { styleedit::setMiterLimit(state, state, sliderToMiterLimit(t)); },
            [&state] { return numberText(state.style.miterLimit); });
    }
    StrokeStyleBar(const StrokeStyleBar&) = delete;
    StrokeStyleBar& operator=(const StrokeStyleBar&) = delete;

    View& view() { return bar_; }

private:
    // "4", "4.5": the values are whole numbers or halves.
    static std::string numberText(float v)
    {
        const int halves = static_cast<int>(v * 2.0f + 0.5f);
        return std::to_string(halves / 2) + (halves % 2 ? ".5" : "");
    }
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
    void add(AppState& state, DamagePoller& damage, const std::string& name, std::function<float()> get,
             std::function<void(float)> set, std::function<std::string()> value)
    {
        addText([name] { return name; }, Color{170, 170, 175}, name.size() > 4 ? 74.0f : 34.0f);
        bar_.addChild(makeSlider(
            damage, 140, std::move(get), std::move(set), [&state] { styleedit::beginGesture(state); },
            [&state] { styleedit::endGesture(state); }));
        addText(std::move(value), Color{220, 220, 225}, 52);
    }
    View bar_;
};
