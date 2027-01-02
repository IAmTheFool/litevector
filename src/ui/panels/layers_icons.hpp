#pragma once
#include "liteui.hpp"

// The small pictures in a row of the Layers panel.
namespace layericons
{
inline constexpr Color kOn{225, 225, 228};
inline constexpr Color kOff{95, 95, 100};

// An open eye when shown; a faint one with a slash when hidden.
inline void eye(CanvasContext& ctx, float cx, float cy, bool shown)
{
    ctx.setStrokeColor(shown ? kOn : kOff);
    ctx.setFillColor(shown ? kOn : kOff);
    ctx.setLineWidth(1.3f);
    ctx.beginPath();
    ctx.ellipse(cx, cy, 6.5f, 3.8f, 0, 0, 6.2831853f);
    ctx.stroke();
    if (shown)
    {
        ctx.beginPath();
        ctx.arc(cx, cy, 1.9f, 0, 6.2831853f);
        ctx.fill();
    }
    else
    {
        ctx.beginPath();
        ctx.moveTo(cx - 5, cy + 5);
        ctx.lineTo(cx + 5, cy - 5);
        ctx.stroke();
    }
}

// A closed lock when locked; a faint open one when not.
inline void lock(CanvasContext& ctx, float cx, float cy, bool locked)
{
    ctx.setStrokeColor(locked ? kOn : kOff);
    ctx.setFillColor(locked ? kOn : kOff);
    ctx.setLineWidth(1.3f);
    ctx.beginPath();
    ctx.arc(cx, cy - 1.5f, 3.0f, 3.1415927f, 6.2831853f);
    ctx.stroke();
    if (!locked) // the open shackle: one side lifted
    {
        ctx.beginPath();
        ctx.moveTo(cx + 3, cy - 1.5f);
        ctx.lineTo(cx + 3, cy - 4.5f);
        ctx.stroke();
    }
    ctx.beginPath();
    ctx.rect(cx - 4.5f, cy - 1.5f, 9, 6.5f);
    if (locked)
        ctx.fill();
    else
        ctx.stroke();
}

inline void triangle(CanvasContext& ctx, float cx, float cy, bool open)
{
    ctx.setFillColor(Color{170, 170, 175});
    ctx.beginPath();
    if (open)
    {
        ctx.moveTo(cx - 4, cy - 2);
        ctx.lineTo(cx + 4, cy - 2);
        ctx.lineTo(cx, cy + 3);
    }
    else
    {
        ctx.moveTo(cx - 2, cy - 4);
        ctx.lineTo(cx + 3, cy);
        ctx.lineTo(cx - 2, cy + 4);
    }
    ctx.closePath();
    ctx.fill();
}
} // namespace layericons
