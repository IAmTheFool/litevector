#pragma once
#include <cstddef>
#include <optional>
#include "core/document/hit_test.hpp"
#include "core/geometry/shape_geometry.hpp"
#include "core/ops/anchor_ops.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/tool.hpp"

// Adds, removes and converts anchors.
//
//   click a segment          adds an anchor there; the curve keeps its shape
//   click an anchor          removes it
//   Alt-click an anchor      turns a corner smooth and a smooth point back to a corner
//   drag from an anchor      pulls new handles out of it (Shift: 45 degree steps)
//   drag a handle            moves that handle alone, making the anchor a corner
//   click inside a shape     selects it, showing its anchors
//
// Anchors and handles are those of SELECTED shapes (only they are drawn). A
// segment can be clicked on a selected shape or on the shape under the pointer.
// Each use is one undo step.
class AnchorPointTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        mode_ = Mode::None;
        start_ = p;
        const double tol = ctx.docDistance(kHitTolerance);
        selops::expandToShapes(ctx.drawing, ctx.selection);

        if (const auto ref = hitSelectedAnchor(ctx.drawing, ctx.selection, p, tol))
        {
            ctx.selection.onlyAnchor(*ref);
            anchor_ = *ref;
            if (info.mods.alt)
                toggle(ctx);
            else
                mode_ = Mode::Press; // a click removes it, a drag converts it
            return;
        }
        if (const auto handle = hitHandle(ctx.drawing, ctx.selection, p, tol))
        {
            mode_ = Mode::Handle;
            anchor_ = handle->anchor;
            side_ = handle->side;
            return;
        }
        // The selected shapes first (their anchors are what is on screen).
        const auto& shapes = ctx.drawing.shapes();
        for (std::size_t i = shapes.size(); i-- > 0;)
            if (ctx.selection.has(shapes[i].id) && ctx.pickable(shapes[i].id) && addAnchor(ctx, shapes[i].id, p, tol))
                return;
        if (const auto hit = ctx.hit(p))
        {
            if (!addAnchor(ctx, *hit, p, tol))
                ctx.selection.only(*hit);
            return;
        }
        ctx.selection.clear();
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (mode_ == Mode::None)
            return;
        if ((mode_ == Mode::Press || mode_ == Mode::Handle) && length(p - start_) * ctx.pxScale < kDragThreshold)
            return;
        if (mode_ == Mode::Press || mode_ == Mode::Handle)
        {
            ctx.drawing.beginEdit({anchor_.shape});
            mode_ = mode_ == Mode::Press ? Mode::Pull : Mode::Turn;
        }
        const Shape* before = ctx.drawing.editStart(anchor_.shape);
        if (!before || !valid(*before))
            return;
        Shape s = *before;
        Anchor& a = s.subpaths[anchor_.subpath].anchors[anchor_.index];
        Point offset = p - a.pos;
        if (info.mods.shift)
            offset = shape::constrainLine(Point{}, offset);
        if (mode_ == Mode::Turn)
            a = anchorops::withHandle(a, side_, offset, true);
        else if (length(offset) * ctx.pxScale < kDragThreshold) // back on the anchor: a corner
            a.in = a.out = Point{}, a.smooth = false;
        else
            a.out = offset, a.in = -offset, a.smooth = true;
        s.live.reset(); // single anchors changed: no longer what it was drawn as
        ctx.drawing.editShape(s);
    }

    void pointerUp(ToolContext& ctx, Point, const PointerInfo&) override
    {
        if (mode_ == Mode::Press)
        {
            const Shape* s = ctx.drawing.find(anchor_.shape);
            if (s && valid(*s))
                selops::deleteAnchors(ctx.drawing, ctx.selection); // only this one is selected
        }
        cancel(ctx);
    }

    // Abandoned: a press that has not been released removes nothing.
    void cancel(ToolContext& ctx) override
    {
        ctx.drawing.commitEdit();
        mode_ = Mode::None;
    }

private:
    enum class Mode
    {
        None,
        Press,  // on an anchor, not moved yet
        Pull,   // pulling new handles out of it
        Handle, // on a handle, not moved yet
        Turn,   // dragging that handle
    };

    bool valid(const Shape& s) const
    {
        return anchor_.subpath < s.subpaths.size() && anchor_.index < s.subpaths[anchor_.subpath].anchors.size();
    }

    void toggle(ToolContext& ctx)
    {
        Shape s = *ctx.drawing.find(anchor_.shape);
        Path& path = s.subpaths[anchor_.subpath];
        Path next = anchorops::toggleSmooth(path, anchor_.index);
        if (next == path)
            return;
        path = std::move(next);
        s.live.reset();
        ctx.drawing.replaceShapes({s});
    }

    // Adds an anchor on the shape's segment nearest to `p`, if one is within `tol`.
    static bool addAnchor(ToolContext& ctx, NodeId id, Point p, double tol)
    {
        const Shape* found = ctx.drawing.find(id);
        if (!found)
            return false;
        for (const Path& path : found->subpaths)
            if (hitAnchor(path, p, tol))
                return false; // on an anchor: never a second one on top of it
        const auto at = nearestSegment(*found, p, tol);
        if (!at)
            return false;
        Shape s = *found;
        Path next = anchorops::insertAnchor(s.subpaths[at->subpath], at->segment, at->t);
        if (next == s.subpaths[at->subpath])
            return false; // at the very end of the segment
        s.subpaths[at->subpath] = std::move(next);
        s.live.reset();
        ctx.drawing.replaceShapes({s});
        if (!ctx.selection.has(id))
            ctx.selection.only(id);
        ctx.selection.onlyAnchor(AnchorRef{id, at->subpath, at->segment + 1});
        return true;
    }

    Mode mode_ = Mode::None;
    Point start_;
    AnchorRef anchor_;
    HandleSide side_ = HandleSide::Out;
};
