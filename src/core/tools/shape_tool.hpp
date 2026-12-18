#pragma once
#include <optional>
#include "core/geometry/shape_geometry.hpp"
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
// is read at press time.
class ShapeTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        start_ = docPos;
        active_ = true;
        style_ = styleFor(ctx.style);
        preview_.reset();
    }

    void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (!active_)
            return;
        const bool had = preview_.has_value();
        preview_ = make(start_, docPos, info.mods, ctx.docDistance(kShapeMinDrag));
        if (had || preview_)
            ++rev_;
    }

    void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (!active_)
            return;
        std::optional<Path> path = make(start_, docPos, info.mods, ctx.docDistance(kShapeMinDrag));
        const ShapeStyle style = style_;
        reset();
        if (!path)
            return;
        Shape s;
        s.subpaths = {std::move(*path)};
        s.style = style;
        ctx.selection.only(ctx.drawing.addShape(std::move(s)));
    }

    // The gesture is abandoned: nothing is added to the document.
    void cancel(ToolContext&) override { reset(); }

    void overlay(ToolOverlay& out) const override
    {
        if (active_ && preview_)
        {
            Shape s;
            s.subpaths = {*preview_};
            s.style = style_;
            out.shape = std::move(s);
        }
    }
    unsigned previewRevision() const override { return rev_; }

protected:
    // The outline for a drag from `start` to `end` with these modifiers, or
    // nothing when the shape is too small to keep (`minDist`, document units).
    virtual std::optional<Path> make(Point start, Point end, const PointerMods& mods, double minDist) const = 0;

    // The style a new shape of this tool gets, from the current style.
    virtual ShapeStyle styleFor(const ShapeStyle& current) const { return current; }

private:
    void reset()
    {
        const bool had = preview_.has_value();
        preview_.reset();
        active_ = false;
        if (had)
            ++rev_;
    }

    Point start_;
    bool active_ = false;
    std::optional<Path> preview_;
    ShapeStyle style_;
    unsigned rev_ = 0;
};
