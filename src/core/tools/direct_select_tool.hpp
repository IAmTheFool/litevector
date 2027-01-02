#pragma once
#include <map>
#include <optional>
#include <set>
#include <vector>
#include "core/document/hit_test.hpp"
#include "core/document/shape_transform.hpp"
#include "core/geometry/shape_geometry.hpp"
#include "core/ops/anchor_ops.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/corner_drag.hpp"
#include "core/tools/snap_session.hpp"
#include "core/tools/tool.hpp"

// Edits the anchors and handles of paths (the white arrow).
//
//   click a shape            selects that shape alone, showing its anchors
//   click an anchor          selects it (Shift toggles); Alt turns a corner smooth
//                            and a smooth point back to a corner
//   drag a selected anchor   moves every selected anchor (Shift: along one axis)
//   click a segment          selects its two end anchors; drag to move it
//   drag a handle            reshapes the curve; a smooth anchor keeps its
//                            handles in line, Alt breaks them apart
//   drag a shape             moves the whole selected shape
//   drag a corner widget     rounds the selected corners, or all of the shape's
//                            (back to the corner: sharp); Alt+click changes the
//                            type: round, inverted, chamfer
//   drag empty space         marquee: selects the anchors inside the box
//
// It works on shapes, not on groups: a press first replaces a selected group by its
// shapes (selops::expandToShapes). Hidden and locked shapes cannot be picked, and
// inside an isolation root nothing outside it can.
//
// Like the Select tool, a drag is one undo step through the edit session.
class DirectSelectTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        start_ = p;
        moved_ = false;
        mode_ = Mode::None;
        const double tol = ctx.docDistance(kHitTolerance);
        const bool shift = info.mods.shift;
        selops::expandToShapes(ctx.drawing, ctx.selection);

        if (const auto h = hitHandle(ctx.drawing, ctx.selection, p, tol))
        {
            mode_ = Mode::Handle;
            handle_ = *h;
            ctx.drawing.beginEdit({h->anchor.shape});
            return;
        }
        if (const auto press = corners_.press(ctx, p, tol, info.mods.alt); press != CornerDrag::Press::Miss)
        {
            mode_ = press == CornerDrag::Press::Drag ? Mode::Corner : Mode::None;
            return;
        }
        if (const auto ref = hitSelectedAnchor(ctx.drawing, ctx.selection, p, tol))
        {
            if (info.mods.alt)
            {
                Shape s = *ctx.drawing.find(ref->shape);
                s.subpaths[ref->subpath] = anchorops::toggleSmooth(s.subpaths[ref->subpath], ref->index);
                s.live.reset(); // single anchors changed: no longer what it was drawn as
                ctx.drawing.replaceShapes({s});
                ctx.selection.onlyAnchor(*ref);
                return;
            }
            if (shift)
            {
                ctx.selection.toggleAnchor(*ref);
                if (!ctx.selection.hasAnchor(*ref))
                    return;
            }
            else if (!ctx.selection.hasAnchor(*ref))
                ctx.selection.onlyAnchor(*ref);
            mode_ = Mode::Anchors;
            anchorStart_ = ctx.drawing.find(ref->shape)->subpaths[ref->subpath].anchors[ref->index].pos;
            snap_.begin(ctx, anchorShapes(ctx));
            ctx.drawing.beginEdit(anchorShapes(ctx));
            return;
        }
        if (const auto hit = ctx.hit(p))
        {
            if (const Shape* s = ctx.drawing.find(*hit))
                if (const auto seg = nearestSegment(*s, p, tol); seg && !onAnchor(*s, p, tol))
                {
                    pressSegment(ctx, *s, *seg, shift);
                    return;
                }
            if (shift)
                ctx.selection.toggle(*hit);
            else if (!ctx.selection.has(*hit))
                ctx.selection.only(*hit);
            if (ctx.selection.has(*hit))
            {
                mode_ = Mode::Shapes;
                ctx.drawing.beginEdit(ctx.selection.ids());
            }
            return;
        }
        if (!shift)
            ctx.selection.clear();
        initialShapes_ = ctx.selection.ids();
        initialAnchors_.assign(ctx.selection.anchors().begin(), ctx.selection.anchors().end());
        mode_ = Mode::Marquee;
        marquee_ = Bounds{p.x, p.y, p.x, p.y};
        ++rev_;
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (mode_ == Mode::None)
            return;
        if (mode_ == Mode::Marquee)
        {
            marquee_ = Bounds::fromCorners(start_, p);
            selectInside(ctx);
            ++rev_;
            return;
        }
        Point d = p - start_;
        if (mode_ != Mode::Handle && !moved_ && length(d) * ctx.pxScale < kDragThreshold)
            return;
        moved_ = true;
        if (mode_ == Mode::Handle)
            dragHandle(ctx, p, info);
        else if (mode_ == Mode::Corner)
            corners_.drag(ctx, p - start_);
        else
        {
            if (info.mods.shift)
                (std::fabs(d.x) > std::fabs(d.y)) ? d.y = 0.0 : d.x = 0.0;
            else if (mode_ == Mode::Anchors)
                d = snap_.point(anchorStart_ + d) - anchorStart_; // the pressed anchor lines up with things
            moveLive(ctx, d);
        }
    }

    void pointerUp(ToolContext& ctx, Point, const PointerInfo&) override { end(ctx); }
    void cancel(ToolContext& ctx) override { end(ctx); }

    void overlay(ToolOverlay& out) const override
    {
        out.marquee = marquee_;
        out.snapMarks = snap_.marks();
    }
    unsigned previewRevision() const override { return rev_ + snap_.revision(); }

