#pragma once
#include <cmath>
#include <optional>
#include <vector>
#include "core/geometry/transform_gestures.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/snap_session.hpp"
#include "core/tools/tool.hpp"

// The Rotate, Scale, Reflect and Shear tools: transform the selection around a point
// the user places. A click puts the origin there (until then it is the middle of the
// selection, and it is forgotten when the selection changes); a drag builds a transform
// from where the button went down and where the pointer is (core/geometry/transform_gestures.hpp)
// and applies it to the selection's shapes as they were at the press, live. One drag is
// one undo step; Esc cancels. The pointer snaps like the other tools'. The four differ
// only in build().
class TransformTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        reset();
        live_ = ctx.selection.shapeIds(ctx.drawing.document());
        if (live_.empty())
            return;
        snap_.begin(ctx, live_);
        start_ = snap_.point(docPos);
        origin_ = origin(ctx);
        pressed_ = true;
        minDist_ = ctx.docDistance(kMinOriginDistance);
        dragDist_ = ctx.docDistance(kDragThreshold);
    }

    void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (!pressed_)
            return;
        if (!moved_ && distance(docPos, start_) < dragDist_)
            return;
        if (!moved_)
        {
            moved_ = true;
            ctx.drawing.beginEdit(live_);
        }
        cur_ = snap_.point(docPos);
        const std::optional<Affine> m = build(origin_, start_, cur_, info, minDist_);
        applied_ = m;
        for (NodeId id : live_)
            if (const Shape* before = ctx.drawing.editStart(id))
            {
                Shape s = *before;
                transformShape(s, m ? *m : Affine{}, ctx.scaleStrokes); // no transform yet: as it was
                ctx.drawing.editShape(s);
            }
        ++rev_;
    }

    void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (!pressed_)
            return;
        if (moved_)
        {
            pointerMove(ctx, docPos, info);
            if (ctx.drawing.commitEdit() && applied_ && ctx.lastTransform)
                *ctx.lastTransform = xform::Repeat{*applied_, false};
        }
        else
        {
            explicit_ = start_; // a click: the origin goes here
            explicitFor_ = ctx.selection.revision();
            shown_ = start_;
        }
        reset();
        ++rev_;
    }

    void cancel(ToolContext& ctx) override
    {
        if (moved_)
            ctx.drawing.cancelEdit();
        reset();
        ++rev_;
    }

    void hover(ToolContext& ctx, Point, const PointerInfo&) override
    {
        const std::optional<Point> now = ctx.selection.shapeIds(ctx.drawing.document()).empty()
                                             ? std::nullopt
                                             : std::optional<Point>(origin(ctx));
        if (now != shown_)
        {
            shown_ = now;
            ++rev_;
        }
    }

    void overlay(ToolOverlay& out) const override
    {
        out.origin = pressed_ ? std::optional<Point>(origin_) : shown_;
        if (moved_)
            out.handles.push_back({origin_, cur_}); // a line from the origin to the pointer
        out.snapMarks = snap_.marks();
    }
    unsigned previewRevision() const override { return rev_ + snap_.revision(); }

protected:
    static constexpr double kMinOriginDistance = 6.0; // screen units
    static constexpr double kDragThreshold = 3.0;      // screen units

    // The transform for this drag, or nothing when it cannot be told yet.
    virtual std::optional<Affine> build(Point origin, Point start, Point cur, const PointerInfo& info, double minDist) const = 0;

private:
    // Where the transform is around: the point that was clicked, while the selection is
    // the one it was clicked for, else the middle of the selection.
    Point origin(const ToolContext& ctx) const
    {
        if (explicit_ && explicitFor_ == ctx.selection.revision())
            return *explicit_;
        const auto box = selops::selectionBounds(ctx.drawing, ctx.selection, ctx.previewBounds);
        return box ? box->center() : Point{0, 0};
    }

    void reset()
    {
        pressed_ = false;
        moved_ = false;
        live_.clear();
        snap_.end();
    }

    SnapSession snap_;
    std::vector<NodeId> live_;
    std::optional<Point> explicit_, shown_;
    unsigned explicitFor_ = 0;
    Point start_, cur_, origin_;
    std::optional<Affine> applied_;
    double minDist_ = 0, dragDist_ = 0;
    bool pressed_ = false, moved_ = false;
    unsigned rev_ = 0;
};

class RotateTool final : public TransformTool
{
protected:
    std::optional<Affine> build(Point o, Point s, Point c, const PointerInfo& i, double m) const override
    {
        return gesture::rotate(o, s, c, i.mods.shift, m);
    }
};

class ScaleTool final : public TransformTool
{
protected:
    std::optional<Affine> build(Point o, Point s, Point c, const PointerInfo& i, double m) const override
    {
        return gesture::scale(o, s, c, i.mods.shift, m);
    }
};

class ReflectTool final : public TransformTool
{
protected:
    std::optional<Affine> build(Point o, Point, Point c, const PointerInfo& i, double m) const override
    {
        return gesture::reflect(o, c, i.mods.shift, m);
    }
};

class ShearTool final : public TransformTool
{
protected:
    std::optional<Affine> build(Point o, Point s, Point c, const PointerInfo& i, double m) const override
    {
        return gesture::shear(o, s, c, i.mods.shift, m);
    }
};
