#pragma once
#include <cmath>
#include "liteui.hpp"

// The icon of each tool, drawn with the canvas path API in a w x h box (no image
// files). The table that pairs them with the tools is in ui/panels/tool_strip.hpp.
namespace tool_icons
{
constexpr Color kInk{235, 235, 238, 255};
constexpr Color kAccent{70, 150, 240, 255};

inline void line(CanvasContext& c, float x0, float y0, float x1, float y1)
{
    c.beginPath();
    c.moveTo(x0, y0);
    c.lineTo(x1, y1);
    c.stroke();
}

inline void begin(CanvasContext& c, Color col, float width)
{
    c.setStrokeColor(col);
    c.setFillColor(col);
    c.setLineWidth(width);
    c.setLineCap(LineCap::Round);
    c.setLineJoin(LineJoin::Round);
}

// The pointer arrow; `filled` is the black arrow (Selection), hollow the white one.
inline void arrow(CanvasContext& c, float w, float h, bool filled)
{
    begin(c, kInk, 1.6f);
    c.beginPath();
    c.moveTo(w * 0.28f, h * 0.12f);
    c.lineTo(w * 0.28f, h * 0.82f);
    c.lineTo(w * 0.46f, h * 0.66f);
    c.lineTo(w * 0.62f, h * 0.92f);
    c.lineTo(w * 0.72f, h * 0.86f);
    c.lineTo(w * 0.56f, h * 0.60f);
    c.lineTo(w * 0.80f, h * 0.58f);
    c.closePath();
    if (filled)
        c.fill();
    else
        c.stroke();
}

inline void textIcon(CanvasContext& c, float w, float h) // a capital T with serifs
{
    begin(c, kInk, 1.8f);
    line(c, w * 0.22f, h * 0.20f, w * 0.78f, h * 0.20f);
    line(c, w * 0.22f, h * 0.20f, w * 0.22f, h * 0.32f);
    line(c, w * 0.78f, h * 0.20f, w * 0.78f, h * 0.32f);
    line(c, w * 0.50f, h * 0.20f, w * 0.50f, h * 0.82f);
    line(c, w * 0.38f, h * 0.82f, w * 0.62f, h * 0.82f);
}

inline void selectIcon(CanvasContext& c, float w, float h) { arrow(c, w, h, true); }
inline void directIcon(CanvasContext& c, float w, float h) { arrow(c, w, h, false); }

inline void penIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    c.beginPath(); // the nib
    c.moveTo(w * 0.50f, h * 0.10f);
    c.lineTo(w * 0.78f, h * 0.42f);
    c.lineTo(w * 0.58f, h * 0.88f);
    c.lineTo(w * 0.42f, h * 0.88f);
    c.lineTo(w * 0.22f, h * 0.42f);
    c.closePath();
    c.fill();
    begin(c, Color{45, 45, 48, 255}, 1.4f);
    line(c, w * 0.50f, h * 0.46f, w * 0.50f, h * 0.88f);
    c.beginPath();
    c.arc(w * 0.50f, h * 0.46f, w * 0.06f, 0, 6.2831853f);
    c.stroke();
}

// A pencil, point down to the left, over the line it drew.
inline void pencilIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.7f);
    c.beginPath();
    c.moveTo(w * 0.16f, h * 0.76f);
    c.lineTo(w * 0.24f, h * 0.56f);
    c.lineTo(w * 0.66f, h * 0.14f);
    c.lineTo(w * 0.80f, h * 0.28f);
    c.lineTo(w * 0.38f, h * 0.70f);
    c.closePath();
    c.stroke();
    begin(c, kAccent, 1.7f);
    c.beginPath();
    c.moveTo(w * 0.34f, h * 0.88f);
    c.bezierCurveTo(w * 0.50f, h * 0.70f, w * 0.64f, h * 1.00f, w * 0.86f, h * 0.80f);
    c.stroke();
}

inline void rectIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 2.0f);
    c.strokeRect(w * 0.14f, h * 0.24f, w * 0.72f, h * 0.52f);
}

inline void ellipseIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 2.0f);
    c.beginPath();
    c.ellipse(w / 2, h / 2, w * 0.38f, h * 0.28f, 0, 0, 6.2831853f);
    c.stroke();
}

inline void lineIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 2.2f);
    line(c, w * 0.16f, h * 0.84f, w * 0.84f, h * 0.16f);
}

inline void polygonIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 2.0f);
    c.beginPath();
    for (int i = 0; i < 6; ++i)
    {
        const float a = 6.2831853f * static_cast<float>(i) / 6.0f;
        const float x = w / 2 + w * 0.38f * std::cos(a), y = h / 2 + h * 0.38f * std::sin(a);
        i == 0 ? c.moveTo(x, y) : c.lineTo(x, y);
    }
    c.closePath();
    c.stroke();
}

inline void starIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.8f);
    c.beginPath();
    for (int i = 0; i < 10; ++i)
    {
        const float r = i % 2 == 0 ? 0.42f : 0.18f;
        const float a = -1.5707963f + 3.1415927f * static_cast<float>(i) / 5.0f;
        const float x = w / 2 + w * r * std::cos(a), y = h / 2 + h * r * std::sin(a);
        i == 0 ? c.moveTo(x, y) : c.lineTo(x, y);
    }
    c.closePath();
    c.stroke();
}

