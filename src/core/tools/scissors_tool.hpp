#pragma once
#include <cstddef>
#include <optional>
#include <vector>
#include "core/document/hit_test.hpp"
#include "core/ops/path_ops.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/tools/tool.hpp"

// Cuts a path where it is clicked, on an anchor or anywhere along a segment. A
// closed path opens there. An open one becomes two: the second piece is a new
// shape just above, with the same look (other paths of a compound shape stay with
// the first). A click on an end does nothing but select; a click inside a shape
// selects it. Each cut is one undo step.
class ScissorsTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        const double tol = ctx.docDistance(kHitTolerance);
        selops::expandToShapes(ctx.drawing, ctx.selection);
        const auto& shapes = ctx.drawing.shapes();
        for (std::size_t i = shapes.size(); i-- > 0;)
            if (ctx.selection.has(shapes[i].id) && ctx.pickable(shapes[i].id) && cut(ctx, shapes[i].id, p, tol))
                return;
        if (const auto hit = ctx.hit(p))
        {
            if (!cut(ctx, *hit, p, tol))
                ctx.selection.only(*hit);
            return;
        }
        ctx.selection.clear();
    }

    void pointerMove(ToolContext&, Point, const PointerInfo&) override {}
    void pointerUp(ToolContext&, Point, const PointerInfo&) override {}
    void cancel(ToolContext&) override {}

private:
    // Cuts this shape at `p`, if a path of it passes there.
    static bool cut(ToolContext& ctx, NodeId id, Point p, double tol)
    {
        const Shape* found = ctx.drawing.find(id);
        if (!found)
            return false;
        std::size_t sp = 0;
        std::vector<Path> pieces;
        bool onAnchor = false;
        for (std::size_t i = 0; i < found->subpaths.size() && !onAnchor; ++i)
            if (const auto index = hitAnchor(found->subpaths[i], p, tol))
            {
                onAnchor = true;
                sp = i;
                pieces = pathops::cutAtAnchor(found->subpaths[i], *index);
            }
        if (!onAnchor)
        {
            const auto at = nearestSegment(*found, p, tol);
            if (!at)
                return false;
            sp = at->subpath;
            const Path split = anchorops::insertAnchor(found->subpaths[sp], at->segment, at->t);
            if (split != found->subpaths[sp])
                pieces = pathops::cutAtAnchor(split, at->segment + 1);
        }
        if (pieces.empty())
            return false;

        Shape first = *found;
        first.live.reset();
        first.subpaths[sp] = pieces[0];
        NodeId cutShape = id;
        std::size_t cutPath = sp;
        if (pieces.size() == 1) // a closed path, now open
            ctx.drawing.replaceShapes({first});
        else
        {
            Shape second = first;
            second.subpaths = {pieces[1]};
            cutShape = ctx.drawing.insertBeside({first}, {Placed{id, true, std::move(second)}}).front();
            cutPath = 0;
        }
        ctx.selection.only(cutShape);
        ctx.selection.onlyAnchor(AnchorRef{cutShape, cutPath, 0});
        return true;
    }
};
