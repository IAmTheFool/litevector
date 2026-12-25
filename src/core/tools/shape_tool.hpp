#pragma once
#include <optional>
#include "core/document/live_shape.hpp"
#include "core/geometry/shape_geometry.hpp"
#include "core/tools/snap_session.hpp"
#include "core/tools/tool.hpp"

// Base of the rectangle, ellipse, line, polygon and star tools. While the pointer
// is down it keeps a live preview (a Shape the canvas draws on top of the
// picture); the document is not touched until release, when the shape becomes ONE
// undo step and is selected.
//
//   Shift  constrain (45-degree lines, squares, circles, upright polygons)
//   Alt    draw from the center
//
// The modifiers are read from every event, so the shape follows them while
// dragging, and the release event's modifiers decide the final shape. The style
// and the tool options are read at press time.
class ShapeTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        snap_.begin(ctx);
        start_ = snap_.point(docPos);
        active_ = ctx.insertParent() != 0; // a hidden or locked place takes no new shapes
        style_ = styleFor(ctx.style);
        options_ = ctx.options;
        preview_.reset();
    }

    void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (!active_)
            return;
        const bool had = preview_.has_value();
        preview_ = make(start_, snap_.point(docPos), info.mods, ctx.docDistance(kShapeMinDrag));
        if (had || preview_)
            ++rev_;
    }

    void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (!active_)
            return;
        std::optional<Made> made = make(start_, snap_.point(docPos), info.mods, ctx.docDistance(kShapeMinDrag));
        const ShapeStyle style = style_;
        reset();
        if (!made)
            return;
        Shape s;
        s.subpaths = {std::move(made->path)};
        s.live = made->live;
        s.style = style;
        const NodeId parent = ctx.insertParent();
        if (parent != 0) // 0: the place for new shapes is hidden or locked
            ctx.selection.only(ctx.drawing.addShape(std::move(s), parent));
    }

    // The gesture is abandoned: nothing is added to the document.
    void cancel(ToolContext&) override { reset(); }

    void overlay(ToolOverlay& out) const override
    {
        if (active_ && preview_)
        {
            Shape s;
            s.subpaths = {preview_->path};
            s.style = style_;
            out.shape = std::move(s);
        }
        if (active_)
            out.snapMarks = snap_.marks();
    }
    unsigned previewRevision() const override { return rev_ + snap_.revision(); }

protected:
    // What a drag from `start` to `end` with these modifiers makes: the outline, and
    // what it was drawn as (for a rectangle, polygon or star, so that the options
    // can change later). Nothing when the shape is too small to keep (`minDist`,
    // document units).
    struct Made
    {
        Path path;
        std::optional<LiveShape> live;
    };
    virtual std::optional<Made> make(Point start, Point end, const PointerMods& mods, double minDist) const = 0;

    ToolOptions options_; // the settings as they were at press time (sides, points, corner radius)

    // The style a new shape of this tool gets, from the current style.
    virtual ShapeStyle styleFor(const ShapeStyle& current) const { return current; }

private:
    void reset()
    {
        const bool had = preview_.has_value();
        preview_.reset();
        active_ = false;
        snap_.end();
        if (had)
            ++rev_;
    }

    SnapSession snap_;
    Point start_;
    bool active_ = false;
    std::optional<Made> preview_;
    ShapeStyle style_;
    unsigned rev_ = 0;
};
