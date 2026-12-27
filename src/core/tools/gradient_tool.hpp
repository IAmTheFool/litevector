#pragma once
#include <cmath>
#include <optional>
#include <vector>
#include "core/document/shape_transform.hpp"
#include "core/tools/tool.hpp"

// Places the gradient of the selected shapes. Drag from either end of the line to
// move that end, or anywhere else to draw a new line (a shape painted with one
// color gets a linear gradient). Shift holds the line to 45 degree steps. With
// nothing selected a press selects the shape under it first. A drag is one undo
// step, on the fill or the stroke, whichever square is in front.
class GradientTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (info.button != PointerButton::Left)
            return;
        if (ctx.selection.empty())
        {
            const auto id = ctx.hit(p);
            if (!id)
                return;
            ctx.selection.set({ctx.unitOf(*id)});
        }
        press_ = p;
        drag_ = Drag::Line;
        originals_.clear();
        for (NodeId id : ctx.selection.shapeIds(ctx.drawing.document()))
            if (const Shape* s = ctx.drawing.find(id))
                originals_.push_back(*s);
        // The handles are those of the first shape with a gradient (as drawn).
        for (const Shape& s : originals_)
        {
            const auto& paint = ctx.strokeTarget ? s.style.stroke : s.style.fill;
            const Gradient* g = paint ? paint->gradient() : nullptr;
            if (!g)
                continue;
            const double reach = ctx.docDistance(kHitTolerance);
            if (distance(p, g->end) <= reach)
                drag_ = Drag::End, fixed_ = g->start;
            else if (distance(p, g->start) <= reach)
                drag_ = Drag::Start, fixed_ = g->end;
            break;
        }
        if (drag_ == Drag::Line)
            fixed_ = p;
        moved_ = false;
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (drag_ == Drag::None)
            return;
        if (!moved_)
        {
            if (distance(press_, p) < ctx.docDistance(kDragThreshold))
                return;
            moved_ = true;
            ctx.drawing.beginEdit(ctx.selection.shapeIds(ctx.drawing.document()));
        }
        if (info.mods.shift)
        {
            constexpr double kStep = 0.78539816339744831; // 45 degrees
            const Point d = p - fixed_;
            const double angle = std::round(std::atan2(d.y, d.x) / kStep) * kStep, length = distance(fixed_, p);
            p = {fixed_.x + std::cos(angle) * length, fixed_.y + std::sin(angle) * length};
        }
        for (const Shape& before : originals_)
        {
            Shape s = before;
            auto& paint = ctx.strokeTarget ? s.style.stroke : s.style.fill;
            if (!paint)
                continue; // "none" stays none
            if (!paint->gradient())
            {
                const Rgba8 from = *paint->solid();
                const bool white = from.r == 255 && from.g == 255 && from.b == 255;
                Gradient made;
                made.stops = {{0.0f, from}, {1.0f, white ? Rgba8{0, 0, 0, 255} : Rgba8{255, 255, 255, 255}}};
                paint = Paint{made};
            }
            fitGradients(s);
            Gradient& g = *paint->gradient();
            if (drag_ == Drag::Line)
                g.start = fixed_, g.end = p;
            else if (drag_ == Drag::End)
                g.end = p;
            else
                g.start = p;
            ctx.drawing.editShape(s);
        }
    }

    void pointerUp(ToolContext& ctx, Point, const PointerInfo&) override
    {
        if (moved_)
            ctx.drawing.commitEdit();
        reset();
    }

    void cancel(ToolContext& ctx) override
    {
        if (moved_)
            ctx.drawing.cancelEdit();
        reset();
    }

private:
    enum class Drag
    {
        None,
        Start,
        End,
        Line,
    };
    void reset()
    {
        drag_ = Drag::None;
        moved_ = false;
        originals_.clear();
    }

    Drag drag_ = Drag::None;
    bool moved_ = false;
    Point press_, fixed_; // where the press was; the end that stays
    std::vector<Shape> originals_;
};
