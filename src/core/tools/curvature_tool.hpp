#pragma once
#include <cstddef>
#include <optional>
#include "core/geometry/curvature_fit.hpp"
#include "core/tools/snap_session.hpp"
#include "core/tools/tool.hpp"

// Draws a smooth path through clicked points.
//
//   click                  adds a smooth point (Alt: a corner)
//   drag a point           moves it; the curve follows
//   Alt+click a point      smooth / corner
//   click the first point  closes the path and finishes it (three points or more)
//   Enter, or another tool finishes an open path
//
// As with the Pen, the path lives in the tool until it is finished, then becomes
// one shape (one undo step).
class CurvatureTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        const double tol = ctx.docDistance(kHitTolerance);
        if (path_.anchors.empty())
        {
            if (ctx.insertParent() == 0)
                return;
            previewStyle_ = previewStyleFor(ctx.style);
            snap_.begin(ctx);
        }
        down_ = hover_ = p;
        moved_ = closes_ = false;
        grabbed_ = under(p, tol);
        if (grabbed_)
        {
            Anchor& a = path_.anchors[*grabbed_];
            if (info.mods.alt)
                a.smooth = !a.smooth;
            else
                closes_ = *grabbed_ == 0 && path_.anchors.size() >= 3;
        }
        else
        {
            const Point at = snap_.point(p);
            snap_.addPoint(at);
            grabbed_ = path_.anchors.size();
            path_.anchors.push_back(Anchor{at, {}, {}, !info.mods.alt});
        }
        ++rev_;
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        hover_ = p;
        if (grabbed_ && (moved_ || length(p - down_) * ctx.pxScale >= kDragThreshold))
        {
            moved_ = true;
            path_.anchors[*grabbed_].pos = snap_.point(p);
        }
        ++rev_;
    }

    void pointerUp(ToolContext& ctx, Point, const PointerInfo&) override
    {
        grabbed_.reset();
        if (closes_ && !moved_)
        {
            path_.closed = true;
            finish(ctx);
        }
        closes_ = false;
        ++rev_;
    }

    void cancel(ToolContext&) override
    {
        grabbed_.reset();
        closes_ = false;
    }

    void hover(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        if (path_.anchors.empty())
            return;
        closing_ = path_.anchors.size() >= 3 && under(p, ctx.docDistance(kHitTolerance)) == std::size_t{0};
        hover_ = snap_.point(p);
        ++rev_;
    }

    void finish(ToolContext& ctx) override
    {
        if (path_.anchors.size() >= 2)
            if (const NodeId parent = ctx.insertParent(); parent != 0)
            {
                Shape s;
                s.subpaths = {curvature::fit(path_)};
                s.style = ctx.style;
                ctx.selection.only(ctx.drawing.addShape(std::move(s), parent));
            }
        path_ = Path{};
        grabbed_.reset();
        closing_ = closes_ = false;
        snap_.end();
        ++rev_;
    }

    void overlay(ToolOverlay& out) const override
    {
        if (path_.anchors.empty())
            return;
        Path shown = path_;
        if (!grabbed_)
        {
            if (closing_)
                shown.closed = true;
            else
                shown.anchors.push_back(Anchor{hover_, {}, {}, true}); // the curve to the pointer
        }
        Shape s;
        s.subpaths = {curvature::fit(std::move(shown))};
        s.style = previewStyle_;
        out.shape = std::move(s);
        for (const Anchor& a : path_.anchors)
            out.anchors.push_back(a.pos);
        out.snapMarks = snap_.marks();
    }
    unsigned previewRevision() const override { return rev_ + snap_.revision(); }

    // The points so far, without handles (for tests).
    const Path& path() const { return path_; }

private:
    std::optional<std::size_t> under(Point p, double tol) const
    {
        for (std::size_t i = 0; i < path_.anchors.size(); ++i)
            if (distance(path_.anchors[i].pos, p) <= tol)
                return i;
        return std::nullopt;
    }

    SnapSession snap_;
    Path path_;
    std::optional<std::size_t> grabbed_;
    bool moved_ = false, closes_ = false, closing_ = false;
    Point down_, hover_;
    ShapeStyle previewStyle_;
    unsigned rev_ = 0;
};
