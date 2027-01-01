#pragma once
#include <cmath>
#include "liteui.hpp"
#include "core/document/artwork_cache.hpp"
#include "core/document/drawing.hpp"
#include "core/viewport/viewport.hpp"
#include "ui/color_convert.hpp"
#include "ui/panels/aids_paint.hpp"
#include "ui/panels/artboard_paint.hpp"
#include "ui/panels/breadcrumb.hpp"
#include "ui/panels/canvas_overlay.hpp"
#include "ui/panels/page_geometry.hpp"
#include "ui/panels/shape_paint.hpp"

// Drawing code for the canvas panel: everything that calls CanvasContext.
static_assert(static_cast<float>(kScrollbarSize) == kScrollbarThickness,
              "core/viewport/viewport.hpp must use liteui's scrollbar thickness");

inline LayerBlend toLayerBlend(BlendMode b)
{
    static_assert(static_cast<int>(LayerBlend::Exclusion) == kBlendModeCount - 1);
    return static_cast<LayerBlend>(b);
}

// Drawn over everything while a file is dragged over the canvas.
inline void drawDropOverlay(CanvasContext& ctx)
{
    const float w = ctx.width(), h = ctx.height();
    ctx.setFillColor(Color{0, 110, 200, 60});
    ctx.fillRect(0, 0, w, h);
    ctx.setStrokeColor(Color{60, 160, 255});
    ctx.setLineWidth(4);
    ctx.strokeRect(2, 2, w - 4, h - 4);
    ctx.setFillColor(Color{255, 255, 255});
    ctx.setFont("", 18);
    ctx.setTextAlign(TextAlign::Center);
    ctx.setTextBaseline(TextBaseline::Middle);
    ctx.fillText("Drop to open", w / 2, h / 2);
}

inline void drawScrollbars(CanvasContext& ctx, const Viewport& vp, const ViewGeometry& g)
{
    const float w = ctx.width(), h = ctx.height();
    const float bar = toF(kScrollbarSize);
    const Color track{45, 45, 48}, thumb{110, 110, 115};
    if (g.vbar)
    {
        ctx.setFillColor(track);
        ctx.fillRect(w - bar, 0, bar, toF(g.availH));
        const Thumb t = vp.verticalThumb(g);
        ctx.setFillColor(thumb);
        ctx.beginPath();
        ctx.roundRect(w - bar + 2, toF(t.pos) + 1, bar - 4, toF(t.len) - 2, 3);
        ctx.fill();
    }
    if (g.hbar)
    {
        ctx.setFillColor(track);
        ctx.fillRect(0, h - bar, toF(g.availW), bar);
        const Thumb t = vp.horizontalThumb(g);
        ctx.setFillColor(thumb);
        ctx.beginPath();
        ctx.roundRect(toF(t.pos) + 1, h - bar + 2, toF(t.len) - 2, bar - 4, 3);
        ctx.fill();
    }
    if (g.vbar && g.hbar) // the corner where the two bars meet
    {
        ctx.setFillColor(track);
        ctx.fillRect(w - bar, h - bar, bar, bar);
    }
}

// Everything the canvas shows besides the picture and the view.
struct CanvasExtras
{
    const Selection& selection;
    ToolId tool;
    const ToolOverlay& toolOverlay;
    bool outlineMode;
    bool dropHover;
    NodeId isolation = 0;           // the group being edited from inside, 0 for none
    std::vector<Crumb>* crumbs = nullptr; // where paintBreadcrumb leaves the crumbs
    const UiState* aids = nullptr;        // rulers, guides and grid settings
    bool strokeTarget = false;            // the Gradient tool shows the stroke's line
    std::size_t artboard = 0;             // the active one
};

// A box of the artwork cache as beginLayer takes it; none: no limit.
inline DirtyRect toLayerBounds(const std::optional<Bounds>& b)
{
    return b ? DirtyRect{toF(b->x0), toF(b->y0), toF(b->width()), toF(b->height())} : DirtyRect{};
}

