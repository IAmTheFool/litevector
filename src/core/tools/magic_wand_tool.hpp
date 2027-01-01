#pragma once
#include <vector>
#include "core/document/clip.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/ops/style_match.hpp"
#include "core/tools/tool.hpp"

// Selects everything that looks like the shape clicked (see stylematch; the
// options bar says what is compared and how closely).
//
//   click a shape        selects it and every shape like it
//   Shift+click          adds them to the selection
//   Alt+click            takes them out of the selection
//   click empty space    deselects (not with Shift or Alt)
//
// It selects shapes, also ones inside groups. Hidden and locked shapes, clip
// masks (their paint is not drawn) and shapes outside an isolation root are left.
class MagicWandTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        const bool add = info.mods.shift, take = info.mods.alt;
        const auto hit = ctx.hit(p);
        const Shape* ref = hit ? ctx.drawing.find(*hit) : nullptr;
        if (!ref)
        {
            if (!add && !take)
                ctx.selection.clear();
            return;
        }
        std::vector<NodeId> like{ref->id};
        for (const Shape& s : ctx.drawing.shapes())
            if (s.id != ref->id && ctx.pickable(s.id) && !isClipMask(ctx.drawing.document(), s.id) &&
                stylematch::similar(ref->style, s.style, ctx.options))
                like.push_back(s.id);
        if (!add && !take)
        {
            ctx.selection.set(like);
            return;
        }
        selops::expandToShapes(ctx.drawing, ctx.selection);
        for (const NodeId id : like)
            if (take)
                ctx.selection.remove(id);
            else
                ctx.selection.add(id);
    }

    void pointerMove(ToolContext&, Point, const PointerInfo&) override {}
    void pointerUp(ToolContext&, Point, const PointerInfo&) override {}
    void cancel(ToolContext&) override {}
};
