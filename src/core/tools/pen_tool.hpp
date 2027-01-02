#pragma once
#include <optional>
#include "core/geometry/shape_geometry.hpp"
#include "core/ops/path_ops.hpp"
#include "core/style/style_defaults.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/anchor_add.hpp"
#include "core/tools/pen_commit.hpp"
#include "core/tools/snap_session.hpp"
#include "core/tools/tool.hpp"

// Draws a path one anchor at a time (the pen).
//
//   click              adds a corner anchor
//   click and drag     adds a smooth anchor; the drag pulls its handles out
//                      (Shift: in 45 degree steps; Alt: only the outgoing one)
//   Alt on the last anchor   drops its outgoing handle, or drags a new one
//   click a selected path    before drawing: adds an anchor on a segment or
//                            deletes the anchor clicked (Shift: draw instead)
//   click the first anchor   closes the path and finishes it
//   start on an end of an open path   continues that path
//   click an end of another open path   joins the two and finishes
//   Enter, or another tool   finishes an open path
//
// The path under construction lives in the tool, not in the document, and shows
// as a preview with a line to the pointer; when it is finished it becomes ONE
// shape (one undo step) and is selected. A path of a single anchor is dropped.
// A continued or joined path goes back into the shape it came from, which keeps
// its look; if that shape was changed meanwhile the work becomes a new shape,
// and if it was deleted the work is dropped.
class PenTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        const double tol = ctx.docDistance(kHitTolerance);
        if (path_.anchors.empty())
        {
            if (const auto end = endUnder(ctx, p, tol))
            {
                takeOver(ctx, *end);
                return;
            }
            if (!info.mods.shift && editSelected(ctx, p, tol))
                return;
            if (ctx.insertParent() == 0)
                return; // a hidden or locked place takes no new shapes
            previewStyle_ = previewStyleFor(ctx.style);
            snap_.begin(ctx); // gathered once, for the whole path
        }
        closing_ = false;
        if (info.mods.alt && !path_.anchors.empty() && distance(p, path_.anchors.back().pos) <= tol)
        {
            Anchor& last = path_.anchors.back();
            last.out = Point{};
            last.smooth = false;
            reshaping_ = last;
            down_ = hover_ = last.pos;
            dragging_ = true;
            ++rev_;
            return;
        }
        if (path_.anchors.size() >= 2 && distance(p, path_.anchors[0].pos) <= tol)
        {
            path_.closed = true;
            finish(ctx);
            return;
        }
        const Point snapped = snap_.point(p); // reaches further than a click, so it can land on an end too
        if (!path_.anchors.empty())
        {
            auto end = endUnder(ctx, p, tol);
            if (!end)
                end = endUnder(ctx, snapped, pathops::kSamePoint);
            if (end)
            {
                joinTo(ctx, *end);
                return;
            }
        }
        p = snapped;
        snap_.addPoint(p); // the next anchors line up with this one
        path_.anchors.push_back(Anchor{p, {}, {}, false});
        down_ = p;
        dragging_ = true;
        reshaping_.reset();
        hover_ = p;
        ++rev_;
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        hover_ = p;
        if (dragging_ && !path_.anchors.empty())
        {
            Point d = p - down_;
            if (info.mods.shift)
                d = shape::constrainLine(Point{}, d);
            Anchor& a = path_.anchors.back();
            if (reshaping_) // the end taken over: only its outgoing handle
                a = length(d) * ctx.pxScale < kDragThreshold ? *reshaping_
                                                             : anchorops::withHandle(*reshaping_, HandleSide::Out, d, info.mods.alt);
            else if (length(d) * ctx.pxScale < kDragThreshold)
                a.in = a.out = Point{}, a.smooth = false;
            else if (info.mods.alt) // break: the incoming handle stays where it was
                a.out = d, a.smooth = false;
            else
                a.out = d, a.in = -d, a.smooth = true;
        }
        ++rev_;
    }

    void pointerUp(ToolContext&, Point, const PointerInfo&) override
    {
        dragging_ = false;
        ++rev_;
    }

    // The gesture is abandoned; the path so far stays.
    void cancel(ToolContext&) override { dragging_ = false; }

    void hover(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        if (path_.anchors.empty())
            return;
        closing_ = path_.anchors.size() >= 2 && distance(p, path_.anchors[0].pos) <= ctx.docDistance(kHitTolerance);
        hover_ = snap_.point(p);
        ++rev_;
    }

    // Puts the path into the document (two anchors or more) and starts over.
    void finish(ToolContext& ctx) override
    {
        if (from_)
            pencommit::finishContinued(ctx, path_, *from_, into_);
        else if (into_)
            pencommit::finishJoined(ctx, path_, *into_);
        else
            pencommit::addAsShape(ctx, path_);
        path_ = Path{};
        from_.reset();
        into_.reset();
        dragging_ = closing_ = false;
        snap_.end();
        ++rev_;
    }

    void overlay(ToolOverlay& out) const override
    {
        if (path_.anchors.empty())
            return;
        Path shown = path_;
        if (!dragging_ && closing_)
            shown.closed = true; // the segment that a click on the start would add
        else if (!dragging_ && !path_.closed)
            shown.anchors.push_back(Anchor{hover_, {}, {}, false}); // the line to the pointer
        Shape s;
        s.subpaths = {std::move(shown)};
        s.style = previewStyle_;
        out.shape = std::move(s);
        for (const Anchor& a : path_.anchors)
            out.anchors.push_back(a.pos);
        out.snapMarks = snap_.marks();
        const Anchor& last = path_.anchors.back();
        if (!isZero(last.out))
            out.handles.emplace_back(last.pos, last.pos + last.out);
        if (!isZero(last.in))
            out.handles.emplace_back(last.pos, last.pos + last.in);
    }
    unsigned previewRevision() const override { return rev_ + snap_.revision(); }

    // The path so far (for tests and the status line).
    const Path& path() const { return path_; }

