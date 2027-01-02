#pragma once
#include <vector>
#include "core/geometry/blob.hpp"
#include "core/ops/blob_ops.hpp"
#include "core/tools/pencil_tool.hpp"

// Paints filled shapes with a round brush. The paint is the stroke color (the
// fill color when there is no stroke). A pen's pressure changes the width, from
// nothing up to twice the size; a mouse (0.5) paints at the size.
class BlobBrushTool final : public PencilTool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        dabs_.clear();
        look_ = lookFor(ctx.style);
        size_ = ctx.options.blobSize;
        if (!look_.fill)
            return;
        dabs_.push_back({p, radiusFor(info.pressure)});
        PencilTool::pointerDown(ctx, p, info);
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (!dabs_.empty())
            dabs_.push_back({p, radiusFor(info.pressure)});
        PencilTool::pointerMove(ctx, p, info);
    }

    void overlay(ToolOverlay& out) const override
    {
        PencilTool::overlay(out);
        if (!out.shape)
            return;
        out.shape->style = look_; // the line shown as wide as the brush
        out.shape->style.fill.reset();
        out.shape->style.stroke = look_.fill;
        out.shape->style.strokeWidth = static_cast<float>(size_);
        out.shape->style.cap = StrokeCap::Round;
        out.shape->style.join = StrokeJoin::Round;
    }

protected:
    void commit(ToolContext& ctx, const std::vector<Point>&) override
    {
        auto area = blob::area(dabs_, 0.5 * unit(), kDirectionSpan * unit());
        dabs_.clear();
        if (!area)
            return;
        if (const NodeId id = selops::paintBlob(ctx.drawing, std::move(*area), look_, ctx.insertParent()); id != 0)
            ctx.selection.only(id);
    }

private:
    static ShapeStyle lookFor(const ShapeStyle& current)
    {
        ShapeStyle s;
        s.fill = current.stroke ? current.stroke : current.fill;
        s.stroke.reset();
        s.opacity = current.opacity;
        s.blend = current.blend;
        return s;
    }

    double radiusFor(float pressure) const { return size_ * std::clamp(static_cast<double>(pressure), 0.05, 1.0); }

    std::vector<blob::Dab> dabs_;
    ShapeStyle look_;
    double size_ = 0;
};
