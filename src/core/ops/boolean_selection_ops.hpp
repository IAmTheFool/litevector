#pragma once
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/boolean/boolean.hpp"

// Unite, Subtract, Intersect and Exclude on the selection: several shapes become
// one. A group counts for its shapes.
namespace selops
{
enum class CombineOutcome : std::uint8_t
{
    Done,
    TooFew,       // fewer than two shapes
    OpenPath,     // only closed paths have an inside
    ClippingMask, // taking it away would change what its group shows
    Nothing,      // the result is empty
    Failed,       // the engine could not do it
};

namespace detail
{
// Combines the operands two by two, then the results, until one is left. That
// keeps the inputs of each step small, where adding one shape at a time would
// drag an ever larger result along.
inline std::optional<BooleanOperand> fold(std::vector<BooleanOperand> items, BooleanOp op)
{
    while (items.size() > 1)
    {
        std::vector<BooleanOperand> next;
        for (std::size_t i = 0; i + 1 < items.size(); i += 2)
        {
            std::optional<std::vector<Path>> paths = boolean::compute(items[i], items[i + 1], op);
            if (!paths)
                return std::nullopt;
            next.push_back({std::move(*paths)});
        }
        if (items.size() % 2 != 0)
            next.push_back(std::move(items.back()));
        items = std::move(next);
    }
    return std::move(items.front());
}
} // namespace detail

// Replaces the selected shapes by their combination, as one undo step, and
// selects it. Subtract takes everything above from the bottom shape, which keeps
// its look; the others take the look and place of the top shape. Anything but
// Done leaves the drawing as it was.
inline CombineOutcome combineShapes(Drawing& d, Selection& sel, BooleanOp op)
{
    std::vector<NodeId> ids = structure::editableShapes(d.document(), sel.ids());
    if (ids.size() < 2)
        return CombineOutcome::TooFew;
    std::vector<BooleanOperand> operands;
    for (const NodeId id : ids)
    {
        const Shape& s = *d.find(id);
        if (s.clipping)
            return CombineOutcome::ClippingMask;
        for (const Path& p : s.subpaths)
            if (!p.closed)
                return CombineOutcome::OpenPath;
        operands.push_back({livecorner::rounded(s.subpaths), s.fillRule});
    }

    std::optional<std::vector<Path>> result;
    if (op == BooleanOp::Subtract)
    {
        const std::optional<BooleanOperand> above =
            detail::fold({operands.begin() + 1, operands.end()}, BooleanOp::Unite);
        if (above)
            result = boolean::compute(operands.front(), *above, BooleanOp::Subtract);
    }
    else if (std::optional<BooleanOperand> all = detail::fold(std::move(operands), op))
        result = std::move(all->paths);
    if (!result)
        return CombineOutcome::Failed;
    if (result->empty())
        return CombineOutcome::Nothing;

    const NodeId kept = op == BooleanOp::Subtract ? ids.front() : ids.back();
    Shape after = *d.find(kept);
    after.subpaths = std::move(*result);
    after.fillRule = ShapeFillRule::NonZero; // holes run the other way round
    after.live.reset();
    std::erase(ids, kept);
    d.modifyAndRemove({after}, ids);
    sel.only(kept);
    return CombineOutcome::Done;
}
} // namespace selops