private:
    using Source = pencommit::Source;

    // The end of a pickable open path under the point (selected shapes first),
    // other than the path being continued.
    std::optional<PathEnd> endUnder(ToolContext& ctx, Point p, double tol) const
    {
        const auto& shapes = ctx.drawing.shapes();
        for (const bool selected : {true, false})
            for (std::size_t i = shapes.size(); i-- > 0;)
            {
                const Shape& s = shapes[i];
                if (ctx.selection.has(s.id) != selected || !ctx.pickable(s.id))
                    continue;
                for (std::size_t sp = 0; sp < s.subpaths.size(); ++sp)
                    for (const bool atEnd : {true, false})
                    {
                        const PathEnd end{s.id, sp, atEnd};
                        const bool own = from_ && from_->end.shape == s.id && from_->end.subpath == sp;
                        const Path* path = own ? nullptr : openPath(ctx.drawing, end);
                        if (path && distance(endPoint(*path, end), p) <= tol)
                            return end;
                    }
            }
        return std::nullopt;
    }

    // A click on a selected path: deletes the anchor under it, or adds one.
    static bool editSelected(ToolContext& ctx, Point p, double tol)
    {
        selops::expandToShapes(ctx.drawing, ctx.selection);
        if (const auto ref = hitSelectedAnchor(ctx.drawing, ctx.selection, p, tol); ref && ctx.pickable(ref->shape))
        {
            ctx.selection.onlyAnchor(*ref);
            selops::deleteAnchors(ctx.drawing, ctx.selection);
            if (ctx.drawing.find(ref->shape))
                ctx.selection.only(ref->shape);
            return true;
        }
        const auto& shapes = ctx.drawing.shapes();
        for (std::size_t i = shapes.size(); i-- > 0;)
            if (ctx.selection.has(shapes[i].id) && ctx.pickable(shapes[i].id) && addAnchorAt(ctx, shapes[i].id, p, tol))
                return true;
        return false;
    }

    void takeOver(ToolContext& ctx, const PathEnd& end)
    {
        const Path& source = *openPath(ctx.drawing, end);
        from_ = Source{end, source};
        path_ = end.atEnd ? source : pathops::reversed(source); // drawing goes on from the last anchor
        previewStyle_ = previewStyleFor(ctx.drawing.find(end.shape)->style);
        ctx.selection.only(end.shape);
        snap_.begin(ctx);
        down_ = hover_ = path_.anchors.back().pos;
        reshaping_ = path_.anchors.back();
        dragging_ = true;
        ++rev_;
    }

    void joinTo(ToolContext& ctx, const PathEnd& end)
    {
        const Path& other = *openPath(ctx.drawing, end);
        into_ = Source{end, other};
        path_ = pathops::append(path_, end.atEnd ? pathops::reversed(other) : other);
        finish(ctx);
    }
    SnapSession snap_;
    Path path_;
    std::optional<Source> from_, into_; // the path being continued, and the one joined to
    std::optional<Anchor> reshaping_;   // the taken-over end while it is dragged
    bool dragging_ = false, closing_ = false;
    Point down_, hover_;
    ShapeStyle previewStyle_;
    unsigned rev_ = 0;
};
