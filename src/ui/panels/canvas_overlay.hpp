#pragma once
#include <cmath>
#include "liteui.hpp"
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/tools/tool.hpp"
#include "ui/color_convert.hpp"
#include "ui/panels/page_geometry.hpp"
#include "ui/panels/selection_overlay.hpp"
#include "ui/panels/shape_paint.hpp"

// What is drawn over the picture: the selection (selection_overlay.hpp) and whatever the
// active tool shows (a live shape, the Pen's path, a marquee). Editing aids only:
// none of it is part of the document or of an export.
namespace overlay_paint
{
// What the active tool asked for.
inline void toolOverlay(CanvasContext& ctx, const ToolOverlay& o, bool outlineMode, float px)
{
    if (o.shape)
        drawShape(ctx, *o.shape, outlineMode, px);
    if (!o.ghosts.empty()) // where an Alt-drag will put the copies
    {
        ctx.setStrokeColor(kBlue);
        ctx.setLineWidth(px);
        for (const Path& path : o.ghosts)
        {
            if (path.anchors.empty())
                continue;
            ctx.beginPath();
            ctx.moveTo(toF(path.anchors.front().pos.x), toF(path.anchors.front().pos.y));
            const std::size_t count = path.anchors.size();
            for (std::size_t i = 0; i + (path.closed ? 0 : 1) < count; ++i)
            {
                const Anchor &a = path.anchors[i], &b = path.anchors[(i + 1) % count];
                const Point c1 = a.pos + a.out, c2 = b.pos + b.in;
                ctx.bezierCurveTo(toF(c1.x), toF(c1.y), toF(c2.x), toF(c2.y), toF(b.pos.x), toF(b.pos.y));
            }
            ctx.stroke();
        }
    }
    for (const auto& [from, to] : o.handles)
        handleLine(ctx, from, to, px);
    for (const Point& p : o.anchors)
        square(ctx, p, 6.0f, px, kWhite);
    if (!o.textSelection.empty())
    {
        ctx.setFillColor(Color{40, 140, 255, 80});
        for (const auto& quad : o.textSelection)
        {
            ctx.beginPath();
            ctx.moveTo(toF(quad[0].x), toF(quad[0].y));
            for (std::size_t i = 1; i < quad.size(); ++i)
                ctx.lineTo(toF(quad[i].x), toF(quad[i].y));
            ctx.closePath();
            ctx.fill();
        }
    }
    if (o.textCaret) // a dark line in a light one, to show on any colour
    {
        ctx.setLineCap(LineCap::Butt);
        for (const auto& [color, width] : {std::pair{kWhite, 3.0f}, std::pair{Color{0, 0, 0, 255}, 1.0f}})
        {
            ctx.setStrokeColor(color);
            ctx.setLineWidth(width * px);
            ctx.beginPath();
            ctx.moveTo(toF(o.textCaret->first.x), toF(o.textCaret->first.y));
            ctx.lineTo(toF(o.textCaret->second.x), toF(o.textCaret->second.y));
            ctx.stroke();
        }
    }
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
    if (o.lasso.size() > 1)
    {
        ctx.setStrokeColor(kBlue);
        ctx.setLineWidth(px);
        ctx.setLineDash({4.0f * px, 3.0f * px});
        ctx.beginPath();
        ctx.moveTo(toF(o.lasso.front().x), toF(o.lasso.front().y));
        for (const Point& p : o.lasso)
            ctx.lineTo(toF(p.x), toF(p.y));
        ctx.closePath();
        ctx.stroke();
        ctx.setLineDash({});
    }
    if (o.origin) // the point a transform tool works around: a ring with a cross
    {
        const float x = toF(o.origin->x), y = toF(o.origin->y), r = 6.0f * px;
        ctx.setStrokeColor(Color{235, 60, 200, 255});
        ctx.setLineWidth(1.5f * px);
        ctx.beginPath();
        ctx.arc(x, y, r, 0, 6.2831853f);
        ctx.moveTo(x - 2 * r, y);
        ctx.lineTo(x + 2 * r, y);
        ctx.moveTo(x, y - 2 * r);
        ctx.lineTo(x, y + 2 * r);
        ctx.stroke();
    }
    // The alignment lines of snapping: thin and magenta, across the whole canvas.
    constexpr float kFar = 1.0e6f;
    ctx.setStrokeColor(Color{235, 60, 200, 230});
    ctx.setLineWidth(px);
    for (const SnapMark& m : o.snapMarks)
    {
        const float pos = toF(m.pos);
        ctx.beginPath();
        if (m.vertical)
        {
            ctx.moveTo(pos, -kFar);
            ctx.lineTo(pos, kFar);
        }
        else
        {
            ctx.moveTo(-kFar, pos);
            ctx.lineTo(kFar, pos);
        }
        ctx.stroke();
        if (m.at) // snapped to an anchor: a small cross on it
        {
            const float x = toF(m.at->x), y = toF(m.at->y), r = 5.0f * px;
            ctx.beginPath();
            ctx.moveTo(x - r, y - r);
            ctx.lineTo(x + r, y + r);
            ctx.moveTo(x - r, y + r);
            ctx.lineTo(x + r, y - r);
            ctx.stroke();
        }
    }
}
} // namespace overlay_paint

// Paints all the overlays, in document units (the transform is set up here).
inline void paintOverlays(CanvasContext& ctx, const PageGeometry& pg, const Drawing& d, const Selection& sel, ToolId tool,
                          const ToolOverlay& toolOv, bool outlineMode, bool strokeTarget, bool previewBounds = false)
{
    const float px = 1.0f / pg.k;
    ctx.save();
    ctx.translate(pg.ox, pg.oy);
    ctx.scale(pg.k, pg.k);
    for (const Shape* s : allShapes(d.document()))
        if (isFrameText(*s) && s->text.has_value() && s->text->overflow && isVisible(d.document(), s->id))
            if (const auto b = pathsBounds(s->subpaths)) // text that did not fit: a red plus
            {
                const auto x = toF(b->x1), y = toF(b->y1), r = 5 * px;
                ctx.setStrokeColor(Color{220, 40, 40, 255});
                ctx.setLineWidth(2 * px);
                ctx.beginPath();
                ctx.moveTo(x - r, y);
                ctx.lineTo(x + r, y);
                ctx.moveTo(x, y - r);
                ctx.lineTo(x, y + r);
                ctx.stroke();
            }
    if (!toolOv.textCaret || toolOv.textInFrame) // over typed letters, outlines only get in the way
        overlay_paint::selectionOutlines(ctx, d, sel, px);
    if (tool == ToolId::Select)
        overlay_paint::selectionBox(ctx, d, sel, px, previewBounds);
    else if (toolShowsAnchors(tool))
        overlay_paint::anchorsAndHandles(ctx, d, sel, px);
    if (tool == ToolId::DirectSelect)
        overlay_paint::cornerWidgets(ctx, d, sel, px);
    else if (tool == ToolId::Gradient)
        overlay_paint::gradientLine(ctx, d, sel, strokeTarget, px);
    overlay_paint::toolOverlay(ctx, toolOv, outlineMode, px);
    ctx.restore();
}
