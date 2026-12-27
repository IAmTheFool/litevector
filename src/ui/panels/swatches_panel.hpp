#pragma once
#include <cstddef>
#include <functional>
#include <optional>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/swatch_commands.hpp"
#include "state/swatch_grid.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/shape_paint.hpp"

// The document's swatches, above the Layers panel. Press a swatch to use it on
// the front square; "+" saves what that square holds, "-" deletes the outlined
// swatch.
class SwatchesPanel
{
public:
    SwatchesPanel(AppState& state, DamagePoller& damage) : state_(state)
    {
        panel_.isCanvas = true;
        panel_.style.width = Size::full();
        panel_.style.height = std::function<Size()>(
            [&state] { return Size::pixel(swatchgrid::height(state.drawing.document().swatches.size())); });
        panel_.style.flexShrink = 0;
        panel_.style.backgroundColor = Color{45, 45, 48};
        panel_.style.cursor = Cursor::Pointer;
        panel_.onPaint = [this](CanvasContext& ctx) { paint(ctx); };
        panel_.canvasDamage = damage.watch(
            [this]
            {
                if (state_.drawing.revision() == revision_ && state_.targetPaint() == shown_)
                    return false;
                revision_ = state_.drawing.revision();
                shown_ = state_.targetPaint();
                return true;
            });
        panel_.onPointerDown = [this](PointerEvent& e) { press(e); };
    }
    SwatchesPanel(const SwatchesPanel&) = delete;
    SwatchesPanel& operator=(const SwatchesPanel&) = delete;

    View& view() { return panel_; }

private:
    void press(PointerEvent& e)
    {
        e.stopPropagation();
        if (e.button != MouseButton::Left || state_.overlays().dialogOpen())
            return;
        const auto at = swatchgrid::hit(e.x, e.y, state_.drawing.document().swatches.size());
        if (at.part == swatchgrid::Part::Add)
            swatchcmd::add(state_, state_);
        else if (at.part == swatchgrid::Part::Remove)
            swatchcmd::remove(state_, state_);
        else if (at.part == swatchgrid::Part::Swatch)
            swatchcmd::use(state_, state_, at.index);
    }

    void paint(CanvasContext& ctx)
    {
        using namespace swatchgrid;
        const auto& swatches = state_.drawing.document().swatches;
        const auto current = swatchcmd::current(state_, state_);
        ctx.setFont("", 13);
        ctx.setTextAlign(TextAlign::Start);
        ctx.setTextBaseline(TextBaseline::Middle);
        ctx.setFillColor(Color{225, 225, 228});
        ctx.fillText("Swatches", kLeft + 2, kHeader / 2);
        button(ctx, kAddX, true, swatchcmd::canAdd(state_, state_));
        button(ctx, kRemoveX, false, current.has_value());
        if (swatches.empty())
        {
            ctx.setFillColor(Color{130, 130, 135});
            ctx.fillText("+ saves the front color", kLeft + 2, kHeader + kCell / 2);
        }
        for (std::size_t i = 0; i < swatches.size(); ++i)
            square(ctx, swatches[i], cellX(i), cellY(i), current == i);
    }

    static void button(CanvasContext& ctx, float x, bool plus, bool enabled)
    {
        using namespace swatchgrid;
        const float cx = x + kButton / 2, cy = kHeader / 2;
        ctx.setStrokeColor(enabled ? Color{225, 225, 228} : Color{95, 95, 100});
        ctx.setLineWidth(1.6f);
        ctx.beginPath();
        ctx.moveTo(cx - 5, cy);
        ctx.lineTo(cx + 5, cy);
        if (plus)
        {
            ctx.moveTo(cx, cy - 5);
            ctx.lineTo(cx, cy + 5);
        }
        ctx.stroke();
    }

    static void square(CanvasContext& ctx, const Paint& p, float x, float y, bool current)
    {
        constexpr float s = swatchgrid::kSquare, half = s / 2;
        // A checkerboard under it, so that see-through colors read as such.
        ctx.setFillColor(Color{205, 205, 208});
        ctx.fillRect(x, y, s, s);
        ctx.setFillColor(Color{150, 150, 155});
        ctx.fillRect(x + half, y, half, half);
        ctx.fillRect(x, y + half, half, half);
        if (const Rgba8* c = p.solid())
            ctx.setFillColor(shapeColor(*c, 1.0f));
        else
        {
            Gradient g = *p.gradient();
            fitGradient(g, Bounds{static_cast<double>(x), static_cast<double>(y), static_cast<double>(x + s),
                                  static_cast<double>(y + s)});
            ctx.setFillGradient(toCanvasGradient(g, 1.0f));
        }
        ctx.fillRect(x, y, s, s);
        ctx.setStrokeColor(current ? Color{70, 150, 240} : Color{110, 110, 115});
        ctx.setLineWidth(current ? 3.0f : 1.0f);
        ctx.strokeRect(x, y, s, s);
    }

    AppState& state_;
    View panel_;
    unsigned revision_ = ~0u;
    std::optional<Paint> shown_;
};
