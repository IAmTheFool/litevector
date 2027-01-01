#pragma once
#include <algorithm>
#include <cstddef>
#include <set>
#include <vector>
#include "core/document/path.hpp"
#include "core/document/path_geometry.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/tool.hpp"

// Selects anchors and segments inside a free-hand loop.
//
//   drag around anchors   selects them
//   drag across segments  selects their two end anchors
//   Shift                 adds to the selection
//   Alt                   takes out of the selection
//   click                 deselects (not with Shift or Alt)
//
// The loop closes itself. Hidden and locked shapes are left, and inside an
// isolation root everything outside it.
class LassoTool final : public Tool
{
public:
    void pointerDown(ToolContext&, Point p, const PointerInfo& info) override
    {
        loop_ = {p};
        add_ = info.mods.shift;
        take_ = info.mods.alt;
        dragged_ = false;
        ++rev_;
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        if (loop_.empty())
            return;
        if (distance(p, loop_.front()) * ctx.pxScale >= kDragThreshold)
            dragged_ = true;
        if (distance(p, loop_.back()) * ctx.pxScale >= 1.0) // a point per screen unit is plenty
        {
            loop_.push_back(p);
            ++rev_;
        }
    }

    void pointerUp(ToolContext& ctx, Point, const PointerInfo&) override
    {
        if (!loop_.empty())
        {
            if (dragged_)
                apply(ctx);
            else if (!add_ && !take_)
                ctx.selection.clear();
        }
        drop();
    }

    void cancel(ToolContext&) override { drop(); }

    void overlay(ToolOverlay& out) const override
    {
        if (dragged_)
            out.lasso = loop_;
    }
    unsigned previewRevision() const override { return rev_; }

private:
    void drop()
    {
        loop_.clear();
        dragged_ = false;
        ++rev_;
    }

    static bool segmentsCross(Point a, Point b, Point c, Point d)
    {
        const auto side = [](Point o, Point u, Point v) { return (u.x - o.x) * (v.y - o.y) - (u.y - o.y) * (v.x - o.x); };
        return side(c, d, a) * side(c, d, b) <= 0 && side(a, b, c) * side(a, b, d) <= 0 &&
               std::max(a.x, b.x) >= std::min(c.x, d.x) && std::max(c.x, d.x) >= std::min(a.x, b.x) &&
               std::max(a.y, b.y) >= std::min(c.y, d.y) && std::max(c.y, d.y) >= std::min(a.y, b.y);
    }

    bool crosses(const Cubic& c, double tolerance) const
    {
        std::vector<Point> line{c.p0};
        bezier::flattenInto(c, tolerance, line);
        for (std::size_t i = 1; i < line.size(); ++i)
            for (std::size_t j = 0; j < loop_.size(); ++j)
                if (segmentsCross(line[i - 1], line[i], loop_[j], loop_[(j + 1) % loop_.size()]))
                    return true;
        return false;
    }

    void apply(ToolContext& ctx)
    {
        Path loop;
        loop.closed = true;
        for (const Point p : loop_)
            loop.anchors.push_back(Anchor{p, {}, {}, false});
        const std::vector<Path> area{loop};

        selops::expandToShapes(ctx.drawing, ctx.selection);
        if (!add_ && !take_)
            ctx.selection.clear();
        for (const Shape& s : ctx.drawing.shapes())
        {
            if (!ctx.pickable(s.id))
                continue;
            std::set<AnchorRef> found;
            for (std::size_t sp = 0; sp < s.subpaths.size(); ++sp)
            {
                const Path& path = s.subpaths[sp];
                std::vector<bool> inside;
                for (std::size_t i = 0; i < path.anchors.size(); ++i)
                {
                    inside.push_back(pathsContain(area, ShapeFillRule::EvenOdd, path.anchors[i].pos));
                    if (inside.back())
                        found.insert(AnchorRef{s.id, sp, i});
                }
                for (std::size_t i = 0; i < path.segmentCount(); ++i)
                {
                    const std::size_t next = (i + 1) % path.anchors.size();
                    if (!inside[i] && !inside[next] && crosses(path.segment(i), ctx.docDistance(0.5)))
                    {
                        found.insert(AnchorRef{s.id, sp, i});
                        found.insert(AnchorRef{s.id, sp, next});
                    }
                }
            }
            if (found.empty())
                continue;
            if (take_)
                takeOut(ctx.selection, s.id, found);
            else
                for (const AnchorRef& a : found)
                    ctx.selection.addAnchor(a);
        }
    }

    // A shape selected as a whole, or left with no selected anchor, is dropped.
    static void takeOut(Selection& sel, NodeId shape, const std::set<AnchorRef>& found)
    {
        if (!sel.has(shape))
            return;
        for (const AnchorRef& a : found)
            if (sel.hasAnchor(a))
                sel.toggleAnchor(a);
        const auto& left = sel.anchors();
        const bool partly = std::any_of(left.begin(), left.end(), [shape](const AnchorRef& a) { return a.shape == shape; });
        if (!partly)
            sel.remove(shape);
    }

    std::vector<Point> loop_;
    bool add_ = false, take_ = false, dragged_ = false;
    unsigned rev_ = 0;
};
