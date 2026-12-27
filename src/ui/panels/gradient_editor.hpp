#pragma once
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/style_editing.hpp"
#include "ui/color_convert.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/toggle_button.hpp"

// The top of the color popup: Solid, Linear or Radial for the target paint, and
// for a gradient its stops. Press a stop to choose it (the picker below changes
// its color), drag it to move it, press the bar elsewhere to add one. Each press
// and drag is one undo step.
namespace gradient_editor_detail
{
inline constexpr float kBarH = 30, kRampH = 18, kKnob = 6;

inline const Gradient* shown(const AppState& state)
{
    return state.targetPaint() ? state.targetPaint()->gradient() : nullptr;
}

inline View row()
{
    View v;
    v.style.direction = FlexDirection::Row;
    v.style.alignItems = Align::Center;
    v.style.gap = 6;
    return v;
}

inline View kindButton(AppState& state, const char* name, std::optional<GradientKind> kind)
{
    return makeToggleButton(
        name,
        [&state, kind]
        {
            const Gradient* g = shown(state);
            return state.targetPaint() && (g ? std::optional<GradientKind>(g->kind) : std::nullopt) == kind;
        },
        [&state, kind] { styleedit::setPaintKind(state, state, kind); }, std::string(name) + " paint");
}

inline View stopBar(AppState& state, DamagePoller& damage, float width)
{
    struct Local
    {
        std::optional<Paint> painted;
        std::size_t stop = 0;
        unsigned opening = ~0u;
        bool fresh = false, dragging = false;
    };
    auto local = std::make_shared<Local>();
    auto offsetAt = [width](float x) { return std::clamp((x - kKnob) / (width - 2 * kKnob), 0.0f, 1.0f); };

    View v;
    v.isCanvas = true;
    v.style.width = Size::pixel(width);
    v.style.height = Size::pixel(kBarH);
    v.style.flexShrink = 0;
    v.style.cursor = Cursor::Pointer;
    v.style.display = [&state] { return shown(state) ? Display::Flex : Display::None; };
    v.onPaint = [&state, local, width](CanvasContext& ctx)
    {
        local->painted = state.targetPaint();
        local->stop = state.gradientStop;
        local->fresh = true;
        const Gradient* g = shown(state);
        if (!g)
            return;
        CanvasGradient ramp = CanvasGradient::linear(kKnob, 0, width - kKnob, 0);
        for (const GradientStop& s : g->stops)
            ramp.addColorStop(s.offset, toColor(s.color));
        ctx.setFillGradient(ramp);
        ctx.fillRect(kKnob, 0, width - 2 * kKnob, kRampH);
        const std::size_t chosen = std::min(state.gradientStop, g->stops.size() - 1);
        for (std::size_t i = 0; i < g->stops.size(); ++i)
        {
            const float x = kKnob + g->stops[i].offset * (width - 2 * kKnob);
            ctx.beginPath();
            ctx.arc(x, kBarH - kKnob - 1, kKnob - 1, 0, 6.2831853f);
            ctx.setFillColor(toColor(Rgba8{g->stops[i].color.r, g->stops[i].color.g, g->stops[i].color.b, 255}));
            ctx.fill();
            ctx.setStrokeColor(i == chosen ? Color{70, 150, 240, 255} : Color{210, 210, 215, 255});
            ctx.setLineWidth(i == chosen ? 2.5f : 1.0f);
            ctx.stroke();
        }
    };
    v.canvasDamage = damage.watch(
        [&state, local]
        {
            const unsigned opening = state.overlays().openings(Overlay::ColorPicker);
            const bool reopened = opening != local->opening;
            local->opening = opening;
            return reopened || !local->fresh || local->painted != state.targetPaint() || local->stop != state.gradientStop;
        });
    v.onPointerDown = [&state, local, width, offsetAt](PointerEvent& e)
    {
        e.stopPropagation();
        const Gradient* g = shown(state);
        if (!g || local->dragging)
            return;
        local->dragging = true;
        styleedit::beginGesture(state);
        for (std::size_t i = g->stops.size(); i-- > 0;)
            if (std::fabs(e.x - (kKnob + g->stops[i].offset * (width - 2 * kKnob))) <= kKnob)
            {
                state.gradientStop = i;
                return;
            }
        const float t = offsetAt(e.x);
        Gradient next = *g;
        state.gradientStop = addStop(next, t);
        styleedit::changeGradient(state, state, [t](Gradient& each) { addStop(each, t); });
    };
    v.onPointerMove = [&state, local, offsetAt](PointerEvent& e)
    {
        const Gradient* g = shown(state);
        if (!local->dragging || !g || !e.held(MouseButton::Left))
            return;
        const std::size_t i = std::min(state.gradientStop, g->stops.size() - 1);
        const float t = offsetAt(e.x);
        Gradient next = *g;
        state.gradientStop = moveStop(next, i, t);
        styleedit::changeGradient(state, state, [i, t](Gradient& each) { moveStop(each, i, t); });
    };
    auto finish = [&state, local]
    {
        if (!local->dragging)
            return;
        local->dragging = false;
        styleedit::endGesture(state);
    };
    v.onPointerUp = [finish](PointerEvent&) { finish(); };
    v.onPointerCancel = [finish](PointerEvent&) { finish(); };
    return v;
}
} // namespace gradient_editor_detail

inline View makeGradientEditor(AppState& state, DamagePoller& damage, float width)
{
    using namespace gradient_editor_detail;
    View box;
    box.style.direction = FlexDirection::Column;
    box.style.gap = 6;

    View kinds = row();
    kinds.addChild(kindButton(state, "Solid", std::nullopt));
    kinds.addChild(kindButton(state, "Linear", GradientKind::Linear));
    kinds.addChild(kindButton(state, "Radial", GradientKind::Radial));
    box.addChild(std::move(kinds));

    box.addChild(stopBar(state, damage, width));

    View actions = row();
    actions.style.display = [&state] { return shown(state) ? Display::Flex : Display::None; };
    actions.addChild(makeToggleButton(
        "Delete stop", [] { return false; },
        [&state]
        {
            const Gradient* g = shown(state);
            if (!g)
                return;
            const std::size_t i = std::min(state.gradientStop, g->stops.size() - 1);
            styleedit::changeGradient(state, state, [i](Gradient& each) { removeStop(each, i); });
            state.gradientStop = i > 0 ? i - 1 : 0;
        },
        "Delete the chosen stop (a gradient keeps two)"));
    actions.addChild(makeToggleButton(
        "Reverse", [] { return false; },
        [&state] { styleedit::changeGradient(state, state, [](Gradient& each) { reverseStops(each); }); },
        "Reverse the order of the colors"));
    box.addChild(std::move(actions));
    return box;
}
