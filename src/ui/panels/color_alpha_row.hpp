#pragma once
#include <cmath>
#include <memory>
#include <string>
#include "liteui.hpp"
#include "core/style/style_defaults.hpp"
#include "state/app_state.hpp"
#include "state/style_editing.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/number_field.hpp"
#include "ui/widgets/slider.hpp"

// The color popup's alpha row: how see-through the target color is, as a slider
// and a number box. A drag is one undo step; with no color there is nothing to set.
inline View makeAlphaRow(AppState& state, DamagePoller& damage, float width)
{
    static constexpr float kLabelW = 38, kValueW = 46, kGap = 6;
    auto alpha = [&state] { return state.targetColor().value_or(Rgba8{0, 0, 0, 255}).a; };

    View row;
    row.style.direction = FlexDirection::Row;
    row.style.alignItems = Align::Center;
    row.style.gap = kGap;

    auto text = [](std::function<std::string()> label, float w)
    {
        View box;
        box.style.width = Size::pixel(w);
        box.style.flexShrink = 0;
        Text t;
        t.label = std::move(label);
        t.fontSize = 13;
        t.color = Color{220, 220, 225};
        box.addChild(t);
        return box;
    };
    row.addChild(text([] { return std::string("Alpha"); }, kLabelW));

    // The slider and the box each repaint when the popup has been reopened.
    auto reopened = [&state]
    {
        return [&state, opening = std::make_shared<unsigned>(~0u)]
        {
            const unsigned now = state.overlays().openings(Overlay::ColorPicker);
            const bool changed = now != *opening;
            *opening = now;
            return changed;
        };
    };
    row.addChild(makeSlider(
        damage, width - kLabelW - kValueW - 2 * kGap, [alpha] { return alphaToSlider(alpha()); },
        [&state](float t) { styleedit::setTargetAlpha(state, state, sliderToAlpha(t)); },
        [&state] { styleedit::beginGesture(state); }, [&state] { styleedit::endGesture(state); },
        reopened()));
    row.addChild(makeNumberField(
        damage, kValueW, makeNumberRing(), {0, 100, 1, "%"},
        {.get = [alpha] { return std::round(static_cast<double>(alphaToSlider(alpha())) * 100.0); },
         .set = [&state](double v) { styleedit::setTargetAlpha(state, state, sliderToAlpha(static_cast<float>(v / 100.0))); },
         .begin = [&state] { styleedit::beginGesture(state); },
         .end = [&state] { styleedit::endGesture(state); },
         .release = [&state] { state.releaseFocus(); },
         .stale = reopened()}));
    return row;
}
