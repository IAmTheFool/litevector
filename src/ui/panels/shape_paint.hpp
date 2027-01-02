#pragma once
#include <algorithm>
#include <cmath>
#include "liteui.hpp"
#include "core/document/shape.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/stroke_geometry.hpp"
#include "ui/color_convert.hpp"
#include "ui/to_float.hpp"

// Drawing one shape with the canvas path API: the one place that turns the
// document's paths and styles into liteui calls. The caller has already set up the
// translate/scale that maps document units onto the canvas.

// The document's cap and join are the file format's numbers; liteui has its own.
inline LineCap toCanvasCap(StrokeCap c)
{
    return c == StrokeCap::Round ? LineCap::Round : (c == StrokeCap::Square ? LineCap::Square : LineCap::Butt);
}
inline LineJoin toCanvasJoin(StrokeJoin j)
{
    return j == StrokeJoin::Round ? LineJoin::Round : (j == StrokeJoin::Bevel ? LineJoin::Bevel : LineJoin::Miter);
}

// A color with the shape's opacity folded into its alpha, which is what the SVG
// export writes too (fill-opacity / stroke-opacity), so the two agree.
inline Color shapeColor(const Rgba8& c, float opacity)
{
    const float a = static_cast<float>(c.a) * std::clamp(opacity, 0.0f, 1.0f);
    return Color{c.r, c.g, c.b, static_cast<uint8_t>(std::lround(a))};
}

// A placed gradient as liteui's, its stops faded like a solid color.
inline CanvasGradient toCanvasGradient(const Gradient& g, float opacity)
{
    const float x0 = toF(g.start.x), y0 = toF(g.start.y), x1 = toF(g.end.x), y1 = toF(g.end.y);
    CanvasGradient out = g.kind == GradientKind::Radial
                             ? CanvasGradient::radial(x0, y0, 0, x0, y0, std::hypot(x1 - x0, y1 - y0))
                             : CanvasGradient::linear(x0, y0, x1, y1);
    for (const GradientStop& s : g.stops)
        out.addColorStop(s.offset, shapeColor(s.color, opacity));
    return out;
}

// Sets the fill or stroke of the canvas to the paint. A gradient with no place
// (a shape still being made) takes it from the shape's bounds.
inline void setPaint(CanvasContext& ctx, const Shape& s, const Paint& paint, float opacity, bool stroke)
{
    if (const Rgba8* c = paint.solid())
    {
        if (stroke)
            ctx.setStrokeColor(shapeColor(*c, opacity));
        else
            ctx.setFillColor(shapeColor(*c, opacity));
        return;
    }
    Gradient g = *paint.gradient();
    if (const auto bounds = pathsBounds(s.subpaths))
        fitGradient(g, *bounds);
    if (stroke)
        ctx.setStrokeGradient(toCanvasGradient(g, opacity));
    else
        ctx.setFillGradient(toCanvasGradient(g, opacity));
}

// Whether any path of the shape has two anchors, so that something can be drawn.
inline bool drawable(const Shape& s)
{
    const DrawnPaths drawn = drawnPaths(s);
    const std::vector<Path>& paths = drawn.get();
    return std::any_of(paths.begin(), paths.end(), [](const Path& p) { return p.anchors.size() >= 2; });
}

inline FillRule toCanvasFillRule(ShapeFillRule r)
{
    return r == ShapeFillRule::EvenOdd ? FillRule::EvenOdd : FillRule::NonZero;
}

// Adds the Bézier path to the canvas path being built: a line for a straight
// segment, a cubic curve otherwise. Nothing is drawn.
inline void addPath(CanvasContext& ctx, const Path& path)
{
    if (path.anchors.empty())
        return;
    ctx.moveTo(toF(path.anchors[0].pos.x), toF(path.anchors[0].pos.y));
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
    {
        const Cubic c = path.segment(i);
        if (c.isStraight())
            ctx.lineTo(toF(c.p3.x), toF(c.p3.y));
        else
            ctx.bezierCurveTo(toF(c.p1.x), toF(c.p1.y), toF(c.p2.x), toF(c.p2.y), toF(c.p3.x), toF(c.p3.y));
    }
    if (path.closed)
        ctx.closePath();
}

// Starts a new canvas path along one Bézier path.
inline void tracePath(CanvasContext& ctx, const Path& path)
{
    ctx.beginPath();
    addPath(ctx, path);
}

// Starts a new canvas path along all the paths of a shape.
inline void traceShape(CanvasContext& ctx, const Shape& s)
{
    ctx.beginPath();
    for (const Path& path : drawnPaths(s))
        addPath(ctx, path);
}

// The look of View > Outline: every shape is a hairline, no fill.
inline constexpr Color kOutlineColor{40, 120, 220, 255};

// `px` is one screen unit in document units, so an outline stays one pixel wide at
// any zoom. `dim` (0 to 1) fades the whole shape, for what is outside the group being edited. A shape with no path of two anchors or more draws nothing (the SVG
// export agrees).
inline void drawShape(CanvasContext& ctx, const Shape& s, bool outline, float px, float dim = 1.0f)
{
    if (!drawable(s))
        return;
    traceShape(ctx, s);
    if (outline)
    {
        ctx.setStrokeColor(Color{kOutlineColor.r, kOutlineColor.g, kOutlineColor.b,
                                 static_cast<uint8_t>(std::lround(static_cast<float>(kOutlineColor.a) * dim))});
        ctx.setLineWidth(px);
        ctx.setLineCap(LineCap::Butt);
        ctx.setLineJoin(LineJoin::Miter);
        ctx.setLineDash({});
        ctx.stroke();
        return;
    }
    if (s.style.fill)
    {
        setPaint(ctx, s, *s.style.fill, s.style.opacity * dim, false);
        ctx.fill(toCanvasFillRule(drawnFillRule(s)));
    }
    if (s.style.stroke)
    {
        setPaint(ctx, s, *s.style.stroke, s.style.opacity * dim, true);
        ctx.setLineCap(toCanvasCap(s.style.cap));
        ctx.setMiterLimit(s.style.miterLimit);
        for (StrokePart& part : strokeParts(s))
        {
            joinStartDashes(part);
            if (!plainStroke(s) || !s.style.fill || s.style.dash > 0.0f) // else the path filled above
            {
                ctx.beginPath();
                for (const Path& path : part.paths)
                    addPath(ctx, path);
            }
            ctx.setLineWidth(part.width);
            ctx.setLineJoin(toCanvasJoin(part.join));
            ctx.setLineDash(part.dashes);
            ctx.setLineDashOffset(part.dashOffset);
            ctx.stroke();
        }
        ctx.setLineDash({}); // whatever is drawn next is solid
        ctx.setLineDashOffset(0);
        if (const std::vector<Path> heads = arrows::heads(s); !heads.empty())
        {
            setPaint(ctx, s, *s.style.stroke, s.style.opacity * dim, false);
            ctx.beginPath();
            for (const Path& head : heads)
                addPath(ctx, head);
            ctx.fill(toCanvasFillRule(ShapeFillRule::NonZero));
        }
    }
}
