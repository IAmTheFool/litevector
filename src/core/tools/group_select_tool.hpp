#pragma once
#include <cmath>
#include <optional>
#include <vector>
#include "core/geometry/affine.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/move_drag.hpp"
#include "core/tools/snap_session.hpp"
#include "core/tools/tool.hpp"

// Selects inside groups, one level per click.
//
//   click a shape         selects that shape alone, even inside a group
//   click it again        selects the group around it, then the one around that
//   Shift+click           adds the shape, or takes it out
//   drag                  moves the selection (Shift: along one axis, Alt: a copy)
//   drag empty space      marquee: selects the shapes the box touches
class GroupSelectTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        start_ = p;
        moved_ = false;
        mode_ = Mode::None;
        clickSelect_.reset();
        move_.reset();
        const bool shift = info.mods.shift;
        const Document& doc = ctx.drawing.document();

        if (const auto hit = ctx.hit(p))
        {
            if (shift)
            {
                const bool covered = ctx.selection.covers(doc, *hit);
                if (covered && !ctx.selection.has(*hit))
                    selops::expandToShapes(ctx.drawing, ctx.selection);
                if (covered)
                    ctx.selection.remove(*hit);
                else
                    ctx.selection.add(*hit);
                return;
            }
            // The outermost selected thing holding the shape, if any.
            const NodeId top = ctx.unitOf(*hit);
            NodeId held = 0;
            for (const Node* n = findNode(doc, *hit); n; n = findNode(doc, n->parent))
            {
                if (ctx.selection.has(n->id))
                    held = n->id;
                if (n->id == top)
                    break;
            }
            if (!held)
                ctx.selection.only(*hit);
            else if (held != top)
                clickSelect_ = findNode(doc, held)->parent; // on release, unless this is a drag
            else if (ctx.selection.count() > 1)
                clickSelect_ = hit; // start again from the shape
            mode_ = Mode::Move;
            live_ = ctx.selection.shapeIds(doc);
            ctx.drawing.beginEdit(live_);
            if (const auto box = selops::selectionBounds(ctx.drawing, ctx.selection, ctx.previewBounds))
                box_ = *box;
            snap_.begin(ctx, info.mods.alt ? std::vector<NodeId>{} : live_);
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
        if (mode_ == Mode::Marquee)
        {
            marquee_ = Bounds::fromCorners(start_, p);
            std::vector<NodeId> ids = initial_;
            for (const Shape& s : ctx.drawing.shapes())
                if (ctx.pickable(s.id) && shapeTouchesBounds(s, *marquee_, ctx.hitMode()))
                    ids.push_back(s.id);
            ctx.selection.set(ids);
            ++rev_;
            return;
        }
        if (mode_ != Mode::Move)
            return;
        Point d = p - start_;
        if (!moved_ && length(d) * ctx.pxScale < kDragThreshold)
            return;
        moved_ = true;
        bool along = true, across = true;
        if (info.mods.shift)
        {
            const bool horizontal = std::fabs(d.x) > std::fabs(d.y);
            (horizontal ? d.y : d.x) = 0.0;
            (horizontal ? across : along) = false;
        }
        d = snap_.moved(box_, d, along, across);
        move_.to(ctx, live_, d, info.mods.alt);
    }

    void pointerUp(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (move_.moving() && info.mods.alt != move_.copying())
            pointerMove(ctx, p, info);
        if (mode_ == Mode::Move && !moved_ && clickSelect_)
            ctx.selection.only(*clickSelect_);
        end(ctx);
    }

    void cancel(ToolContext& ctx) override { end(ctx, true); }

    void overlay(ToolOverlay& out) const override
    {
        out.marquee = marquee_;
        out.snapMarks = snap_.marks();
        out.ghosts = move_.ghosts();
    }
    unsigned previewRevision() const override { return rev_ + snap_.revision() + move_.revision(); }

private:
    enum class Mode { None, Move, Marquee };

    void end(ToolContext& ctx, bool cancelled = false)
    {
        snap_.end();
        if (move_.moving())
            move_.finish(ctx, cancelled);
        else
            ctx.drawing.commitEdit();
        if (marquee_)
        {
            marquee_.reset();
            ++rev_;
        }
        mode_ = Mode::None;
    }

    SnapSession snap_;
    MoveDrag move_;
    Mode mode_ = Mode::None;
    Point start_;
    bool moved_ = false;
    Bounds box_;
    std::optional<NodeId> clickSelect_; // what a plain click (no drag) selects
    std::vector<NodeId> live_;          // the shapes of the open edit
    std::vector<NodeId> initial_;
    std::optional<Bounds> marquee_;
    unsigned rev_ = 0;
};
