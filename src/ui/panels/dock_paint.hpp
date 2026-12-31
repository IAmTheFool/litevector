#pragma once
// One group's tab strip: the tabs, the arrow that collapses and the cross that
// hides. Where each part is comes from core/workspace/dock_place.hpp.

#include <cstddef>
#include "liteui.hpp"
#include "core/workspace/dock_place.hpp"

inline void paintDockStrip(CanvasContext& ctx, const DockLayout& layout, std::size_t group)
{
    if (group >= layout.groups().size())
        return;
    const DockGroup& g = layout.groups()[group];
    const auto shown = layout.shown(g);
    if (!shown)
        return;
    constexpr float h = dock::kHeader;
    ctx.setFillColor(Color{34, 34, 37});
    ctx.fillRect(0, 0, dock::kWidth, h);
    ctx.setFont("", 12);
    ctx.setTextAlign(TextAlign::Start);
    ctx.setTextBaseline(TextBaseline::Middle);
    for (const dock::Tab& t : dock::tabStrip(layout.tabs(g)))
    {
        const bool front = t.panel == *shown;
        if (front)
        {
            ctx.setFillColor(Color{52, 52, 56});
            ctx.fillRect(t.x, 2, t.width, h - 2);
        }
        ctx.save();
        ctx.beginPath();
        ctx.rect(t.x, 0, t.width - 2, h);
        ctx.clip();
        ctx.setFillColor(front ? Color{240, 240, 242} : Color{150, 150, 155});
        ctx.fillText(panelInfo(t.panel).title, t.x + 8, h / 2 + 1);
        ctx.restore();
    }
    // The arrow (down when open, right when collapsed) and the cross.
    const float ax = dock::kChevronX + dock::kButton / 2, cx = dock::kCloseX + dock::kButton / 2, cy = h / 2;
    ctx.setStrokeColor(Color{170, 170, 175});
    ctx.setLineWidth(1.4f);
    ctx.beginPath();
    if (g.collapsed)
    {
        ctx.moveTo(ax - 2, cy - 4);
        ctx.lineTo(ax + 2, cy);
        ctx.lineTo(ax - 2, cy + 4);
    }
    else
    {
        ctx.moveTo(ax - 4, cy - 2);
        ctx.lineTo(ax, cy + 2);
        ctx.lineTo(ax + 4, cy - 2);
    }
    ctx.moveTo(cx - 3.5f, cy - 3.5f);
    ctx.lineTo(cx + 3.5f, cy + 3.5f);
    ctx.moveTo(cx + 3.5f, cy - 3.5f);
    ctx.lineTo(cx - 3.5f, cy + 3.5f);
    ctx.stroke();
}
