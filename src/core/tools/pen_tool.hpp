#pragma once
#include <optional>
#include "core/geometry/shape_geometry.hpp"
#include "core/ops/path_ops.hpp"
#include "core/style/style_defaults.hpp"
#include "core/tools/snap_session.hpp"
#include "core/tools/tool.hpp"

// Draws a path one anchor at a time (the pen).
//
//   click              adds a corner anchor
//   click and drag     adds a smooth anchor; the drag pulls its handles out
//                      (Shift: in 45 degree steps)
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
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        const double tol = ctx.docDistance(kHitTolerance);
        if (path_.anchors.empty())
        {
            if (const auto end = endUnder(ctx, p, tol))
            {
                takeOver(ctx, *end);
                return;
            }
            if (ctx.insertParent() == 0)
                return; // a hidden or locked place takes no new shapes
            previewStyle_ = previewStyleFor(ctx.style);
            snap_.begin(ctx); // gathered once, for the whole path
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
                                                             : anchorops::withHandle(*reshaping_, HandleSide::Out, d, false);
            else if (length(d) * ctx.pxScale < kDragThreshold)
                a.in = a.out = Point{}, a.smooth = false;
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

    void hover(ToolContext&, Point p, const PointerInfo&) override
    {
        if (path_.anchors.empty())
            return;
        hover_ = snap_.point(p);
        ++rev_;
    }

    // Puts the path into the document (two anchors or more) and starts over.
    void finish(ToolContext& ctx) override
    {
        if (from_)
            finishContinued(ctx, *from_, into_);
        else if (into_)
            finishJoined(ctx, *into_);
        else
            addAsShape(ctx);
        path_ = Path{};
        from_.reset();
        into_.reset();
        dragging_ = false;
        snap_.end();
        ++rev_;
    }

    void overlay(ToolOverlay& out) const override
    {
        if (path_.anchors.empty())
            return;
        Path shown = path_;
        if (!dragging_ && !path_.closed)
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
    // An end of an open path as it was when the Pen took hold of it.
    struct Source
    {
        PathEnd end;
        Path path;
    };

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

    static bool unchanged(const ToolContext& ctx, const Source& s)
    {
        const Path* now = openPath(ctx.drawing, s.end);
        return now && *now == s.path && ctx.pickable(s.end.shape);
    }

    void addAsShape(ToolContext& ctx)
    {
        if (path_.anchors.size() < 2)
            return;
        Shape s;
        s.subpaths = {path_};
        s.style = ctx.style;
        if (const NodeId parent = ctx.insertParent(); parent != 0) // 0: hidden or locked place
            ctx.selection.only(ctx.drawing.addShape(std::move(s), parent));
    }

    void finishContinued(ToolContext& ctx, const Source& from, const std::optional<Source>& into)
    {
        const PathEnd end = from.end;
        if (!ctx.drawing.find(end.shape))
            return;
        if (!unchanged(ctx, from) || (into && !unchanged(ctx, *into)))
        {
            addAsShape(ctx);
            return;
        }
        Shape s = *ctx.drawing.find(end.shape);
        Path done = end.atEnd ? path_ : pathops::reversed(path_); // keeps its direction
        if (done == from.path)
            return; // nothing was added
        s.subpaths[end.subpath] = std::move(done);
        s.live.reset();
        std::vector<Shape> changed;
        std::vector<NodeId> gone;
        if (into) // the path joined to leaves its shape
        {
            const auto at = static_cast<std::ptrdiff_t>(into->end.subpath);
            if (into->end.shape == s.id)
                s.subpaths.erase(s.subpaths.begin() + at);
            else
            {
                Shape other = *ctx.drawing.find(into->end.shape);
                other.subpaths.erase(other.subpaths.begin() + at);
                other.live.reset();
                if (other.subpaths.empty())
                    gone.push_back(other.id);
                else
                    changed.push_back(std::move(other));
            }
        }
        changed.push_back(std::move(s));
        ctx.drawing.modifyAndRemove(changed, gone);
        ctx.selection.only(end.shape);
    }

    // A new path that ends on another one becomes part of that one's shape.
    void finishJoined(ToolContext& ctx, const Source& into)
    {
        if (!unchanged(ctx, into))
        {
            addAsShape(ctx);
            return;
        }
        Shape s = *ctx.drawing.find(into.end.shape);
        s.subpaths[into.end.subpath] = into.end.atEnd ? pathops::reversed(path_) : path_;
        s.live.reset();
        ctx.drawing.replaceShapes({s});
        ctx.selection.only(s.id);
    }

    SnapSession snap_;
    Path path_;
    std::optional<Source> from_, into_; // the path being continued, and the one joined to
    std::optional<Anchor> reshaping_;   // the taken-over end while it is dragged
    bool dragging_ = false;
    Point down_, hover_;
    ShapeStyle previewStyle_;
    unsigned rev_ = 0;
};
