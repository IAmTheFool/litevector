#pragma once
#include <vector>
#include "core/geometry/curve_fit.hpp"
#include "core/tools/pencil_edit.hpp"
#include "core/tools/pressure_profile.hpp"
#include "core/tools/tool.hpp"
#include "core/tools/tool_options.hpp"

// Freehand drawing. While the button is down the stroke is shown as it was drawn;
// on release it becomes one shape of few smooth curves (curve_fit.hpp), as one
// undo step, and is selected. Ending near where it began closes it. The
// Smoothness option is how far (on screen) the curves may pass from the stroke:
// higher gives fewer anchors. A stroke too short to see makes nothing.
class PencilTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        stroke_.clear();
        pressure_.clear();
        if (ctx.insertParent() == 0)
            return; // a hidden or locked place takes no new shapes
        previewStyle_ = previewStyleFor(ctx.style);
        shift_ = info.mods.shift;
        stroke_.push_back(p);
        pressure_.push_back(info.pressure);
        context_ = {ctx.pxScale, ctx.options.pencilSmoothness, ctx.options.pencilPressure};
        length_ = 0;
        ++rev_;
    }

    void pointerMove(ToolContext&, Point p, const PointerInfo& info) override { add(p, info.pressure); }

    void pointerUp(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        add(p, pressure_.empty() ? 0.5f : pressure_.back()); // a lifting pen reports none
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
            commit(ctx, stroke_);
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

protected:
    static constexpr double kCloseDistance = 10; // an end this near the start closes the path
    static constexpr double kDirectionSpan = 8;  // the length a direction is measured over
    static constexpr double kEditReach = 10;     // this near a selected path edits it

    // One screen unit, and the smoothness setting, as they were at press time.
    double unit() const { return 1.0 / context_.pxScale; }
    int smoothness() const { return context_.smoothness; }

    // What a finished stroke does. The Pencil: edit a selected path it runs
    // along (Shift: never), otherwise draw a new one.
    virtual void commit(ToolContext& ctx, const std::vector<Point>& stroke)
    {
        const double tolerance = context_.smoothness * unit(), span = kDirectionSpan * unit();
        if (!shift_ && pencilEdit(ctx, stroke, {kEditReach * unit(), tolerance, span}))
            return;
        const bool closed = length_ > 4 * kCloseDistance * unit() && distance(stroke.front(), stroke.back()) <= kCloseDistance * unit();
        Shape s;
        s.subpaths = {curvefit::fit(stroke, tolerance, span, closed)};
        s.style = ctx.style;
        if (WidthProfile widths = pressureProfile(stroke, pressure_, static_cast<float>(context_.pressure) / 100);
            !widths.empty())
        {
            s.style.widths = std::move(widths);
            s.style.align = StrokeAlign::Center;
        }
        if (const NodeId parent = ctx.insertParent(); parent != 0 && s.subpaths[0].anchors.size() >= 2)
            ctx.selection.only(ctx.drawing.addShape(std::move(s), parent));
    }

private:
    // The view and the option as they were at press time.
    struct Context
    {
        double pxScale = 1;
        int smoothness = 4;
        int pressure = 100;
    };

    void add(Point p, float pressure)
    {
        if (stroke_.empty() || distance(stroke_.back(), p) * context_.pxScale < 0.5)
            return;
        length_ += distance(stroke_.back(), p);
        stroke_.push_back(p);
        pressure_.push_back(pressure);
        ++rev_;
    }

    std::vector<Point> stroke_; // empty: not drawing
    std::vector<float> pressure_; // one for each point of the stroke
    double length_ = 0;
    bool shift_ = false;
    Context context_;
    ShapeStyle previewStyle_;
    unsigned rev_ = 0;
};
