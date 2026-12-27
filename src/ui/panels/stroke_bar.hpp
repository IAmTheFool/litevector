#pragma once
#include <cmath>
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/style_editing.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/widgets/slider.hpp"
#include "ui/widgets/toggle_button.hpp"

// Second toolbar: the stroke width and the opacity (sliders with their values), the
// line cap and the line join. Like the palette, each control changes the style new
// shapes get and every selected shape; the sliders do it as ONE undo step per drag.
class StrokeBar
{
public:
    StrokeBar(AppState& state, DamagePoller& damage) : bar_(makeBar(44))
    {
        bar_.style.gap = 8;
        addLabel("Stroke", 42);
        bar_.addChild(makeSlider(
            damage, 120, [&state] { return widthToSlider(state.style.strokeWidth); },
            [&state](float t) { styleedit::setStrokeWidth(state, state, sliderToWidth(t)); },
            [&state] { styleedit::beginGesture(state); }, [&state] { styleedit::endGesture(state); }));
        addValue([&state] { return numberText(state.style.strokeWidth); }, 34);
        addGap(10);
        addLabel("Opacity", 52);
        bar_.addChild(makeSlider(
            damage, 110, [&state] { return opacityToSlider(styleedit::shownOpacity(state, state)); },
            [&state](float t) { styleedit::setOpacity(state, state, sliderToOpacity(t)); },
            [&state] { styleedit::beginGesture(state); }, [&state] { styleedit::endGesture(state); }));
        addValue([&state] { return std::to_string(static_cast<int>(std::lround(styleedit::shownOpacity(state, state) * 100.0f))) + "%"; }, 40);
        addGap(10);
        addLabel("Cap", 28);
        addCap(state, "Butt", StrokeCap::Butt);
        addCap(state, "Round", StrokeCap::Round);
        addCap(state, "Square", StrokeCap::Square);
        addGap(10);
        addLabel("Join", 30);
        addJoin(state, "Miter", StrokeJoin::Miter);
        addJoin(state, "Round", StrokeJoin::Round);
        addJoin(state, "Bevel", StrokeJoin::Bevel);
    }
    StrokeBar(const StrokeBar&) = delete;
    StrokeBar& operator=(const StrokeBar&) = delete;

    View& view() { return bar_; }

private:
    // "2", "2.5": whole numbers without a point, halves with one.
    static std::string numberText(float v)
    {
        const float r = std::round(v * 2.0f) / 2.0f;
        return r == std::floor(r) ? std::to_string(static_cast<int>(r)) : std::to_string(static_cast<int>(std::floor(r))) + ".5";
    }
    void addGap(float w)
    {
        View gap;
        gap.style.width = Size::pixel(w);
        gap.style.flexShrink = 0;
        bar_.addChild(std::move(gap));
    }
    void addLabel(const std::string& text, float width)
    {
        View box;
        box.style.width = Size::pixel(width);
        box.style.flexShrink = 0;
        Text t;
        t.label = text;
        t.fontSize = 13;
        t.color = Color{170, 170, 175};
        box.addChild(t);
        bar_.addChild(std::move(box));
    }
    // A value that follows the style, in a fixed-width box so the bar does not jitter.
    void addValue(std::function<std::string()> value, float width)
    {
        View box;
        box.style.width = Size::pixel(width);
        box.style.flexShrink = 0;
        Text t;
        t.label = std::move(value);
        t.fontSize = 13;
        t.color = Color{220, 220, 225};
        box.addChild(t);
        bar_.addChild(std::move(box));
    }
    void addCap(AppState& state, const char* name, StrokeCap cap)
    {
        bar_.addChild(makeToggleButton(
            name, [&state, cap] { return state.style.cap == cap; }, [&state, cap] { styleedit::setCap(state, state, cap); },
            std::string("Line cap: ") + name));
    }
    void addJoin(AppState& state, const char* name, StrokeJoin join)
    {
        bar_.addChild(makeToggleButton(
            name, [&state, join] { return state.style.join == join; },
            [&state, join] { styleedit::setJoin(state, state, join); }, std::string("Line join: ") + name));
    }
    View bar_;
};
