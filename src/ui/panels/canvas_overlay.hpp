#pragma once
#include <cmath>
#include "liteui.hpp"
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/select_handles.hpp"
#include "core/tools/tool.hpp"
#include "ui/panels/page_geometry.hpp"
#include "ui/panels/shape_paint.hpp"

// What is drawn over the picture: selection outlines, the Select tool's box and
// handles, the Direct Selection tool's anchors and handles, and whatever the
// active tool shows (a live shape, the Pen's path, a marquee). Editing aids only:
// none of it is part of the document or of an export.
namespace overlay_paint
{
inline constexpr Color kBlue{40, 140, 255, 255};
inline constexpr Color kWhite{255, 255, 255, 255};

// A square of `size` screen units centered on p; filled with `fill`, outlined blue.
inline void square(CanvasContext& ctx, Point p, float size, float px, Color fill)
{
    const float s = size * px;
    const float x = toF(p.x), y = toF(p.y);
    ctx.setFillColor(fill);
    ctx.fillRect(x - s / 2, y - s / 2, s, s);
    ctx.setStrokeColor(kBlue);
    ctx.setLineWidth(px);
    ctx.strokeRect(x - s / 2, y - s / 2, s, s);
}

inline void knob(CanvasContext& ctx, Point p, float px)
{
    ctx.beginPath();
    ctx.arc(toF(p.x), toF(p.y), 3.0f * px, 0, 6.2831853f);
    ctx.setFillColor(kBlue);
    ctx.fill();
}

inline void handleLine(CanvasContext& ctx, Point from, Point to, float px)
{
    ctx.beginPath();
    ctx.moveTo(toF(from.x), toF(from.y));
    ctx.lineTo(toF(to.x), toF(to.y));
    ctx.setStrokeColor(kBlue);
    ctx.setLineWidth(px);
    ctx.stroke();
    knob(ctx, to, px);
}

// The outline of each selected shape.
inline void selectionOutlines(CanvasContext& ctx, const Drawing& d, const Selection& sel, float px)
{
    ctx.setStrokeColor(kBlue);
    ctx.setLineWidth(px);
    ctx.setLineCap(LineCap::Butt);
    ctx.setLineJoin(LineJoin::Miter);
    for (const Shape& s : d.shapes())
        if (sel.has(s.id) && pathsBounds(s.subpaths))
        {
            traceShape(ctx, s);
            ctx.stroke();
        }
}

// The Select tool: the box around the selection and its eight scale handles.
inline void selectionBox(CanvasContext& ctx, const Drawing& d, const Selection& sel, float px)
{
    const auto box = selops::selectionBounds(d, sel);
    if (!box)
        return;
    ctx.setStrokeColor(kBlue);
    ctx.setLineWidth(px);
    ctx.strokeRect(toF(box->x0), toF(box->y0), toF(box->width()), toF(box->height()));
    for (BoxHandle h : boxhandle::kScaleHandles)
        square(ctx, boxhandle::position(*box, h), 7.0f, px, kWhite);
}

// The Direct Selection tool: every anchor of the selected shapes (hollow, filled
// when selected) and the handles of the selected anchors.
inline void anchorsAndHandles(CanvasContext& ctx, const Drawing& d, const Selection& sel, float px)
{
    for (const Shape& s : d.shapes())
    {
        if (!sel.has(s.id))
            continue;
        for (std::size_t sp = 0; sp < s.subpaths.size(); ++sp)
        {
            const Path& path = s.subpaths[sp];
            for (std::size_t i = 0; i < path.anchors.size(); ++i)
            {
                const Anchor& a = path.anchors[i];
                if (sel.hasAnchor(AnchorRef{s.id, sp, i}))
                {
                    if (!isZero(a.in))
                        handleLine(ctx, a.pos, a.pos + a.in, px);
                    if (!isZero(a.out))
                        handleLine(ctx, a.pos, a.pos + a.out, px);
                }
            }
            for (std::size_t i = 0; i < path.anchors.size(); ++i)
                square(ctx, path.anchors[i].pos, 7.0f, px, sel.hasAnchor(AnchorRef{s.id, sp, i}) ? kBlue : kWhite);
        }
    }
}

// What the active tool asked for.
inline void toolOverlay(CanvasContext& ctx, const ToolOverlay& o, bool outlineMode, float px)
{
    if (o.shape)
        drawShape(ctx, *o.shape, outlineMode, px);
    for (const auto& [from, to] : o.handles)
        handleLine(ctx, from, to, px);
    for (const Point& p : o.anchors)
        square(ctx, p, 6.0f, px, kWhite);
    if (o.marquee)
    {
        const Bounds& m = *o.marquee;
        ctx.setFillColor(Color{40, 140, 255, 35});
        ctx.fillRect(toF(m.x0), toF(m.y0), toF(m.width()), toF(m.height()));
        ctx.setStrokeColor(kBlue);
        ctx.setLineWidth(px);
        ctx.setLineDash({4.0f * px, 3.0f * px});
        ctx.strokeRect(toF(m.x0), toF(m.y0), toF(m.width()), toF(m.height()));
        ctx.setLineDash({});
    }
}
} // namespace overlay_paint

// Paints all the overlays, in document units (the transform is set up here).
inline void paintOverlays(CanvasContext& ctx, const PageGeometry& pg, const Drawing& d, const Selection& sel, ToolId tool,
                          const ToolOverlay& toolOv, bool outlineMode)
{
    const float px = 1.0f / pg.k;
    ctx.save();
    ctx.translate(pg.ox, pg.oy);
    ctx.scale(pg.k, pg.k);
    overlay_paint::selectionOutlines(ctx, d, sel, px);
    if (tool == ToolId::Select)
        overlay_paint::selectionBox(ctx, d, sel, px);
    else if (tool == ToolId::DirectSelect)
        overlay_paint::anchorsAndHandles(ctx, d, sel, px);
    overlay_paint::toolOverlay(ctx, toolOv, outlineMode, px);
    ctx.restore();
}
