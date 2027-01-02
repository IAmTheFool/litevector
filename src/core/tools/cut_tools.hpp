#pragma once
#include <vector>
#include "core/ops/cut_ops.hpp"
#include "core/tools/pencil_tool.hpp"

// The Eraser, Path Eraser and Knife: one drag, one cut. With shapes selected
// they cut only those, otherwise everything under the drag.
class CutTool : public PencilTool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        width_ = ctx.options.eraserSize;
        PencilTool::pointerDown(ctx, p, info);
    }

protected:
    virtual void cut(ToolContext& ctx, const std::vector<NodeId>& ids, const Path& line) = 0;
    double width() const { return width_; } // document units

    void commit(ToolContext& ctx, const std::vector<Point>& stroke) override
    {
        selops::expandToShapes(ctx.drawing, ctx.selection);
        std::vector<NodeId> ids;
        bool selectedOnly = false;
        for (const Shape& s : ctx.drawing.shapes())
            selectedOnly = selectedOnly || (ctx.selection.has(s.id) && ctx.pickable(s.id));
        for (const Shape& s : ctx.drawing.shapes())
            if (ctx.pickable(s.id) && (!selectedOnly || ctx.selection.has(s.id)))
                ids.push_back(s.id);
        const Path line = curvefit::fit(stroke, 0.5 * unit(), kDirectionSpan * unit());
        if (line.anchors.size() >= 2)
            cut(ctx, ids, line);
        ctx.selection.prune(ctx.drawing.document());
        ctx.selection.clearAnchors();
    }

private:
    double width_ = 0;
};

class EraserTool final : public CutTool
{
public:
    void overlay(ToolOverlay& out) const override
    {
        PencilTool::overlay(out);
        if (out.shape) // shown as wide as it cuts
            out.shape->style.strokeWidth = static_cast<float>(width());
    }

protected:
    void cut(ToolContext& ctx, const std::vector<NodeId>& ids, const Path& line) override
    {
        selops::erase(ctx.drawing, ids, line, width());
    }
};

class PathEraserTool final : public CutTool
{
protected:
    void cut(ToolContext& ctx, const std::vector<NodeId>& ids, const Path& line) override
    {
        selops::erasePaths(ctx.drawing, ids, line, 2 * kEditReach * unit());
    }
};

class KnifeTool final : public CutTool
{
protected:
    void cut(ToolContext& ctx, const std::vector<NodeId>& ids, const Path& line) override
    {
        selops::knife(ctx.drawing, ids, line);
    }
};
