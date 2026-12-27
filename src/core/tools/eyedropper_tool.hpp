#pragma once
#include "core/tools/tool.hpp"

// Click a shape to take its look: fill, stroke, width, cap, join, miter limit,
// dashes and opacity go to the selected shapes and to the next new one. Shift
// takes only the paint of the front square. The selection does not change, and a
// click on nothing does nothing.
class EyedropperTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (info.button != PointerButton::Left || !ctx.adoptStyle)
            return;
        if (const auto id = ctx.hit(p))
            if (const Shape* s = ctx.drawing.find(*id))
            {
                const ShapeStyle picked = s->style; // a copy: applying it changes the shapes
                ctx.adoptStyle(picked, info.mods.shift);
            }
    }
    void pointerMove(ToolContext&, Point, const PointerInfo&) override {}
    void pointerUp(ToolContext&, Point, const PointerInfo&) override {}
    void cancel(ToolContext&) override {}
};
