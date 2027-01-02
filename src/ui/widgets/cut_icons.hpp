#pragma once
#include "ui/widgets/tool_icons.hpp"

namespace tool_icons
{
inline void eraserIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    line(c, w * 0.16f, h * 0.62f, w * 0.56f, h * 0.18f);
    line(c, w * 0.56f, h * 0.18f, w * 0.86f, h * 0.44f);
    line(c, w * 0.86f, h * 0.44f, w * 0.46f, h * 0.88f);
    line(c, w * 0.46f, h * 0.88f, w * 0.16f, h * 0.62f);
    line(c, w * 0.34f, h * 0.43f, w * 0.64f, h * 0.69f);
}

inline void pathEraserIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    line(c, w * 0.10f, h * 0.84f, w * 0.30f, h * 0.84f); // a path with a gap
    line(c, w * 0.70f, h * 0.84f, w * 0.90f, h * 0.84f);
    line(c, w * 0.34f, h * 0.58f, w * 0.66f, h * 0.18f);
    line(c, w * 0.66f, h * 0.18f, w * 0.80f, h * 0.30f);
    line(c, w * 0.80f, h * 0.30f, w * 0.48f, h * 0.70f);
    line(c, w * 0.48f, h * 0.70f, w * 0.34f, h * 0.58f);
}

inline void knifeIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    c.beginPath(); // the blade
    c.moveTo(w * 0.14f, h * 0.86f);
    c.lineTo(w * 0.46f, h * 0.38f);
    c.lineTo(w * 0.62f, h * 0.52f);
    c.closePath();
    c.fill();
    line(c, w * 0.54f, h * 0.45f, w * 0.86f, h * 0.14f);
}

inline void blobBrushIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    line(c, w * 0.86f, h * 0.12f, w * 0.46f, h * 0.54f); // the handle
    c.beginPath(); // the blob
    c.arc(w * 0.32f, h * 0.70f, w * 0.18f, 0, 6.2831853f);
    c.fill();
}
} // namespace tool_icons
