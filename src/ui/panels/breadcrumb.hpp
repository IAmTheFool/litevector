#pragma once
#include <string>
#include <vector>
#include "liteui.hpp"
#include "core/document/layer_rows.hpp"

// The strip across the top of the canvas while a group is being edited from inside:
//   Layer 1 > Group > Group                              Esc: leave
// Each name but the last can be pressed to step out to it. paintBreadcrumb()
// leaves in `crumbs` where each one is, for the pointer to find.
struct Crumb
{
    NodeId id = 0; // the group to go to; 0 for the layer: out of isolation
    float x0 = 0, x1 = 0;
};

inline constexpr float kCrumbBar = 26;

// `left` and `top` keep it clear of the rulers.
inline void paintBreadcrumb(CanvasContext& ctx, const Document& doc, const std::vector<NodeId>& trail,
                            std::vector<Crumb>& crumbs, float left = 0, float top = 0)
{
    crumbs.clear();
    if (trail.empty())
        return;
    ctx.setFillColor(Color{24, 24, 27, 235});
    ctx.fillRect(left, top, ctx.width() - left, kCrumbBar);
    ctx.setFont("", 13);
    ctx.setTextAlign(TextAlign::Start);
    ctx.setTextBaseline(TextBaseline::Middle);
    const float y = top + kCrumbBar / 2;
    float x = left + 12;
    for (std::size_t i = 0; i < trail.size(); ++i)
    {
        const Node* n = findNode(doc, trail[i]);
        const std::string label = n ? layerRowLabel(*n) : std::string();
        const bool last = i + 1 == trail.size();
        const float w = ctx.measureText(label).width;
        ctx.setFillColor(last ? Color{240, 240, 242} : Color{120, 175, 235});
        ctx.fillText(label, x, y);
        if (!last)
        {
            crumbs.push_back({n && isLayer(n->content) ? NodeId{0} : trail[i], x - 4, x + w + 4});
            ctx.setFillColor(Color{130, 130, 135});
            ctx.fillText(">", x + w + 8, y);
        }
        x += w + 24;
    }
    ctx.setFillColor(Color{130, 130, 135});
    ctx.setTextAlign(TextAlign::End);
    ctx.fillText("Esc: leave group", ctx.width() - 12, y);
    ctx.setTextAlign(TextAlign::Start);
}

// The crumb under a press at (x, y), if any.
inline const Crumb* crumbAt(const std::vector<Crumb>& crumbs, float x, float y, float top = 0)
{
    if (y < top || y >= top + kCrumbBar)
        return nullptr;
    for (const Crumb& c : crumbs)
        if (x >= c.x0 && x < c.x1)
            return &c;
    return nullptr;
}
