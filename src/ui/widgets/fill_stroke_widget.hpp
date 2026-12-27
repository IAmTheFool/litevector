#pragma once
#include <memory>
#include <optional>
#include <tuple>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/style_editing.hpp"
#include "ui/color_convert.hpp"
#include "ui/damage_poller.hpp"

// The two overlapping squares of Illustrator's toolbox: the fill (a solid square)
// and the stroke (a square with a thick colored border), the "active" one in
// front. A click on the one at the back brings it to the front (it becomes the
// target of the palette and of the color picker); a click on the one in front
// opens the color picker.
//
// What the squares show is the style: the selection's, while something is
// selected, and the one new shapes get otherwise. "None" is a white square with a
// red slash. The widget repaints when the fill, the stroke or the target changes.
namespace fillstroke_detail
{
inline constexpr float kSize = 44;
inline constexpr float kBox = 26; // each square

inline void paintNone(CanvasContext& ctx, float x, float y, float s)
{
    ctx.setFillColor(Color{255, 255, 255});
    ctx.fillRect(x, y, s, s);
    ctx.setStrokeColor(Color{220, 40, 40});
    ctx.setLineWidth(2);
    ctx.beginPath();
    ctx.moveTo(x + 1, y + s - 1);
    ctx.lineTo(x + s - 1, y + 1);
    ctx.stroke();
}

// A square's look: the color, or the gradient from left to right, opaque.
inline void setSquarePaint(CanvasContext& ctx, float x, const Paint& p)
{
    if (const Rgba8* c = p.solid())
    {
        ctx.setFillColor(toColor(Rgba8{c->r, c->g, c->b, 255}));
        return;
    }
    CanvasGradient g = CanvasGradient::linear(x, 0, x + kBox, 0);
    for (const GradientStop& s : p.gradient()->stops)
        g.addColorStop(s.offset, toColor(Rgba8{s.color.r, s.color.g, s.color.b, 255}));
    ctx.setFillGradient(g);
}

inline void paintFill(CanvasContext& ctx, float x, float y, const std::optional<Paint>& c)
{
    if (c)
    {
        setSquarePaint(ctx, x, *c);
        ctx.fillRect(x, y, kBox, kBox);
    }
    else
        paintNone(ctx, x, y, kBox);
    ctx.setStrokeColor(Color{20, 20, 20});
    ctx.setLineWidth(1);
    ctx.strokeRect(x + 0.5f, y + 0.5f, kBox - 1, kBox - 1);
}

// The stroke square: a thick colored frame with a hole, so the fill shows through.
inline void paintStroke(CanvasContext& ctx, float x, float y, const std::optional<Paint>& c)
{
    const float t = 7;
    ctx.setFillColor(Color{45, 45, 48});
    ctx.fillRect(x, y, kBox, kBox); // hides what is behind the hole's frame
    if (c)
    {
        setSquarePaint(ctx, x, *c);
        ctx.fillRect(x, y, kBox, kBox);
        ctx.setFillColor(Color{45, 45, 48});
        ctx.fillRect(x + t, y + t, kBox - 2 * t, kBox - 2 * t);
    }
    else
    {
        paintNone(ctx, x, y, kBox);
        ctx.setFillColor(Color{45, 45, 48});
        ctx.fillRect(x + t, y + t, kBox - 2 * t, kBox - 2 * t);
    }
    ctx.setStrokeColor(Color{20, 20, 20});
    ctx.setLineWidth(1);
    ctx.strokeRect(x + 0.5f, y + 0.5f, kBox - 1, kBox - 1);
    ctx.strokeRect(x + t - 0.5f, y + t - 0.5f, kBox - 2 * t + 1, kBox - 2 * t + 1);
}
} // namespace fillstroke_detail

inline View makeFillStrokeWidget(AppState& state, DamagePoller& damage)
{
    using namespace fillstroke_detail;
    using Seen = std::tuple<std::optional<Paint>, std::optional<Paint>, ColorTarget>;
    auto seen = std::make_shared<std::optional<Seen>>();
    auto current = [&state] { return Seen{state.style.fill, state.style.stroke, state.target}; };

    // The fill sits at the top left, the stroke at the bottom right; the target
    // is painted last so it is in front.
    constexpr float kFillX = 0, kFillY = 0, kStrokeX = kSize - kBox, kStrokeY = kSize - kBox;

    View v;
    v.isCanvas = true;
    v.style.width = Size::pixel(kSize);
    v.style.height = Size::pixel(kSize);
    v.style.flexShrink = 0;
    v.style.cursor = Cursor::Pointer;
    v.tooltip = "Fill and stroke (X swaps which is in front, Shift+X swaps the colors)";
    v.onPaint = [&state, seen, current](CanvasContext& ctx)
    {
        if (state.target == ColorTarget::Fill)
        {
            paintStroke(ctx, kStrokeX, kStrokeY, state.style.stroke);
            paintFill(ctx, kFillX, kFillY, state.style.fill);
        }
        else
        {
            paintFill(ctx, kFillX, kFillY, state.style.fill);
            paintStroke(ctx, kStrokeX, kStrokeY, state.style.stroke);
        }
        *seen = current();
    };
    v.canvasDamage = damage.watch([seen, current] { return !seen->has_value() || !(**seen == current()); });
    v.onClick = [&state](PointerEvent& e)
    {
        const bool inFill = e.x >= kFillX && e.x < kFillX + kBox && e.y >= kFillY && e.y < kFillY + kBox;
        const bool inStroke = e.x >= kStrokeX && e.x < kStrokeX + kBox && e.y >= kStrokeY && e.y < kStrokeY + kBox;
        // Where they overlap, the one in front wins.
        ColorTarget hit = state.target;
        if (inFill && inStroke)
            hit = state.target;
        else if (inFill)
            hit = ColorTarget::Fill;
        else if (inStroke)
            hit = ColorTarget::Stroke;
        else
            return;
        if (hit == state.target)
            state.openOverlay(Overlay::ColorPicker);
        else
            state.target = hit;
    };
    // Only reported with MSVC's STL, where std::function keeps a small callable in
    // a buffer inside itself and points to it: the analyzer reads that self-pointer
    // as the local's address leaving. The View is returned by value, nothing dangles.
    // NOLINTNEXTLINE(clang-analyzer-core.StackAddressEscape)
    return v;
}
