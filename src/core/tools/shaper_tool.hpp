#pragma once
#include <vector>
#include "core/geometry/shaper.hpp"
#include "core/tools/pencil_tool.hpp"

// Sketch a line, triangle, rectangle or ellipse: it becomes the clean shape. A
// sketch that looks like none of them makes nothing.
class ShaperTool final : public PencilTool
{
protected:
    void commit(ToolContext& ctx, const std::vector<Point>& stroke) override
    {
        auto match = shaper::recognize(stroke);
        const NodeId parent = ctx.insertParent();
        if (!match || parent == 0)
            return;
        Shape s;
        s.subpaths = {std::move(match->path)};
        s.live = match->live;
        s.style = ctx.style;
        ctx.selection.only(ctx.drawing.addShape(std::move(s), parent));
    }
};
