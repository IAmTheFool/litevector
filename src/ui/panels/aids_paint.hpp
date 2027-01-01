#pragma once
#include <cmath>
#include <string>
#include "liteui.hpp"
#include "core/ops/transform_ops.hpp"
#include "core/units/length.hpp"
#include "core/viewport/ruler.hpp"
#include "state/ui_state.hpp"
#include "ui/panels/page_geometry.hpp"

// The drawing aids over the canvas: a grid, the guides, and the rulers along the top
// and left edges (View menu). All are placed from the page geometry, so they move
// with the view; none of them is part of an export.
inline constexpr float kRulerSize = 18;

// The width of the left ruler and the height of the top one (0 when hidden).
inline float rulerInset(const UiState& ui) { return ui.showRulers ? kRulerSize : 0.0f; }

inline void paintGrid(CanvasContext& ctx, const PageGeometry& pg, double wanted, float w, float h)
{
    const double spacing = ruler::gridSpacingFor(wanted, static_cast<double>(pg.k));
    const double step = spacing * static_cast<double>(pg.k);
    if (!(spacing > 0) || !(step >= ruler::kMinGridPx))
        return;
    const double fromX = (0.0 - static_cast<double>(pg.ox)) / static_cast<double>(pg.k);
    const double fromY = (0.0 - static_cast<double>(pg.oy)) / static_cast<double>(pg.k);
    const double toX = (static_cast<double>(w) - static_cast<double>(pg.ox)) / static_cast<double>(pg.k);
    const double toY = (static_cast<double>(h) - static_cast<double>(pg.oy)) / static_cast<double>(pg.k);
    // Lines snap to DEVICE pixels, so that they move with the page when the
    // canvas keeps its pixels in a pan.
    const float dpr = ctx.devicePixelRatio();
    const auto snap = [dpr](float v) { return (std::round(v * dpr) + 0.5f) / dpr; };
    ctx.setLineWidth(1);
    for (const bool major : {false, true})
    {
        ctx.setStrokeColor(major ? Color{90, 140, 220, 120} : Color{90, 140, 220, 55});
        ctx.beginPath();
        for (long i = static_cast<long>(std::floor(fromX / spacing)); i <= static_cast<long>(std::ceil(toX / spacing)); ++i)
            if ((i % 5 == 0) == major)
            {
                const float sx = snap(pg.ox + static_cast<float>(static_cast<double>(i) * step));
                ctx.moveTo(sx, 0);
                ctx.lineTo(sx, h);
            }
        for (long i = static_cast<long>(std::floor(fromY / spacing)); i <= static_cast<long>(std::ceil(toY / spacing)); ++i)
            if ((i % 5 == 0) == major)
            {
                const float sy = snap(pg.oy + static_cast<float>(static_cast<double>(i) * step));
                ctx.moveTo(0, sy);
                ctx.lineTo(w, sy);
            }
        ctx.stroke();
    }
}

inline void paintGuides(CanvasContext& ctx, const PageGeometry& pg, const Document& doc, const UiState::GuideDrag& drag, float w, float h)
{
    ctx.setLineWidth(1);
    ctx.setStrokeColor(Color{0, 190, 225, 230});
    ctx.beginPath();
    const auto line = [&](bool vertical, double pos)
    {
        if (vertical)
        {
            const float sx = std::round(pg.ox + static_cast<float>(pos * static_cast<double>(pg.k))) + 0.5f;
            ctx.moveTo(sx, 0);
            ctx.lineTo(sx, h);
        }
        else
        {
            const float sy = std::round(pg.oy + static_cast<float>(pos * static_cast<double>(pg.k))) + 0.5f;
            ctx.moveTo(0, sy);
            ctx.lineTo(w, sy);
        }
    };
    for (std::size_t i = 0; i < doc.guides.size(); ++i)
        if (!(drag.active && drag.index == static_cast<int>(i))) // the one being dragged is drawn below
            line(doc.guides[i].vertical, doc.guides[i].pos);
    if (drag.active && !drag.overRuler)
        line(drag.vertical, drag.pos);
    ctx.stroke();
}

// Ticks and numbers are round in `unit`.
inline void paintRulers(CanvasContext& ctx, const PageGeometry& pg, float w, float h, LengthUnit unit)
{
    const float r = kRulerSize;
    ctx.setFillColor(Color{50, 50, 54});
    ctx.fillRect(0, 0, w, r);
    ctx.fillRect(0, 0, r, h);
    ctx.setStrokeColor(Color{85, 85, 90});
    ctx.setLineWidth(1);
    ctx.beginPath();
    ctx.moveTo(r, r + 0.5f);
    ctx.lineTo(w, r + 0.5f);
    ctx.moveTo(r + 0.5f, r);
    ctx.lineTo(r + 0.5f, h);
    ctx.stroke();

    const double k = static_cast<double>(pg.k) * units::factor(unit); // screen units per ruler unit
    ctx.setFont("", 9);
    ctx.setTextAlign(TextAlign::Start);
    ctx.setTextBaseline(TextBaseline::Top);
    ctx.setStrokeColor(Color{150, 150, 155});
    ctx.setFillColor(Color{170, 170, 175});
    const auto draw = [&](bool horizontal)
    {
        const double origin = static_cast<double>(horizontal ? pg.ox : pg.oy);
        const double length = static_cast<double>(horizontal ? w : h);
        for (const ruler::Tick& t : ruler::ticks((static_cast<double>(r) - origin) / k, (length - origin) / k, k))
        {
            const float s = std::round(static_cast<float>(origin + t.pos * k)) + 0.5f;
            const float len = t.major ? 9.0f : 4.0f;
            ctx.beginPath();
            if (horizontal)
            {
                ctx.moveTo(s, r - len);
                ctx.lineTo(s, r);
            }
            else
            {
                ctx.moveTo(r - len, s);
                ctx.lineTo(r, s);
            }
            ctx.stroke();
            if (!t.major)
                continue;
            const std::string label = units::formatValue(t.pos, unit);
            if (horizontal)
                ctx.fillText(label, s + 2, 2);
            else
            {
                ctx.save();
                ctx.translate(2, s - 2); // the text reads upwards, ending at the tick
                ctx.rotate(-1.5707964f);
                ctx.setTextAlign(TextAlign::End);
                ctx.fillText(label, 0, 0);
                ctx.restore();
            }
        }
    };
    // The numbers must not run under the other ruler: clip each ruler to its strip.
    ctx.save();
    ctx.beginPath();
    ctx.rect(r, 0, w - r, r);
    ctx.clip();
    draw(true);
    ctx.restore();
    ctx.save();
    ctx.beginPath();
    ctx.rect(0, r, r, h - r);
    ctx.clip();
    draw(false);
    ctx.restore();
    ctx.setFillColor(Color{50, 50, 54});
    ctx.fillRect(0, 0, r, r);
}
