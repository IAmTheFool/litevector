#pragma once
#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/offset_paths.hpp"

// Object > Simplify and Offset Path, on the selected shapes. Each is one undo step.
namespace selops
{
struct SimplifyResult
{
    std::size_t before = 0, after = 0; // anchors
};

inline SimplifyResult simplify(Drawing& d, const Selection& sel, double tolerance)
{
    SimplifyResult result;
    std::vector<Shape> changed;
    for (NodeId id : structure::editableShapes(d.document(), sel.shapeIds(d.document())))
    {
        Shape s = *d.find(id);
        bool shorter = false;
        for (Path& path : s.subpaths)
        {
            const Path drawn = livecorner::rounded(path); // what is seen is what is simplified
            result.before += drawn.anchors.size();
            Path next = pathsimplify::simplify(drawn, tolerance);
            shorter = shorter || next.anchors.size() < drawn.anchors.size();
            path = std::move(next);
            result.after += path.anchors.size();
        }
        if (shorter)
        {
            s.live.reset();
            changed.push_back(std::move(s));
        }
    }
    if (!changed.empty())
        d.replaceShapes(changed);
    return result;
}

namespace detail
{
// The offset of one shape. For closed paths a positive distance grows the filled
// area: outlines move outwards and holes (a path inside another) shrink.
inline std::vector<Path> offsetPaths(const Shape& s, double amount)
{
    std::vector<Path> out;
    for (std::size_t i = 0; i < s.subpaths.size(); ++i)
        if (auto next = offsetOne(s.subpaths, i, amount, s.style.join, s.style.miterLimit))
            out.push_back(std::move(*next));
    return out;
}
} // namespace detail

// Adds the offset of each selected shape, with its look, and selects the new ones.
// Outwards (positive) they go just under the original, so they read as a border;
// inwards just over it. Returns how many were made.
inline std::size_t offsetShapes(Drawing& d, Selection& sel, double amount)
{
    if (amount == 0)
        return 0;
    std::vector<Placed> added;
    for (NodeId id : structure::editableShapes(d.document(), sel.shapeIds(d.document())))
    {
        Shape s = *d.find(id);
        s.subpaths = livecorner::rounded(s.subpaths);
        s.subpaths = detail::offsetPaths(s, amount);
        s.live.reset();
        s.clipping = false; // the new outline is never a mask
        if (!s.subpaths.empty())
            added.push_back(Placed{id, amount < 0, std::move(s)});
    }
    if (added.empty())
        return 0;
    const std::vector<NodeId> made = d.insertBeside({}, std::move(added));
    sel.set(made);
    sel.clearAnchors();
    return made.size();
}
} // namespace selops
