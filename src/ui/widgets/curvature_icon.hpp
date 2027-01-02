#pragma once
#include <utility>
#include "ui/widgets/tool_icons.hpp"

namespace tool_icons
{
inline void curvatureIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    c.beginPath(); // an arc through three points
    c.arc(w * 0.50f, h * 0.70f, w * 0.36f, 3.1415927f, 6.2831853f);
    c.stroke();
    for (const auto& [x, y] : {std::pair{0.14f, 0.70f}, std::pair{0.50f, 0.34f}, std::pair{0.86f, 0.70f}})
    {
        c.beginPath();
        c.arc(w * x, h * y, w * 0.08f, 0, 6.2831853f);
        c.fill();
    }
}

inline void smoothIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    line(c, w * 0.12f, h * 0.30f, w * 0.34f, h * 0.18f); // the rough stroke
    line(c, w * 0.34f, h * 0.18f, w * 0.48f, h * 0.40f);
    line(c, w * 0.48f, h * 0.40f, w * 0.86f, h * 0.20f);
    c.beginPath(); // the smooth one
    c.arc(w * 0.50f, h * 0.95f, w * 0.42f, 3.6f, 5.8f);
    c.stroke();
}

inline void shaperIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    c.beginPath();
    c.arc(w * 0.36f, h * 0.36f, w * 0.24f, 0, 6.2831853f);
    c.stroke();
    line(c, w * 0.46f, h * 0.48f, w * 0.88f, h * 0.48f);
    line(c, w * 0.88f, h * 0.48f, w * 0.88f, h * 0.88f);
    line(c, w * 0.88f, h * 0.88f, w * 0.46f, h * 0.88f);
    line(c, w * 0.46f, h * 0.88f, w * 0.46f, h * 0.48f);
}
} // namespace tool_icons
