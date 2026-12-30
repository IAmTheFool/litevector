#pragma once
// The artboards on the canvas: the white pages under the artwork, and over it
// their names, the active one and, for the Artboard tool, its handles.

#include <cstddef>
#include "liteui.hpp"
#include "core/document/artboard_ops.hpp"
#include "core/tools/select_handles.hpp"
#include "ui/color_convert.hpp"
#include "ui/panels/page_geometry.hpp"
#include "ui/to_float.hpp"

struct CanvasRect
{
    float x = 0, y = 0, w = 0, h = 0;
};

inline CanvasRect onCanvas(const PageGeometry& pg, const Bounds& b)
{
    return {pg.ox + toF(b.x0) * pg.k, pg.oy + toF(b.y0) * pg.k, toF(b.width()) * pg.k, toF(b.height()) * pg.k};
}

inline void paintPages(CanvasContext& ctx, const PageGeometry& pg, const Document& doc)
{
    for (const Artboard& a : doc.artboards)
    {
        const CanvasRect r = onCanvas(pg, artboardBounds(a));
        ctx.setFillColor(Color{0, 0, 0, 90}); // drop shadow
        ctx.fillRect(r.x + 3, r.y + 3, r.w, r.h);
        ctx.setFillColor(toColor(kPageColor));
        ctx.fillRect(r.x, r.y, r.w, r.h);
        ctx.setStrokeColor(Color{90, 90, 95});
        ctx.setLineWidth(1);
        ctx.strokeRect(r.x, r.y, r.w, r.h);
    }
}

// `editing`: the Artboard tool is chosen; `preview` is what it is dragging.
inline void paintArtboardMarks(CanvasContext& ctx, const PageGeometry& pg, const Document& doc, std::size_t active,
                               bool editing, const std::optional<Bounds>& preview)
{
    if (doc.artboards.size() < 2 && !editing)
        return; // one page needs no marks
    const Color accent{70, 150, 240};
    ctx.setFont("", 11);
    ctx.setTextAlign(TextAlign::Start);
    ctx.setTextBaseline(TextBaseline::Bottom);
    for (std::size_t i = 0; i < doc.artboards.size(); ++i)
    {
        const CanvasRect r = onCanvas(pg, artboardBounds(doc.artboards[i]));
        ctx.setFillColor(i == active ? accent : Color{150, 150, 155});
        ctx.fillText(doc.artboards[i].name, r.x, r.y - 3);
    }
    const Bounds current = artboardBounds(doc.artboards[artboardIndex(doc, active)]);
    ctx.setStrokeColor(accent);
    ctx.setLineWidth(1.5f);
    const CanvasRect c = onCanvas(pg, current);
    ctx.strokeRect(c.x, c.y, c.w, c.h);
    if (!editing)
        return;
    const Bounds held = preview.value_or(current);
    const CanvasRect p = onCanvas(pg, held);
    if (preview)
        ctx.strokeRect(p.x, p.y, p.w, p.h);
    for (const BoxHandle h : boxhandle::kScaleHandles)
    {
        const Point at = boxhandle::position(held, h);
        const float x = pg.ox + toF(at.x) * pg.k - 3.5f, y = pg.oy + toF(at.y) * pg.k - 3.5f;
        ctx.setFillColor(Color{255, 255, 255});
        ctx.fillRect(x, y, 7, 7);
        ctx.strokeRect(x, y, 7, 7);
    }
}
