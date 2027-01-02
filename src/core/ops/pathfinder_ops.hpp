#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>
#include "core/ops/boolean_selection_ops.hpp"
#include "core/ops/pathfinder_outline.hpp"
#include "core/ops/shape_builder_ops.hpp"

// Divide, Trim, Merge, Crop, Outline and Minus Back. The areas come from the
// boolean engine, through the same regions the Shape Builder uses; Outline cuts
// the segments with the engine's intersections.
enum class PathfinderOp : std::uint8_t
{
    Divide,    // every area its own shape, with the look of the topmost filled one
    Trim,      // each shape without what the filled shapes above hide; no strokes
    Merge,     // Trim, then areas of the same fill become one shape
    Crop,      // what lies inside the top shape, which goes; no strokes
    Outline,   // the outlines, cut where they cross, as 1 unit strokes
    MinusBack, // the top shape without everything behind it
};

namespace pathfinder
{
// `ids` are the shapes, bottom to top, in everything here.
namespace detail
{
inline BooleanOperand operandOf(const Shape& s) { return {livecorner::rounded(s.subpaths), s.fillRule}; }

inline Result divide(const Drawing& d, std::vector<NodeId> ids)
{
    // A region takes the look of the last shape here that covers it. With the
    // unfilled ones first, an unfilled shape never blanks out a filled one.
    std::stable_partition(ids.begin(), ids.end(), [&](NodeId id) { return !d.find(id)->style.fill; });
    const auto regions = shapebuilder::regionsOf(d, ids);
    if (!regions)
        return std::nullopt;
    std::vector<Shape> out;
    for (const shapebuilder::Region& r : *regions)
        out.push_back(piece(*d.find(r.top), r.paths));
    return out;
}

// What shows of each filled shape: it less the filled ones above. With `crop`,
// the top shape only bounds the others and hides nothing.
inline Result visible(const Drawing& d, std::vector<NodeId> ids, bool crop)
{
    std::optional<BooleanOperand> frame;
    if (crop)
    {
        frame = operandOf(*d.find(ids.back()));
        ids.pop_back();
    }
    std::vector<Shape> out;
    BooleanOperand above;
    for (auto it = ids.rbegin(); it != ids.rend(); ++it)
    {
        const Shape& s = *d.find(*it);
        if (!s.style.fill)
            continue; // without a stroke it would be invisible
        const BooleanOperand shape = operandOf(s);
        auto shown = shapebuilder::detail::apply(shape, above, BooleanOp::Subtract);
        auto grown = boolean::compute(above, shape, BooleanOp::Unite);
        if (!shown || !grown)
            return std::nullopt;
        above = {std::move(*grown)};
        if (frame && !shown->empty())
        {
            shown = shapebuilder::detail::apply({*shown}, *frame, BooleanOp::Intersect);
            if (!shown)
                return std::nullopt;
        }
        if (shown->empty())
            continue;
        Shape made = piece(s, std::move(*shown));
        made.style.stroke.reset();
        out.push_back(std::move(made));
    }
    std::reverse(out.begin(), out.end());
    return out;
}

inline Result merge(const Drawing& d, const std::vector<NodeId>& ids)
{
    const Result trimmed = visible(d, ids, false);
    if (!trimmed)
        return std::nullopt;
    // Pieces that look the same are united, then split into their separate areas.
    std::vector<std::pair<Shape, BooleanOperand>> looks;
    for (const Shape& s : *trimmed)
    {
        auto same = std::find_if(looks.begin(), looks.end(),
                                 [&](const auto& l) { return l.first.style == s.style; });
        if (same == looks.end())
        {
            looks.emplace_back(s, BooleanOperand{s.subpaths});
            continue;
        }
        auto joined = shapebuilder::detail::apply(same->second, {s.subpaths}, BooleanOp::Unite);
        if (!joined)
            return std::nullopt;
        same->second = {std::move(*joined)};
    }
    std::vector<Shape> out;
    for (const auto& [like, area] : looks)
    {
        std::vector<shapebuilder::Region> regions;
        shapebuilder::detail::addRegions(regions, area.paths, 0);
        for (shapebuilder::Region& r : regions)
            out.push_back(piece(like, std::move(r.paths)));
    }
    return out;
}
} // namespace detail
} // namespace pathfinder

namespace selops
{
// Runs one of the operations on the selected shapes as one undo step and selects
// what came out. Several results are put in a new group where the top shape was.
// Anything but Done leaves the drawing as it was.
inline CombineOutcome pathfind(Drawing& d, Selection& sel, PathfinderOp op)
{
    const std::vector<NodeId> ids = structure::editableShapes(d.document(), sel.ids());
    if (ids.size() < 2)
        return CombineOutcome::TooFew;
    for (const NodeId id : ids)
    {
        const Shape& s = *d.find(id);
        if (s.clipping)
            return CombineOutcome::ClippingMask;
        if (op != PathfinderOp::Outline &&
            std::any_of(s.subpaths.begin(), s.subpaths.end(), [](const Path& p) { return !p.closed; }))
            return CombineOutcome::OpenPath;
    }

    if (op == PathfinderOp::MinusBack)
    {
        const auto behind =
            detail::fold([&]
                         {
                             std::vector<BooleanOperand> items;
                             for (std::size_t i = 0; i + 1 < ids.size(); ++i)
                                 items.push_back(pathfinder::detail::operandOf(*d.find(ids[i])));
                             return items;
                         }(),
                         BooleanOp::Unite);
        if (!behind)
            return CombineOutcome::Failed;
        auto left = boolean::compute(pathfinder::detail::operandOf(*d.find(ids.back())), *behind, BooleanOp::Subtract);
        if (!left)
            return CombineOutcome::Failed;
        if (left->empty())
            return CombineOutcome::Nothing;
        Shape after = *d.find(ids.back());
        after.subpaths = std::move(*left);
        after.fillRule = ShapeFillRule::NonZero;
        after.live.reset();
        after.text.reset();
        const NodeId kept = ids.back();
        d.modifyAndRemove({after}, {ids.begin(), ids.end() - 1});
        sel.only(kept);
        return CombineOutcome::Done;
    }

    pathfinder::Result made;
    switch (op)
    {
    case PathfinderOp::Divide: made = pathfinder::detail::divide(d, ids); break;
    case PathfinderOp::Trim: made = pathfinder::detail::visible(d, ids, false); break;
    case PathfinderOp::Merge: made = pathfinder::detail::merge(d, ids); break;
    case PathfinderOp::Crop: made = pathfinder::detail::visible(d, ids, true); break;
    case PathfinderOp::Outline: made = pathfinder::detail::outline(d, ids); break;
    case PathfinderOp::MinusBack: break; // done above
    }
    if (!made)
        return CombineOutcome::Failed;
    if (made->empty())
        return CombineOutcome::Nothing;
    const NodeId result = d.replaceWithGroup(ids, std::move(*made));
    if (result == 0)
        return CombineOutcome::Failed;
    sel.only(result);
    return CombineOutcome::Done;
}
} // namespace selops
