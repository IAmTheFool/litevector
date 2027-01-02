#pragma once
#include "liteui.hpp"
#include "ui/widgets/tool_icons.hpp"

// The icons of the tools that pick things out: Group Selection, Lasso, Magic Wand.
namespace tool_icons
{
inline void groupSelectIcon(CanvasContext& c, float w, float h) // the white arrow with a plus
{
    arrow(c, w, h, false);
    begin(c, kAccent, 1.8f);
    line(c, w * 0.66f, h * 0.22f, w * 0.92f, h * 0.22f);
    line(c, w * 0.79f, h * 0.09f, w * 0.79f, h * 0.35f);
}

inline void lassoIcon(CanvasContext& c, float w, float h) // a loop with its rope
{
    begin(c, kInk, 1.6f);
    c.beginPath();
    c.arc(w * 0.52f, h * 0.38f, w * 0.28f, 0, 6.2831853f);
    c.stroke();
    line(c, w * 0.34f, h * 0.60f, w * 0.42f, h * 0.76f);
    line(c, w * 0.42f, h * 0.76f, w * 0.26f, h * 0.90f);
}

inline void magicWandIcon(CanvasContext& c, float w, float h) // a wand and its spark
{
    begin(c, kInk, 2.0f);
    line(c, w * 0.40f, h * 0.44f, w * 0.84f, h * 0.88f);
    begin(c, kAccent, 1.6f);
    line(c, w * 0.28f, h * 0.10f, w * 0.28f, h * 0.48f);
    line(c, w * 0.09f, h * 0.29f, w * 0.47f, h * 0.29f);
}

// A tipped bucket with a drop.
inline void livePaintIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    c.beginPath();
    c.moveTo(w * 0.18f, h * 0.48f);
    c.lineTo(w * 0.46f, h * 0.20f);
    c.lineTo(w * 0.76f, h * 0.50f);
    c.lineTo(w * 0.48f, h * 0.78f);
    c.lineTo(w * 0.18f, h * 0.48f);
    c.stroke();
    begin(c, kAccent, 4.0f);
    line(c, w * 0.82f, h * 0.62f, w * 0.82f, h * 0.80f);
}
} // namespace tool_icons