private:
    enum class Mode { None, Anchors, Shapes, Handle, Corner, Marquee };

    static bool onAnchor(const Shape& s, Point p, double tolerance)
    {
        return std::any_of(s.subpaths.begin(), s.subpaths.end(),
                           [&](const Path& path) { return hitAnchor(path, p, tolerance).has_value(); });
    }

    // A press on a segment selects its two end anchors, ready to be dragged.
    void pressSegment(ToolContext& ctx, const Shape& s, const SegmentHit& seg, bool shift)
    {
        const AnchorRef a{s.id, seg.subpath, seg.segment};
        const AnchorRef b{s.id, seg.subpath, (seg.segment + 1) % s.subpaths[seg.subpath].anchors.size()};
        const bool both = ctx.selection.hasAnchor(a) && ctx.selection.hasAnchor(b);
        if (shift && both)
        {
            ctx.selection.toggleAnchor(a);
            ctx.selection.toggleAnchor(b);
            return;
        }
        if (!shift && !both)
            ctx.selection.only(a.shape);
        ctx.selection.addAnchor(a);
        ctx.selection.addAnchor(b);
        mode_ = Mode::Anchors;
        anchorStart_ = s.subpaths[a.subpath].anchors[a.index].pos;
        snap_.begin(ctx, anchorShapes(ctx));
        ctx.drawing.beginEdit(anchorShapes(ctx));
    }

    static std::vector<NodeId> anchorShapes(ToolContext& ctx)
    {
        std::set<NodeId> ids;
        for (const AnchorRef& a : ctx.selection.anchors())
            ids.insert(a.shape);
        return {ids.begin(), ids.end()};
    }

    void moveLive(ToolContext& ctx, Point d)
    {
        std::map<NodeId, std::map<std::size_t, std::set<std::size_t>>> byShape; // shape, path, anchors
        if (mode_ == Mode::Anchors)
            for (const AnchorRef& a : ctx.selection.anchors())
                byShape[a.shape][a.subpath].insert(a.index);
        for (NodeId id : ctx.selection.ids())
            if (const Shape* before = ctx.drawing.editStart(id))
            {
                Shape s = *before;
                if (mode_ == Mode::Shapes)
                    transformShape(s, Affine::translation(d)); // s is a copy of *before
                else
                    for (const auto& [sp, anchors] : byShape[id])
                        if (sp < s.subpaths.size())
                        {
                            s.subpaths[sp] = anchorops::moveAnchors(before->subpaths[sp], anchors, d);
                            s.live.reset();
                        }
                ctx.drawing.editShape(s);
            }
    }

    void dragHandle(ToolContext& ctx, Point p, const PointerInfo& info)
    {
        const Shape* before = ctx.drawing.editStart(handle_.anchor.shape);
        const AnchorRef ref = handle_.anchor;
        if (!before || ref.subpath >= before->subpaths.size() || ref.index >= before->subpaths[ref.subpath].anchors.size())
            return;
        Shape s = *before;
        const Anchor& a = before->subpaths[ref.subpath].anchors[ref.index];
        Point offset = p - a.pos;
        if (info.mods.shift)
            offset = shape::constrainLine(Point{}, offset);
        s.subpaths[ref.subpath].anchors[ref.index] = anchorops::withHandle(a, handle_.side, offset, info.mods.alt);
        ctx.drawing.editShape(s);
    }

    // The anchors inside the marquee, added to what was selected before it began.
    void selectInside(ToolContext& ctx)
    {
        if (!marquee_)
            return;
        const Bounds marquee = *marquee_;
        ctx.selection.set(initialShapes_);
        for (const AnchorRef& a : initialAnchors_)
            ctx.selection.addAnchor(a);
        for (const Shape& s : ctx.drawing.shapes())
            if (ctx.pickable(s.id))
                for (std::size_t sp = 0; sp < s.subpaths.size(); ++sp)
                    for (std::size_t i = 0; i < s.subpaths[sp].anchors.size(); ++i)
                        if (marquee.contains(s.subpaths[sp].anchors[i].pos))
                            ctx.selection.addAnchor(AnchorRef{s.id, sp, i});
    }

    void end(ToolContext& ctx)
    {
        snap_.end();
        ctx.drawing.commitEdit();
        if (marquee_)
        {
            marquee_.reset();
            ++rev_;
        }
        mode_ = Mode::None;
    }

    SnapSession snap_;
    Point anchorStart_; // where the pressed anchor was
    Mode mode_ = Mode::None;
    Point start_;
    bool moved_ = false;
    HandleHit handle_;
    CornerDrag corners_;
    std::vector<NodeId> initialShapes_;
    std::vector<AnchorRef> initialAnchors_;
    std::optional<Bounds> marquee_;
    unsigned rev_ = 0;
};
