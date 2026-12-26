#pragma once
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "core/ops/path_ops.hpp"
#include "core/ops/selection_ops.hpp"

// Joining open paths (Object > Join). Each call is one undo step.
//
//   two end anchors selected       those two ends are joined (the ends of one path: it closes)
//   two shapes with one open path  their nearest ends are joined
//   otherwise                      every selected open path is closed
//
// The joined path stays in the upper of the two shapes, which keeps its place and
// look; the other loses that path, and goes if it was its only one.
namespace selops
{
// Joins two different ends. False when they are the same end or no longer there.
inline bool joinEnds(Drawing& d, Selection& sel, PathEnd a, PathEnd b)
{
    const Path* pa = openPath(d, a);
    const Path* pb = openPath(d, b);
    if (!pa || !pb || a == b)
        return false;
    for (const Shape& s : d.shapes()) // bottom first: `a` ends up the upper one
    {
        if (s.id == a.shape && s.id != b.shape)
        {
            std::swap(a, b);
            std::swap(pa, pb);
            break;
        }
        if (s.id == b.shape)
            break;
    }
    Shape kept = *d.find(a.shape);
    kept.live.reset();
    std::vector<Shape> changed;
    std::vector<NodeId> gone;
    if (a.shape == b.shape && a.subpath == b.subpath)
        kept.subpaths[a.subpath] = pathops::close(*pa);
    else
    {
        const Path first = a.atEnd ? *pa : pathops::reversed(*pa);
        const Path second = b.atEnd ? pathops::reversed(*pb) : *pb;
        kept.subpaths[a.subpath] = pathops::join(first, second);
        if (a.shape == b.shape)
            kept.subpaths.erase(kept.subpaths.begin() + static_cast<std::ptrdiff_t>(b.subpath));
        else
        {
            Shape donor = *d.find(b.shape);
            donor.subpaths.erase(donor.subpaths.begin() + static_cast<std::ptrdiff_t>(b.subpath));
            donor.live.reset();
            if (donor.subpaths.empty())
                gone.push_back(donor.id);
            else
                changed.push_back(std::move(donor));
        }
    }
    changed.push_back(std::move(kept));
    d.modifyAndRemove(changed, gone);
    sel.only(a.shape);
    sel.clearAnchors();
    return true;
}

// The end of an open path that this anchor is, if it is one.
inline std::optional<PathEnd> endAt(const Drawing& d, const AnchorRef& a)
{
    PathEnd end{a.shape, a.subpath, false};
    const Path* path = openPath(d, end);
    if (!path || (a.index != 0 && a.index + 1 != path->anchors.size()))
        return std::nullopt;
    end.atEnd = a.index != 0;
    return end;
}

// `useAnchors`: the active tool shows anchors, so selected ones say what to join.
// With two or more selected they must be exactly two ends, or nothing happens.
inline bool join(Drawing& d, Selection& sel, bool useAnchors)
{
    if (useAnchors && sel.anchors().size() >= 2)
    {
        if (sel.anchors().size() != 2)
            return false;
        const auto a = endAt(d, *sel.anchors().begin()), b = endAt(d, *sel.anchors().rbegin());
        return a && b && joinEnds(d, sel, *a, *b);
    }
    std::vector<PathEnd> open; // the selected open paths
    for (NodeId id : sel.shapeIds(d.document()))
        if (const Shape* s = d.find(id))
            for (std::size_t i = 0; i < s->subpaths.size(); ++i)
                if (openPath(d, PathEnd{id, i, false}))
                    open.push_back(PathEnd{id, i, false});
    if (open.size() != 2 || open[0].shape == open[1].shape)
        return closePaths(d, sel);
    PathEnd bestA = open[0], bestB = open[1];
    double best = -1;
    for (bool atEndA : {true, false})
        for (bool atEndB : {false, true})
        {
            const PathEnd a{open[0].shape, open[0].subpath, atEndA}, b{open[1].shape, open[1].subpath, atEndB};
            const double gap = distance(endPoint(*openPath(d, a), a), endPoint(*openPath(d, b), b));
            if (best < 0 || gap < best)
                best = gap, bestA = a, bestB = b;
        }
    return joinEnds(d, sel, bestA, bestB);
}
} // namespace selops
