#pragma once
#include "ui/widgets/tool_icons.hpp"

// Icons of the tools that share the Line tool's slot.
namespace tool_icons
{
inline void arcIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 2.2f);
    c.beginPath();
    c.moveTo(w * 0.18f, h * 0.20f);
    c.bezierCurveTo(w * 0.55f, h * 0.20f, w * 0.82f, h * 0.47f, w * 0.82f, h * 0.84f);
    c.stroke();
}
inline void spiralIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.8f);
    const double wide = static_cast<double>(w), tall = static_cast<double>(h);
    const Path p = shape::spiralPath({wide * 0.50, tall * 0.52}, wide * 0.40, shape::kPi, 9, 0.78);
    c.beginPath();
    c.moveTo(static_cast<float>(p.anchors[0].pos.x), static_cast<float>(p.anchors[0].pos.y));
    for (std::size_t i = 1; i < p.anchors.size(); ++i)
    {
        const Point a = p.anchors[i - 1].pos + p.anchors[i - 1].out, b = p.anchors[i].pos + p.anchors[i].in;
        c.bezierCurveTo(static_cast<float>(a.x), static_cast<float>(a.y), static_cast<float>(b.x),
                        static_cast<float>(b.y), static_cast<float>(p.anchors[i].pos.x),
                        static_cast<float>(p.anchors[i].pos.y));
    }
    c.stroke();
}
inline void rectGridIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.5f);
    c.strokeRect(w * 0.16f, h * 0.18f, w * 0.68f, h * 0.64f);
    line(c, w * 0.39f, h * 0.18f, w * 0.39f, h * 0.82f);
    line(c, w * 0.61f, h * 0.18f, w * 0.61f, h * 0.82f);
    line(c, w * 0.16f, h * 0.50f, w * 0.84f, h * 0.50f);
}
inline void polarGridIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.4f);
    for (const float r : {0.36f, 0.18f})
    {
        c.beginPath();
        c.arc(w * 0.5f, h * 0.5f, w * r, 0, 6.2831853f);
        c.stroke();
    }
    line(c, w * 0.5f, h * 0.14f, w * 0.5f, h * 0.86f);
    line(c, w * 0.14f, h * 0.5f, w * 0.86f, h * 0.5f);
}
} // namespace tool_icons
