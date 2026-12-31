#pragma once
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/style_editing.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/widgets/number_field.hpp"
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
            state, damage, "Dash", {0, kMaxDash, 0.5, "px", "solid"},
            [&state] { return dashToSlider(state.style.dash); },
            [&state](float t) { styleedit::setDash(state, state, sliderToDash(t)); },
            [&state] { return static_cast<double>(state.style.dash); },
            [&state](double v) { styleedit::setDash(state, state, static_cast<float>(v)); });
        add(
            state, damage, "Gap", {0, kMaxDash, 0.5, "px", "= dash"},
            [&state] { return dashToSlider(state.style.gap); },
            [&state](float t) { styleedit::setGap(state, state, sliderToDash(t)); },
            [&state] { return static_cast<double>(state.style.gap); },
            [&state](double v) { styleedit::setGap(state, state, static_cast<float>(v)); });
        add(
            state, damage, "Miter limit", {kMinMiterLimit, kMaxMiterLimit, 0.5, ""},
            [&state] { return miterLimitToSlider(state.style.miterLimit); },
            [&state](float t) { styleedit::setMiterLimit(state, state, sliderToMiterLimit(t)); },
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
    void add(AppState& state, DamagePoller& damage, const std::string& name, NumberSpec spec, std::function<float()> get,
             std::function<void(float)> set, std::function<double()> value, std::function<void(double)> setValue)
    {
        addText([name] { return name; }, Color{170, 170, 175}, name.size() > 4 ? 74.0f : 34.0f);
        const auto begin = [&state] { styleedit::beginGesture(state); };
        const auto end = [&state] { styleedit::endGesture(state); };
        bar_.addChild(makeSlider(damage, 140, std::move(get), std::move(set), begin, end));
        bar_.addChild(makeNumberField(damage, 58, ring_, std::move(spec),
                                      {.get = std::move(value),
                                       .set = std::move(setValue),
                                       .begin = begin,
                                       .end = end,
                                       .release = [&state] { state.releaseFocus(); },
                                       .units = [&state] { return state.units; }}));
    }
    NumberRing ring_ = makeNumberRing();
    View bar_;
};
