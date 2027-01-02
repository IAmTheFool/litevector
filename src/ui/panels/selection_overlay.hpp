#pragma once
#include "liteui.hpp"
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/ops/corner_ops.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/select_handles.hpp"
#include "ui/color_convert.hpp"
#include "ui/panels/shape_paint.hpp"

// What is drawn over the picture for the selection, in the color of each object's
// layer: outlines, the Select tool's box and handles, anchors and handles, and the
// gradient line. canvas_overlay.hpp puts it together with the tool's own overlay.
namespace overlay_paint
{
inline constexpr Color kBlue{40, 140, 255, 255};
inline constexpr Color kWhite{255, 255, 255, 255};

// The color of the layer the node is on.
inline Color layerColor(const Drawing& d, NodeId id) { return toColor(layerColorOf(d.document(), id)); }

// A square of `size` screen units centered on p; filled with `fill`, outlined in `line`.
inline void square(CanvasContext& ctx, Point p, float size, float px, Color fill, Color line = kBlue)
{
    const float s = size * px;
    const float x = toF(p.x), y = toF(p.y);
    ctx.setFillColor(fill);
    ctx.fillRect(x - s / 2, y - s / 2, s, s);
    ctx.setStrokeColor(line);
    ctx.setLineWidth(px);
    ctx.strokeRect(x - s / 2, y - s / 2, s, s);
}

inline void knob(CanvasContext& ctx, Point p, float px, Color color = kBlue)
{
    ctx.beginPath();
    ctx.arc(toF(p.x), toF(p.y), 3.0f * px, 0, 6.2831853f);
    ctx.setFillColor(color);
    ctx.fill();
}

inline void handleLine(CanvasContext& ctx, Point from, Point to, float px, Color color = kBlue)
{
    ctx.beginPath();
    ctx.moveTo(toF(from.x), toF(from.y));
    ctx.lineTo(toF(to.x), toF(to.y));
    ctx.setStrokeColor(color);
    ctx.setLineWidth(px);
    ctx.stroke();
    knob(ctx, to, px, color);
}

// The outline of each selected shape, and of each shape of a selected group.
inline void selectionOutlines(CanvasContext& ctx, const Drawing& d, const Selection& sel, float px)
{
    ctx.setLineWidth(px);
    ctx.setLineCap(LineCap::Butt);
    ctx.setLineJoin(LineJoin::Miter);
    for (NodeId id : sel.shapeIds(d.document()))
        if (const Shape* s = d.find(id); s && pathsBounds(s->subpaths))
        {
            ctx.setStrokeColor(layerColor(d, id));
            ctx.beginPath(); // its own path, which for a frame text is not the letters
            for (const Path& path : outlinePaths(*s)) // as drawn
                addPath(ctx, path);
            ctx.stroke();
        }
    // The key object's outline again, thicker.
    ctx.setLineWidth(3.0f * px);
    for (NodeId id : editableShapesUnder(d.document(), sel.key()))
        if (const Shape* s = d.find(id))
        {
            ctx.setStrokeColor(layerColor(d, id));
            ctx.beginPath();
            for (const Path& path : outlinePaths(*s))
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
    // One box, in the color of the first selected shape's layer.
    const auto shapes = sel.shapeIds(d.document());
    const Color color = shapes.empty() ? kBlue : layerColor(d, shapes.front());
    ctx.setStrokeColor(color);
    ctx.setLineWidth(px);
    ctx.strokeRect(toF(box->x0), toF(box->y0), toF(box->width()), toF(box->height()));
    for (BoxHandle h : boxhandle::kScaleHandles)
        square(ctx, boxhandle::position(*box, h), 7.0f, px, kWhite, color);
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
        const Color color = layerColor(d, id);
        for (std::size_t sp = 0; sp < s.subpaths.size(); ++sp)
        {
            const Path& path = s.subpaths[sp];
            for (std::size_t i = 0; i < path.anchors.size(); ++i)
            {
                const Anchor& a = path.anchors[i];
                if (sel.hasAnchor(AnchorRef{s.id, sp, i}))
                {
                    if (!isZero(a.in))
                        handleLine(ctx, a.pos, a.pos + a.in, px, color);
                    if (!isZero(a.out))
                        handleLine(ctx, a.pos, a.pos + a.out, px, color);
                }
            }
            for (std::size_t i = 0; i < path.anchors.size(); ++i)
                square(ctx, path.anchors[i].pos, 7.0f, px, sel.hasAnchor(AnchorRef{s.id, sp, i}) ? color : kWhite, color);
        }
    }
}

// The Direct Selection tool's corner widgets: a ring with a dot.
inline void cornerWidgets(CanvasContext& ctx, const Drawing& d, const Selection& sel, float px)
{
    for (const cornerops::Widget& w : cornerops::widgets(d, sel, 1.0 / static_cast<double>(px)))
    {
        const Color color = layerColor(d, w.anchor.shape);
        ctx.beginPath();
        ctx.arc(toF(w.at.x), toF(w.at.y), 4.5f * px, 0, 6.2831853f);
        ctx.setFillColor(kWhite);
        ctx.fill();
        ctx.setStrokeColor(color);
        ctx.setLineWidth(px);
        ctx.stroke();
        ctx.beginPath();
        ctx.arc(toF(w.at.x), toF(w.at.y), 1.5f * px, 0, 6.2831853f);
        ctx.setFillColor(color);
        ctx.fill();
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
