#pragma once
#include <optional>
#include <vector>
#include "core/document/live_paint_ops.hpp"
#include "core/ops/live_paint_selection_ops.hpp"
#include "core/tools/tool.hpp"

// The Live Paint Bucket. A click fills the face under the pointer with the
// current fill, or paints an edge near it with the current stroke; Alt takes the
// color away. Clicking outside every Live Paint group makes one of the selection
// first.
class LivePaintTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (info.button != PointerButton::Left)
            return;
        if (paintAt(ctx, p, info.mods.alt))
            return;
        if (selops::makeLivePaint(ctx.drawing, ctx.selection))
            paintAt(ctx, p, info.mods.alt);
    }
    void pointerMove(ToolContext&, Point, const PointerInfo&) override {}
    void pointerUp(ToolContext&, Point, const PointerInfo&) override {}
    void cancel(ToolContext&) override {}

private:
    // The topmost Live Paint group with a face or an edge here. False for none.
    static bool paintAt(ToolContext& ctx, Point p, bool remove)
    {
        const Document& doc = ctx.drawing.document();
        const double reach = kHitTolerance / ctx.pxScale;
        std::vector<NodeId> groups;
        auto collect = [&](const Node& n)
        {
            if (structure::isLivePaint(doc, n.id) && isEditable(doc, n.id))
                groups.push_back(n.id);
        };
        walkNodes(doc, doc.root, collect);
        for (auto it = groups.rbegin(); it != groups.rend(); ++it)
        {
            const LivePaintResult& live = *livePaintOf(doc, *findNode(doc, *it));
            std::optional<std::size_t> region = edgeAt(live, p, reach);
            if (!region)
                region = faceAt(live, p);
            if (!region)
                continue;
            const bool edge = live.regions[*region].edge;
            std::optional<Paint> paint = edge ? ctx.style.stroke : ctx.style.fill;
            if (remove)
                paint.reset();
            const NodeId group = *it;
            const std::size_t at = *region;
            const float width = ctx.style.strokeWidth;
            ctx.drawing.change([&](const Document& d, NodeId&) { return structure::paintRegion(d, group, at, paint, width); });
            return true;
        }
        return false;
    }
};
