#pragma once
#include <optional>
#include <vector>
#include "core/document/hit_test.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/path_geometry.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/move_drag.hpp"
#include "core/tools/select_handles.hpp"
#include "core/tools/snap_session.hpp"
#include "core/tools/tool.hpp"

// Selects and transforms whole shapes (the black arrow).
//
//   click a shape        selects what the click stands for (selectionUnit): the
//                        outermost group it is in, as one thing, or the shape itself;
//                        inside an isolated group, the child it is in (Shift toggles)
//   click a selected one of several   narrows to it, or, while Align To is Key
//                        Object, makes it the key object
//   click empty space    deselects (Shift keeps the selection)
//   drag a shape         moves the selection (Shift: along one axis, Alt: a copy)
//   drag a box handle    scales (Shift: proportional, Alt: from the center)
//   drag outside a corner  rotates (Shift: in 15 degree steps)
//   drag empty space     marquee: selects every thing the box touches
//
// Hidden and locked shapes cannot be picked, and inside an isolation root nothing
// outside it can.
//
// A move, scale or rotate is one undo step: the shapes are changed live through
// the drawing's edit session and recorded when the pointer is released.
class SelectTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        start_ = p;
        moved_ = false;
        mode_ = Mode::None;
        clickSelect_.reset();
        applied_.reset();
        move_.reset();
        const bool shift = info.mods.shift;

        if (const auto boxes = selops::selectionBox(ctx.drawing, ctx.selection, ctx.previewBounds))
        {
            const Bounds& box = boxes->visible;
            const BoxHandle h = boxhandle::hit(box, p, ctx.docDistance(1.0));
            if (h != BoxHandle::None)
            {
                mode_ = h == BoxHandle::Rotate ? Mode::Rotate : Mode::Scale;
                handle_ = h;
                box_ = box;
                geometry_ = boxes->geometry;
                beginLive(ctx);
                snap_.begin(ctx, live_);
                return;
            }
        }
        if (const auto hit = ctx.hit(p))
        {
            const NodeId unit = ctx.unitOf(*hit);
            if (shift)
            {
                ctx.selection.toggle(unit);
                return;
            }
            if (!ctx.selection.has(unit))
                ctx.selection.only(unit);
            else if (ctx.selection.count() > 1)
                clickSelect_ = unit; // a plain click on one of many narrows to it
            mode_ = Mode::Move;
            beginLive(ctx);
            if (const auto box = selops::selectionBounds(ctx.drawing, ctx.selection, ctx.previewBounds))
                box_ = *box;
            snap_.begin(ctx, info.mods.alt ? std::vector<NodeId>{} : live_); // a copy may snap to the originals
            return;
        }
        if (!shift)
            ctx.selection.clear();
        initial_ = ctx.selection.ids();
        mode_ = Mode::Marquee;
        marquee_ = Bounds{p.x, p.y, p.x, p.y};
        ++rev_;
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        switch (mode_)
        {
        case Mode::Move:
        {
            Point d = p - start_;
            if (!moved_ && length(d) * ctx.pxScale < kDragThreshold)
                return;
            moved_ = true;
            bool along = true, across = true; // which axes may snap (one only when Shift holds the move to one)
            if (info.mods.shift)
            {
                const bool horizontal = std::fabs(d.x) > std::fabs(d.y);
                (horizontal ? d.y : d.x) = 0.0;
                (horizontal ? across : along) = false;
            }
            d = snap_.moved(box_, d, along, across);
            move_.to(ctx, live_, d, info.mods.alt);
            break;
        }
        case Mode::Scale:
            applyLive(ctx, fitToVisible({box_, geometry_},
                                        boxhandle::scale(box_, handle_, snap_.point(p), info.mods.shift, info.mods.alt),
                                        ctx.scaleStrokes));
            break;
        case Mode::Rotate:
            applyLive(ctx, boxhandle::rotate(box_.center(), start_, p, info.mods.shift));
            break;
        case Mode::Marquee:
            marquee_ = Bounds::fromCorners(start_, p);
            ctx.selection.set(orderedItems(ctx.drawing.document(), withTouched(ctx)));
            ++rev_;
            break;
        case Mode::None:
            break;
        }
    }

    void pointerUp(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (move_.moving() && info.mods.alt != move_.copying())
            pointerMove(ctx, p, info); // Alt pressed or let go since the last move
        if (mode_ == Mode::Move && !moved_ && clickSelect_)
        {
            if (ctx.picksKeyObject)
                ctx.selection.setKey(*clickSelect_);
            else
                ctx.selection.only(*clickSelect_);
        }
        end(ctx);
    }

    // A cancelled gesture keeps what was done so far.
    void cancel(ToolContext& ctx) override { end(ctx, true); }

    void overlay(ToolOverlay& out) const override
    {
        out.marquee = marquee_;
        out.snapMarks = snap_.marks();
        out.ghosts = move_.ghosts();
    }
    unsigned previewRevision() const override { return rev_ + snap_.revision() + move_.revision(); }

private:
    enum class Mode { None, Move, Scale, Rotate, Marquee };

    // Opens the edit session on the shapes the selection stands for.
    void beginLive(ToolContext& ctx)
    {
        live_ = ctx.selection.shapeIds(ctx.drawing.document());
        ctx.drawing.beginEdit(live_);
    }

    // Puts every shape of the open edit where `m` takes it from where it started.
    void applyLive(ToolContext& ctx, const Affine& m)
    {
        applied_ = m;
        for (NodeId id : live_)
            if (const Shape* before = ctx.drawing.editStart(id))
            {
                Shape s = *before;
                transformShape(s, m, ctx.scaleStrokes); // s is a copy of *before
                ctx.drawing.editShape(s);
            }
    }

    // The things selected before the marquee began plus those it touches now: what a
    // click on each touched shape would select.
    std::vector<NodeId> withTouched(ToolContext& ctx) const
    {
        std::vector<NodeId> ids = initial_;
        if (!marquee_)
            return ids;
        const Bounds marquee = *marquee_;
        for (const Shape& s : ctx.drawing.shapes())
            if (ctx.pickable(s.id) && shapeTouchesBounds(s, marquee, ctx.hitMode()))
                if (const NodeId unit = ctx.unitOf(s.id))
                    ids.push_back(unit);
        return ids;
    }

    void end(ToolContext& ctx, bool cancelled = false)
    {
        snap_.end();
        if (move_.moving())
            move_.finish(ctx, cancelled);
        else if (ctx.drawing.commitEdit() && applied_ && ctx.lastTransform)
            *ctx.lastTransform = xform::Repeat{*applied_, false};
        applied_.reset();
        if (marquee_)
        {
            marquee_.reset();
            ++rev_;
        }
        mode_ = Mode::None;
    }

    SnapSession snap_;
    MoveDrag move_;
    std::optional<Affine> applied_; // the last scale or turn of this drag
    Mode mode_ = Mode::None;
    Point start_;
    bool moved_ = false;
    BoxHandle handle_ = BoxHandle::None;
    Bounds box_;
    Bounds geometry_; // of the paths alone, when a scale began
    std::optional<NodeId> clickSelect_; // the selected thing a plain click was on
    std::vector<NodeId> live_;          // the shapes of the open edit
    std::vector<NodeId> initial_;
    std::optional<Bounds> marquee_;
    unsigned rev_ = 0;
};
