#pragma once
#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>
#include "core/ops/shape_builder_ops.hpp"
#include "core/tools/tool.hpp"

// Drag across areas of the selected shapes to merge them into one; with Alt they
// are removed. A click takes one area out as a shape of its own. The area under
// the pointer is shaded.
class ShapeBuilderTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        refresh(ctx);
        picked_.clear();
        dragging_ = true;
        last_ = p;
        pick(p);
        show(ctx, info.mods.alt);
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (!dragging_)
            return;
        // A fast drag jumps: look at the points in between too.
        const double step = ctx.docDistance(2.0);
        const int steps = static_cast<int>(std::clamp(distance(last_, p) / step, 1.0, 500.0));
        for (int i = 1; i <= steps; ++i)
            pick(lerp(last_, p, static_cast<double>(i) / steps));
        last_ = p;
        show(ctx, info.mods.alt);
    }

    void pointerUp(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (!dragging_)
            return;
        pointerMove(ctx, p, info);
        dragging_ = false;
        shapebuilder::applyRegions(ctx.drawing, ctx.selection, ids_, regions_, picked_, info.mods.alt);
        forget();
    }

    void cancel(ToolContext&) override
    {
        dragging_ = false;
        forget();
    }

    void hover(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        refresh(ctx);
        picked_.clear();
        pick(p);
        show(ctx, info.mods.alt);
    }

    void finish(ToolContext&) override
    {
        dragging_ = false;
        forget();
    }

    void overlay(ToolOverlay& out) const override { out.shape = shade_; }
    unsigned previewRevision() const override { return revision_; }

private:
    // The areas are worked out again only when the shapes or the choice change.
    void refresh(const ToolContext& ctx)
    {
        std::vector<NodeId> ids = shapebuilder::sources(ctx.drawing, ctx.selection);
        if (known_ && ids == ids_ && ctx.drawing.revision() == seen_)
            return;
        ids_ = std::move(ids);
        seen_ = ctx.drawing.revision();
        known_ = true;
        regions_ = shapebuilder::regionsOf(ctx.drawing, ids_).value_or(std::vector<shapebuilder::Region>{});
    }

    void pick(Point p)
    {
        const auto at = shapebuilder::regionAt(regions_, p);
        if (at && std::find(picked_.begin(), picked_.end(), *at) == picked_.end())
            picked_.push_back(*at);
    }

    // Shades the picked areas: blue to merge, red to remove.
    void show(const ToolContext& ctx, bool remove)
    {
        std::optional<Shape> shade;
        if (!picked_.empty())
        {
            Shape s;
            for (const std::size_t i : picked_)
                s.subpaths.insert(s.subpaths.end(), regions_[i].paths.begin(), regions_[i].paths.end());
            const Rgba8 edge = remove ? Rgba8{230, 70, 60, 255} : Rgba8{40, 140, 255, 255};
            s.style.fill = Paint{Rgba8{edge.r, edge.g, edge.b, 90}};
            s.style.stroke = Paint{edge};
            s.style.strokeWidth = static_cast<float>(ctx.docDistance(1.5));
            shade = std::move(s);
        }
        if (shade != shade_)
        {
            shade_ = std::move(shade);
            ++revision_;
        }
    }

    // After a change, or when the tool is put down: nothing stays shaded.
    void forget()
    {
        picked_.clear();
        known_ = false;
        if (shade_)
        {
            shade_.reset();
            ++revision_;
        }
    }

    std::vector<NodeId> ids_;
    std::vector<shapebuilder::Region> regions_;
    std::vector<std::size_t> picked_; // indices into regions_
    std::optional<Shape> shade_;
    Point last_;
    unsigned seen_ = 0, revision_ = 0;
    bool known_ = false, dragging_ = false;
};
