#pragma once
#include <algorithm>
#include <cmath>
#include "liteui.hpp"
#include "core/document/shape.hpp"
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

// Starts a new canvas path along the Bézier path: a line for a straight segment, a
// cubic curve otherwise. Nothing is drawn.
inline void tracePath(CanvasContext& ctx, const Path& path)
{
    ctx.beginPath();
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

// The look of View > Outline: every shape is a hairline, no fill.
inline constexpr Color kOutlineColor{40, 120, 220, 255};

// `px` is one screen unit in document units, so an outline stays one pixel wide at
// any zoom. A path of fewer than two anchors draws nothing (the SVG export agrees).
inline void drawShape(CanvasContext& ctx, const Shape& s, bool outline, float px)
{
    if (s.path.anchors.size() < 2)
        return;
    tracePath(ctx, s.path);
    if (outline)
    {
        ctx.setStrokeColor(kOutlineColor);
        ctx.setLineWidth(px);
        ctx.setLineCap(LineCap::Butt);
        ctx.setLineJoin(LineJoin::Miter);
        ctx.stroke();
        return;
    }
    if (s.style.fill)
    {
        ctx.setFillColor(shapeColor(*s.style.fill, s.style.opacity));
        ctx.fill();
    }
    if (s.style.stroke)
    {
        ctx.setStrokeColor(shapeColor(*s.style.stroke, s.style.opacity));
        ctx.setLineWidth(s.style.strokeWidth);
        ctx.setLineCap(toCanvasCap(s.style.cap));
        ctx.setLineJoin(toCanvasJoin(s.style.join));
        ctx.setMiterLimit(4.0f); // SVG's default, so the export looks the same
        ctx.stroke();
    }
}
