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
// handles, the anchors and handles (Direct Selection, Anchor Point, Scissors), and whatever the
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

// The outline of each selected shape, and of each shape of a selected group.
inline void selectionOutlines(CanvasContext& ctx, const Drawing& d, const Selection& sel, float px)
{
    ctx.setStrokeColor(kBlue);
    ctx.setLineWidth(px);
    ctx.setLineCap(LineCap::Butt);
    ctx.setLineJoin(LineJoin::Miter);
    for (NodeId id : sel.shapeIds(d.document()))
        if (const Shape* s = d.find(id); s && pathsBounds(s->subpaths))
        {
            ctx.beginPath(); // its own path, which for a frame text is not the letters
            for (const Path& path : s->subpaths)
                addPath(ctx, path);
            ctx.stroke();
        }
    // The key object's outline again, thicker.
    ctx.setLineWidth(3.0f * px);
    for (NodeId id : editableShapesUnder(d.document(), sel.key()))
        if (const Shape* s = d.find(id))
        {
            ctx.beginPath();
            for (const Path& path : s->subpaths)
                addPath(ctx, path);
            ctx.stroke();
        }
}

// The Select tool: the box around the selection and its eight scale handles.
inline void selectionBox(CanvasContext& ctx, const Drawing& d, const Selection& sel, float px, bool preview)
{
    const auto box = selops::selectionBounds(d, sel, preview);
    if (!box)
        return;
    ctx.setStrokeColor(kBlue);
    ctx.setLineWidth(px);
    ctx.strokeRect(toF(box->x0), toF(box->y0), toF(box->width()), toF(box->height()));
    for (BoxHandle h : boxhandle::kScaleHandles)
        square(ctx, boxhandle::position(*box, h), 7.0f, px, kWhite);
}

// The tools that show anchors (toolShowsAnchors): every anchor of the selected shapes (hollow, filled
// when selected) and the handles of the selected anchors.
inline void anchorsAndHandles(CanvasContext& ctx, const Drawing& d, const Selection& sel, float px)
{
    for (NodeId id : sel.shapeIds(d.document()))
    {
        const Shape* shape = d.find(id);
        if (!shape)
            continue;
        const Shape& s = *shape;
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
// The Gradient tool's line: where the gradient of the first selected shape that
// has one starts (a ring) and ends (a square).
inline void gradientLine(CanvasContext& ctx, const Drawing& d, const Selection& sel, bool stroke, float px)
{
    for (NodeId id : sel.shapeIds(d.document()))
    {
        const Shape* s = d.find(id);
        const auto* paint = s ? &(stroke ? s->style.stroke : s->style.fill) : nullptr;
        const Gradient* g = paint && *paint ? (*paint)->gradient() : nullptr;
        if (!g)
            continue;
        handleLine(ctx, g->start, g->end, px);
        square(ctx, g->start, 9.0f, px, kWhite);
        square(ctx, g->end, 7.0f, px, kBlue);
        return;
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
    else if (tool == ToolId::Gradient)
        overlay_paint::gradientLine(ctx, d, sel, strokeTarget, px);
    overlay_paint::toolOverlay(ctx, toolOv, outlineMode, px);
    ctx.restore();
}