// The picture, in document units, with its clip groups, see-through groups and
// blend modes; what does not reach into `area` is left out. Outline view shows
// every path, the masks too, and none of those. What is outside the group being
// edited is faded.
inline void paintPicture(CanvasContext& ctx, const Document& doc, const ArtworkCache& cache, const Bounds& area,
                         bool outline, float px, NodeId isolation)
{
    auto draw = [&](const Shape& s, const std::optional<Bounds>& box, bool dimmed = false)
    {
        // A blend mode mixes the shape as a whole, fill and stroke together.
        const bool blended = !outline && s.style.blend != BlendMode::Normal && drawable(s);
        if (blended)
            ctx.beginLayer(1.0f, toLayerBlend(s.style.blend), toLayerBounds(box));
        const float inScope = isolation == 0 || isBelow(doc, s.id, isolation) ? 1.0f : 0.3f;
        drawShape(ctx, s, outline, px, dimmed ? inScope * 0.5f : inScope);
        if (blended)
            ctx.endLayer();
    };
    if (outline)
    {
        for (const Shape* s : shownShapes(doc))
            draw(*s, std::nullopt); // outline view blends nothing
        return;
    }
    const auto& items = cache.items();
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        const ArtworkCache::Item& item = items[i];
        const bool seen = item.box && item.box->intersects(area);
        switch (item.kind)
        {
        case PaintStep::Kind::Shape:
            if (seen && item.shape)
                draw(*item.shape, item.box, item.dimmed);
            break;
        case PaintStep::Kind::ClipBegin:
            if (!seen || !item.shape)
                i = item.end;
            else
            {
                ctx.save();
                traceShape(ctx, *item.shape);
                ctx.clip(toCanvasFillRule(item.shape->fillRule));
            }
            break;
        case PaintStep::Kind::ClipEnd: ctx.restore(); break;
        case PaintStep::Kind::LayerBegin:
            if (!seen)
                i = item.end;
            else
                ctx.beginLayer(item.opacity, toLayerBlend(item.blend), toLayerBounds(item.box));
            break;
        case PaintStep::Kind::LayerEnd: ctx.endLayer(); break;
        }
    }
}

// The canvas is two layers, one over the other, so that the artwork (slow with many
// shapes) is only painted again when it or the view changes.

// The lower layer: backdrop, page, grid and shapes (bottom first, also outside the
// page: it is a pasteboard).
inline void paintArtwork(CanvasContext& ctx, const PageGeometry& pg, const Drawing& drawing, const ArtworkCache& cache,
                         const CanvasExtras& x)
{
    ctx.setFillColor(kBackdrop);
    ctx.fillRect(0, 0, ctx.width(), ctx.height());

    const ViewGeometry& g = pg.view;
    const Document& doc = drawing.document();

    ctx.save();
    ctx.beginPath();
    ctx.rect(0, 0, toF(g.availW), toF(g.availH));
    ctx.clip();

    paintPages(ctx, pg, doc);
    if (x.aids && x.aids->showGrid)
        paintGrid(ctx, pg, x.aids->gridSpacing, toF(g.availW), toF(g.availH));

    ctx.save(); // shapes, in document units
    ctx.translate(pg.ox, pg.oy);
    ctx.scale(pg.k, pg.k);
    // The part being repainted, in document units, with 2 units of slack for soft edges.
    const DirtyRect d = ctx.damage();
    const Bounds area{(d.x - pg.ox - 2) / pg.k, (d.y - pg.oy - 2) / pg.k, (d.x + d.w - pg.ox + 2) / pg.k,
                      (d.y + d.h - pg.oy + 2) / pg.k};
    paintPicture(ctx, doc, cache, area, x.outlineMode, 1.0f / pg.k, x.isolation);
    ctx.restore();
    ctx.restore();
}

// The upper layer, transparent where it draws nothing: guides, artboard marks, the
// selection and tool overlays, scrollbars, breadcrumb, rulers.
inline void paintChrome(CanvasContext& ctx, const Viewport& vp, const Drawing& drawing, const CanvasExtras& x)
{
    const float w = ctx.width(), h = ctx.height();
    const PageGeometry pg = pageGeometry(vp);
    const ViewGeometry& g = pg.view;
    const Document& doc = drawing.document();

    ctx.save();
    ctx.beginPath();
    ctx.rect(0, 0, toF(g.availW), toF(g.availH));
    ctx.clip();

    if (x.aids && x.aids->showGuides)
        paintGuides(ctx, pg, doc, x.aids->guideDrag, toF(g.availW), toF(g.availH));
    paintArtboardMarks(ctx, pg, doc, x.artboard, x.tool == ToolId::Artboard, x.toolOverlay.artboard);
    paintOverlays(ctx, pg, drawing, x.selection, x.tool, x.toolOverlay, x.outlineMode, x.strokeTarget,
                  x.aids && x.aids->previewBounds);
    ctx.restore();

    drawScrollbars(ctx, vp, g);
    if (x.crumbs)
    {
        std::vector<NodeId> trail;
        for (const Node* n = findNode(doc, x.isolation); n && !isRoot(n->content); n = findNode(doc, n->parent))
            trail.insert(trail.begin(), n->id);
        const float inset = x.aids ? rulerInset(*x.aids) : 0.0f;
        paintBreadcrumb(ctx, doc, trail, *x.crumbs, inset, inset);
    }
    if (x.aids && x.aids->showRulers)
        paintRulers(ctx, pg, w, h, x.aids->units);
    if (x.dropHover)
        drawDropOverlay(ctx);
}