// A turning arrow: most of a circle with an arrowhead.
inline void rotateIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.8f);
    c.beginPath();
    c.arc(w / 2, h / 2, w * 0.30f, -0.6f, 4.4f);
    c.stroke();
    const float x = w / 2 + w * 0.30f * std::cos(-0.6f), y = h / 2 + w * 0.30f * std::sin(-0.6f);
    c.beginPath();
    c.moveTo(x + 5.0f, y - 1.0f);
    c.lineTo(x, y);
    c.lineTo(x + 1.0f, y - 6.0f);
    c.stroke();
    c.beginPath();
    c.arc(w / 2, h / 2, 1.6f, 0, 6.2831853f);
    c.fill();
}

// A small square inside a big one, with a diagonal between their corners.
inline void scaleIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.7f);
    c.beginPath();
    c.rect(w * 0.20f, h * 0.38f, w * 0.34f, h * 0.42f);
    c.stroke();
    begin(c, kAccent, 1.7f);
    c.beginPath();
    c.rect(w * 0.20f, h * 0.18f, w * 0.60f, h * 0.62f);
    c.stroke();
    line(c, w * 0.54f, h * 0.44f, w * 0.80f, h * 0.18f);
}

// A dashed mirror line with a triangle on each side.
inline void reflectIcon(CanvasContext& c, float w, float h)
{
    begin(c, kAccent, 1.5f);
    c.setLineDash({3.0f, 2.5f});
    line(c, w / 2, h * 0.14f, w / 2, h * 0.86f);
    c.setLineDash({});
    begin(c, kInk, 1.7f);
    c.beginPath();
    c.moveTo(w * 0.42f, h * 0.28f);
    c.lineTo(w * 0.42f, h * 0.76f);
    c.lineTo(w * 0.14f, h * 0.76f);
    c.closePath();
    c.stroke();
    c.beginPath();
    c.moveTo(w * 0.58f, h * 0.28f);
    c.lineTo(w * 0.58f, h * 0.76f);
    c.lineTo(w * 0.86f, h * 0.76f);
    c.closePath();
    c.stroke();
}

// A slanted box.
inline void shearIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.8f);
    c.beginPath();
    c.moveTo(w * 0.34f, h * 0.28f);
    c.lineTo(w * 0.86f, h * 0.28f);
    c.lineTo(w * 0.66f, h * 0.74f);
    c.lineTo(w * 0.14f, h * 0.74f);
    c.closePath();
    c.stroke();
}

// A box that fades from left to right.
inline void gradientIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    CanvasGradient fade = CanvasGradient::linear(w * 0.16f, 0, w * 0.84f, 0);
    fade.addColorStop(0, kInk);
    fade.addColorStop(1, Color{kInk.r, kInk.g, kInk.b, 0});
    c.setFillGradient(fade);
    c.fillRect(w * 0.16f, h * 0.22f, w * 0.68f, h * 0.56f);
    c.strokeRect(w * 0.16f, h * 0.22f, w * 0.68f, h * 0.56f);
}

// A dropper leaning to the lower left: a tube, a collar and a bulb.
inline void eyedropperIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    c.beginPath(); // the tube, down to its tip
    c.moveTo(w * 0.52f, h * 0.34f);
    c.lineTo(w * 0.20f, h * 0.66f);
    c.lineTo(w * 0.16f, h * 0.84f);
    c.lineTo(w * 0.34f, h * 0.80f);
    c.lineTo(w * 0.66f, h * 0.48f);
    c.stroke();
    begin(c, kInk, 2.6f);
    line(c, w * 0.46f, h * 0.28f, w * 0.72f, h * 0.54f);
    begin(c, kAccent, 4.0f);
    line(c, w * 0.66f, h * 0.34f, w * 0.80f, h * 0.20f);
}

// A curve through a square anchor, with a plus beside it.
inline void anchorPointIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.7f);
    c.beginPath();
    c.moveTo(w * 0.12f, h * 0.86f);
    c.bezierCurveTo(w * 0.14f, h * 0.56f, w * 0.30f, h * 0.44f, w * 0.44f, h * 0.44f);
    c.bezierCurveTo(w * 0.60f, h * 0.44f, w * 0.80f, h * 0.56f, w * 0.86f, h * 0.86f);
    c.stroke();
    c.fillRect(w * 0.34f, h * 0.34f, w * 0.20f, h * 0.20f);
    begin(c, kAccent, 1.7f);
    line(c, w * 0.62f, h * 0.22f, w * 0.88f, h * 0.22f);
    line(c, w * 0.75f, h * 0.09f, w * 0.75f, h * 0.35f);
}

// Two crossed blades with a ring under each.
inline void scissorsIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.7f);
    line(c, w * 0.30f, h * 0.12f, w * 0.66f, h * 0.68f);
    line(c, w * 0.70f, h * 0.12f, w * 0.34f, h * 0.68f);
    for (float x : {0.27f, 0.73f})
    {
        c.beginPath();
        c.arc(w * x, h * 0.77f, w * 0.11f, 0, 6.2831853f);
        c.stroke();
    }
}

// Two overlapping circles and the drag across them.
inline void shapeBuilderIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.5f);
    for (float x : {0.38f, 0.62f})
    {
        c.beginPath();
        c.arc(w * x, h * 0.46f, w * 0.24f, 0, 6.2831853f);
        c.stroke();
    }
    begin(c, kAccent, 2.0f);
    line(c, w * 0.22f, h * 0.82f, w * 0.78f, h * 0.30f);
}

inline void handIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    c.beginPath(); // a palm and four fingers
    c.roundRect(w * 0.26f, h * 0.44f, w * 0.48f, h * 0.42f, 4);
    c.stroke();
    for (int i = 0; i < 4; ++i)
        line(c, w * (0.32f + 0.12f * static_cast<float>(i)), h * 0.44f, w * (0.32f + 0.12f * static_cast<float>(i)), h * (0.18f + 0.04f * static_cast<float>(i % 2)));
}

} // namespace tool_icons
