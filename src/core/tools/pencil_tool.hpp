#pragma once
#include <vector>
#include "core/geometry/curve_fit.hpp"
#include "core/tools/tool.hpp"
#include "core/tools/tool_options.hpp"

// Freehand drawing. While the button is down the stroke is shown as it was drawn;
// on release it becomes one shape of few smooth curves (curve_fit.hpp), as one
// undo step, and is selected. Ending near where it began closes it. The
// Smoothness option is how far (on screen) the curves may pass from the stroke:
// higher gives fewer anchors. A stroke too short to see makes nothing.
class PencilTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        stroke_.clear();
        if (ctx.insertParent() == 0)
            return; // a hidden or locked place takes no new shapes
        previewStyle_ = previewStyleFor(ctx.style);
        stroke_.push_back(p);
        context_ = {ctx.pxScale, ctx.options.pencilSmoothness};
        length_ = 0;
        ++rev_;
    }

    void pointerMove(ToolContext&, Point p, const PointerInfo&) override { add(p); }

    void pointerUp(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        add(p);
        finish(ctx);
    }

    void cancel(ToolContext&) override
    {
        stroke_.clear();
        ++rev_;
    }

    // Also when another tool is chosen in the middle of a stroke: keep it.
    void finish(ToolContext& ctx) override
    {
        if (stroke_.empty())
            return;
        const double unit = 1.0 / context_.pxScale; // one screen unit
        if (length_ >= kShapeMinDrag * unit)
        {
            const bool closed = length_ > 4 * kCloseDistance * unit && distance(stroke_.front(), stroke_.back()) <= kCloseDistance * unit;
            Shape s;
            s.subpaths = {curvefit::fit(stroke_, context_.smoothness * unit, kDirectionSpan * unit, closed)};
            s.style = ctx.style;
            if (const NodeId parent = ctx.insertParent(); parent != 0 && s.subpaths[0].anchors.size() >= 2)
                ctx.selection.only(ctx.drawing.addShape(std::move(s), parent));
        }
        stroke_.clear();
        ++rev_;
    }

    void overlay(ToolOverlay& out) const override
    {
        if (stroke_.size() < 2)
            return;
        Shape s;
        s.subpaths.resize(1);
        for (const Point p : stroke_)
            s.subpaths[0].anchors.push_back(Anchor{p, {}, {}, false});
        s.style = previewStyle_;
        out.shape = std::move(s);
    }

    unsigned previewRevision() const override { return rev_; }

private:
    // Screen distances.
    static constexpr double kCloseDistance = 10; // an end this near the start closes the path
    static constexpr double kDirectionSpan = 8;  // the length a direction is measured over

    // The view and the option as they were at press time.
    struct Context
    {
        double pxScale = 1;
        int smoothness = 4;
    };

    void add(Point p)
    {
        if (stroke_.empty() || distance(stroke_.back(), p) * context_.pxScale < 0.5)
            return;
        length_ += distance(stroke_.back(), p);
        stroke_.push_back(p);
        ++rev_;
    }

    std::vector<Point> stroke_; // empty: not drawing
    double length_ = 0;
    Context context_;
    ShapeStyle previewStyle_;
    unsigned rev_ = 0;
};
