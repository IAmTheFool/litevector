#pragma once
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/path_geometry.hpp"
#include "core/ops/cut_ops.hpp"

// Puts a painted area into the drawing, merged with the paint it touches.
namespace selops
{
namespace detail
{
// Whether paint of this look can flow into the shape.
inline bool sameBlob(const Shape& s, const ShapeStyle& look)
{
    return canCut(s) && allClosed(s) && !s.style.stroke && s.style.fill == look.fill && s.style.opacity == look.opacity &&
           s.style.blend == look.blend;
}
} // namespace detail

// `look` has a fill and no stroke. The shapes under `parent` are gone through
// from the top: each one of the same look that the paint touches joins it, and
// the first other shape it touches ends the search, so nothing changes its
// place in front of or behind other art. One undo step. The shape painted, or 0.
inline NodeId paintBlob(Drawing& d, std::vector<Path> area, const ShapeStyle& look, NodeId parent)
{
    if (area.empty() || parent == 0)
        return 0;
    std::vector<NodeId> merged;
    const auto& shapes = d.shapes();
    for (std::size_t i = shapes.size(); i-- > 0;)
    {
        const Shape& s = shapes[i];
        const Node* node = findNode(d.document(), s.id);
        if (!node || node->parent != parent || !isSelectable(d.document(), s.id, 0))
            continue;
        const auto mine = pathsBounds(area), theirs = pathsBounds(s.subpaths);
        if (!mine || !theirs || mine->x1 < theirs->x0 || theirs->x1 < mine->x0 || mine->y1 < theirs->y0 || theirs->y1 < mine->y0)
            continue;
        const BooleanOperand paint{area}, other = detail::operandOf(s);
        if (!detail::sameBlob(s, look))
        {
            if (detail::overlaps(paint, other))
                break;
            continue;
        }
        auto both = boolean::compute(paint, other, BooleanOp::Unite);
        // Touching: together they make fewer separate pieces than apart.
        if (both && cutting::islands(*both).size() < cutting::islands(area).size() + cutting::islands(other.paths).size())
        {
            area = std::move(*both);
            merged.push_back(s.id);
        }
    }
    Shape s;
    if (merged.empty())
    {
        s.subpaths = std::move(area);
        s.style = look;
        return d.addShape(std::move(s), parent);
    }
    s = *d.find(merged.front()); // the topmost keeps its place
    s.subpaths = std::move(area);
    s.fillRule = ShapeFillRule::NonZero;
    s.live.reset();
    merged.erase(merged.begin());
    return d.modifyAndRemove({s}, merged) ? s.id : 0;
}
} // namespace selops
