#pragma once
#include <optional>
#include <vector>
#include "core/document/hit_test.hpp"
#include "core/document/path_geometry.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/select_handles.hpp"
#include "core/tools/tool.hpp"

// Selects and transforms whole shapes (the black arrow).
//
//   click a shape        selects it and the rest of its group (Shift toggles)
//   click empty space    deselects (Shift keeps the selection)
//   drag a shape         moves the selection (Shift: along one axis)
//   drag a box handle    scales (Shift: proportional, Alt: from the center)
//   drag outside a corner  rotates (Shift: in 15 degree steps)
//   drag empty space     marquee: selects every shape the box touches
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
        const bool shift = info.mods.shift;

        if (const auto box = selops::selectionBounds(ctx.drawing, ctx.selection))
        {
            const BoxHandle h = boxhandle::hit(*box, p, ctx.docDistance(1.0));
            if (h != BoxHandle::None)
            {
                mode_ = h == BoxHandle::Rotate ? Mode::Rotate : Mode::Scale;
                handle_ = h;
                box_ = *box;
                ctx.drawing.beginEdit(ctx.selection.ids());
                return;
            }
        }
        if (const auto hit = hitShape(ctx.drawing, p, ctx.docDistance(kHitTolerance), ctx.hitMode()))
        {
            const std::vector<ShapeId> group = ctx.drawing.groupOf(*hit);
            if (shift)
            {
                const bool allIn = std::all_of(group.begin(), group.end(), [&](ShapeId id) { return ctx.selection.has(id); });
                for (ShapeId id : group)
                    allIn ? ctx.selection.remove(id) : ctx.selection.add(id);
                return;
            }
            if (!ctx.selection.has(*hit))
                ctx.selection.set(group);
            else if (ctx.selection.count() > 1)
                clickSelect_ = hit; // a plain click on one of many narrows to it
            mode_ = Mode::Move;
            ctx.drawing.beginEdit(ctx.selection.ids());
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
            if (info.mods.shift)
                (std::fabs(d.x) > std::fabs(d.y)) ? d.y = 0.0 : d.x = 0.0;
            applyLive(ctx, Affine::translation(d));
            break;
        }
        case Mode::Scale:
            applyLive(ctx, boxhandle::scale(box_, handle_, p, info.mods.shift, info.mods.alt));
            break;
        case Mode::Rotate:
            applyLive(ctx, boxhandle::rotate(box_.center(), start_, p, info.mods.shift));
            break;
        case Mode::Marquee:
            marquee_ = Bounds::fromCorners(start_, p);
            ctx.selection.set(withTouched(ctx));
            ++rev_;
            break;
        case Mode::None:
            break;
        }
    }

    void pointerUp(ToolContext& ctx, Point, const PointerInfo&) override
    {
        if (mode_ == Mode::Move && !moved_ && clickSelect_)
            ctx.selection.set(ctx.drawing.groupOf(*clickSelect_));
        end(ctx);
    }

    // A cancelled gesture keeps what was done so far.
    void cancel(ToolContext& ctx) override { end(ctx); }

    void overlay(ToolOverlay& out) const override { out.marquee = marquee_; }
    unsigned previewRevision() const override { return rev_; }

private:
    enum class Mode { None, Move, Scale, Rotate, Marquee };

    // Puts every shape of the open edit where `m` takes it from where it started.
    void applyLive(ToolContext& ctx, const Affine& m)
    {
        for (ShapeId id : ctx.selection.ids())
            if (const Shape* before = ctx.drawing.editStart(id))
            {
                Shape s = *before;
                s.subpaths = transformed(before->subpaths, m);
                ctx.drawing.editShape(s);
            }
    }

    // The shapes selected before the marquee began plus those it touches now.
    std::vector<ShapeId> withTouched(ToolContext& ctx) const
    {
        std::vector<ShapeId> ids = initial_;
        if (!marquee_)
            return ids;
        const Bounds marquee = *marquee_;
        for (const Shape& s : ctx.drawing.shapes())
            if (shapeTouchesBounds(s, marquee, ctx.hitMode()))
                for (ShapeId id : ctx.drawing.groupOf(s.id))
                    ids.push_back(id);
        return ids;
    }

    void end(ToolContext& ctx)
    {
        ctx.drawing.commitEdit();
        if (marquee_)
        {
            marquee_.reset();
            ++rev_;
        }
        mode_ = Mode::None;
    }

    Mode mode_ = Mode::None;
    Point start_;
    bool moved_ = false;
    BoxHandle handle_ = BoxHandle::None;
    Bounds box_;
    std::optional<ShapeId> clickSelect_;
    std::vector<ShapeId> initial_;
    std::optional<Bounds> marquee_;
    unsigned rev_ = 0;
};
