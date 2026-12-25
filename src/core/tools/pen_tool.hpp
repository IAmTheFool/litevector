#pragma once
#include <optional>
#include "core/geometry/shape_geometry.hpp"
#include "core/style/style_defaults.hpp"
#include "core/tools/snap_session.hpp"
#include "core/tools/tool.hpp"

// Draws a path one anchor at a time (the pen).
//
//   click              adds a corner anchor
//   click and drag     adds a smooth anchor; the drag pulls its handles out
//                      (Shift: in 45 degree steps)
//   click the first anchor   closes the path and finishes it
//   Enter, or another tool   finishes an open path
//
// The path under construction lives in the tool, not in the document, and shows
// as a preview with a line to the pointer; when it is finished it becomes ONE
// shape (one undo step) and is selected. A path of a single anchor is dropped.
class PenTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        if (path_.anchors.empty() && ctx.insertParent() == 0)
            return; // a hidden or locked place takes no new shapes
        if (path_.anchors.empty())
        {
            previewStyle_ = previewStyleFor(ctx.style);
            snap_.begin(ctx); // gathered once, for the whole path
        }
        if (path_.anchors.size() >= 2 && distance(p, path_.anchors[0].pos) <= ctx.docDistance(kHitTolerance))
        {
            path_.closed = true;
            finish(ctx);
            return;
        }
        p = snap_.point(p);
        snap_.addPoint(p); // the next anchors line up with this one
        path_.anchors.push_back(Anchor{p, {}, {}, false});
        down_ = p;
        dragging_ = true;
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
            if (length(d) * ctx.pxScale < kDragThreshold)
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

    // Makes the path a shape (two anchors or more) and starts over.
    void finish(ToolContext& ctx) override
    {
        if (path_.anchors.size() >= 2)
        {
            Shape s;
            s.subpaths = {path_};
            s.style = ctx.style;
            if (const NodeId parent = ctx.insertParent(); parent != 0) // 0: hidden or locked place
                ctx.selection.only(ctx.drawing.addShape(std::move(s), parent));
        }
        path_ = Path{};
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
    // The path under construction is drawn as an outline: no fill until it is a shape.
    static ShapeStyle previewStyleFor(const ShapeStyle& current)
    {
        ShapeStyle s = current;
        s.fill.reset();
        if (!s.stroke)
            s.stroke = Rgba8{60, 160, 255, 255};
        s.opacity = 1.0;
        return s;
    }

    SnapSession snap_;
    Path path_;
    bool dragging_ = false;
    Point down_, hover_;
    ShapeStyle previewStyle_;
    unsigned rev_ = 0;
};
