#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/boolean/boolean.hpp"

// What the Shape Builder tool works with: the separate areas that the selected
// shapes cut each other into, and what happens to the shapes when some of those
// areas are merged or removed.
namespace shapebuilder
{
// One area: an outline and its holes.
struct Region
{
    std::vector<Path> paths;
    NodeId top = 0; // the topmost shape covering it, whose look a merge takes
    Bounds box;
};

inline constexpr std::size_t kMaxRegions = 600; // more would make every step slow

namespace detail
{
inline std::vector<Point> sampled(const Path& p)
{
    std::vector<Point> out;
    for (std::size_t i = 0; i < p.segmentCount(); ++i)
    {
        const Cubic c = p.segment(i);
        for (int k = 0; k < 8; ++k)
            out.push_back(c.at(k / 8.0));
    }
    return out;
}

inline double areaOf(const std::vector<Point>& p)
{
    double twice = 0;
    for (std::size_t i = 1; i + 1 < p.size(); ++i)
    {
        const Point a = p[i] - p[0], b = p[i + 1] - p[0];
        twice += a.x * b.y - a.y * b.x;
    }
    return std::fabs(twice) / 2;
}

// Without the loops too thin to see: rounding leaves them where edges that were
// once the same curve are subtracted from each other.
inline std::vector<Path> solid(std::vector<Path> paths)
{
    std::erase_if(paths,
                  [](const Path& path)
                  {
                      const std::vector<Point> p = sampled(path);
                      double around = 0;
                      for (std::size_t i = 0; i < p.size(); ++i)
                          around += distance(p[i], p[(i + 1) % p.size()]);
                      return areaOf(p) <= 0.005 * around;
                  });
    return paths;
}

inline std::optional<std::vector<Path>> apply(const BooleanOperand& a, const BooleanOperand& b, BooleanOp op)
{
    std::optional<std::vector<Path>> out = boolean::compute(a, b, op);
    if (out)
        out = solid(std::move(*out));
    return out;
}

inline Bounds boxOf(const std::vector<Path>& paths)
{
    std::optional<Bounds> box;
    for (const Path& p : paths)
        box = unitedBounds(box, pathBounds(p));
    return box.value_or(Bounds{});
}

// Splits a result into its separate areas: each outline with the holes directly
// in it. Loops never cross, so how deep a loop lies says which it is.
inline void addRegions(std::vector<Region>& out, const std::vector<Path>& paths, NodeId top)
{
    const std::size_t n = paths.size();
    std::vector<std::vector<std::size_t>> around(n); // the loops that enclose each
    for (std::size_t i = 0; i < n; ++i)
    {
        const Point probe = paths[i].segment(0).at(0.5);
        for (std::size_t j = 0; j < n; ++j)
            if (i != j && pathsContain({paths[j]}, ShapeFillRule::NonZero, probe))
                around[i].push_back(j);
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        if (around[i].size() % 2 != 0)
            continue;
        Region region{{paths[i]}, top, {}};
        for (std::size_t j = 0; j < n; ++j)
            if (around[j].size() == around[i].size() + 1 &&
                std::find(around[j].begin(), around[j].end(), i) != around[j].end())
                region.paths.push_back(paths[j]);
        region.box = boxOf(region.paths);
        out.push_back(std::move(region));
    }
}
} // namespace detail

// The shapes the tool works on: the selected ones that have an inside, bottom to
// top. Open paths and clipping masks are left alone.
inline std::vector<NodeId> sources(const Drawing& d, const Selection& sel)
{
    std::vector<NodeId> ids = structure::editableShapes(d.document(), sel.shapeIds(d.document()));
    std::erase_if(ids,
                  [&](NodeId id)
                  {
                      const Shape& s = *d.find(id);
                      return s.clipping || std::any_of(s.subpaths.begin(), s.subpaths.end(),
                                                       [](const Path& p) { return !p.closed; });
                  });
    return ids;
}

// The areas of the shapes. Nothing when they cannot be worked out.
inline std::optional<std::vector<Region>> regionsOf(const Drawing& d, const std::vector<NodeId>& ids)
{
    std::vector<Region> regions;
    BooleanOperand covered;
    for (const NodeId id : ids)
    {
        const Shape& s = *d.find(id);
        const BooleanOperand shape{livecorner::rounded(s.subpaths), s.fillRule};
        const Bounds box = detail::boxOf(livecorner::rounded(s.subpaths));
        std::vector<Region> next;
        for (Region& r : regions)
        {
            if (!r.box.intersects(box))
            {
                next.push_back(std::move(r));
                continue;
            }
            const auto in = detail::apply({r.paths}, shape, BooleanOp::Intersect);
            const auto out = detail::apply({r.paths}, shape, BooleanOp::Subtract);
            if (!in || !out)
                return std::nullopt;
            if (in->empty())
                next.push_back(std::move(r));
            else
            {
                detail::addRegions(next, *in, id);
                detail::addRegions(next, *out, r.top);
            }
        }
        const auto fresh = detail::apply(shape, covered, BooleanOp::Subtract);
        auto grown = boolean::compute(covered, shape, BooleanOp::Unite);
        if (!fresh || !grown || next.size() > kMaxRegions)
            return std::nullopt;
        detail::addRegions(next, *fresh, id);
        covered = {std::move(*grown)};
        regions = std::move(next);
    }
    return regions;
}

// The area under a point.
inline std::optional<std::size_t> regionAt(const std::vector<Region>& regions, Point p)
{
    for (std::size_t i = 0; i < regions.size(); ++i)
        if (regions[i].box.contains(p) && pathsContain(regions[i].paths, ShapeFillRule::NonZero, p))
            return i;
    return std::nullopt;
}

// Merges the picked areas into one shape, or with `remove` takes them away; the
// shapes that covered them lose them either way. One undo step. `picked` is in
// the order the pointer met them, and the merged shape looks like the first.
// Afterwards the results are selected. False, with nothing changed, when it
// cannot be done.
inline bool applyRegions(Drawing& d, Selection& sel, const std::vector<NodeId>& ids, const std::vector<Region>& regions,
                         const std::vector<std::size_t>& picked, bool remove)
{
    if (picked.empty())
        return false;
    BooleanOperand parts;
    for (const std::size_t i : picked)
        parts.paths.insert(parts.paths.end(), regions[i].paths.begin(), regions[i].paths.end());
    const auto merged = detail::apply(parts, {}, BooleanOp::Unite);
    if (!merged || merged->empty())
        return false;
    const BooleanOperand area{*merged};
    const Bounds box = detail::boxOf(*merged);

    std::vector<Shape> changed;
    std::vector<NodeId> emptied, keep;
    NodeId topmost = 0;
    for (const NodeId id : ids)
    {
        const Shape& s = *d.find(id);
        const BooleanOperand shape{livecorner::rounded(s.subpaths), s.fillRule};
        std::optional<std::vector<Path>> shared;
        if (detail::boxOf(livecorner::rounded(s.subpaths)).intersects(box))
        {
            shared = detail::apply(shape, area, BooleanOp::Intersect);
            if (!shared)
                return false;
        }
        if (!shared || shared->empty()) // it covers none of the picked areas
        {
            keep.push_back(id);
            continue;
        }
        topmost = id;
        auto rest = detail::apply(shape, area, BooleanOp::Subtract);
        if (!rest)
            return false;
        if (rest->empty())
        {
            emptied.push_back(id);
            continue;
        }
        Shape after = s;
        after.subpaths = std::move(*rest);
        after.fillRule = ShapeFillRule::NonZero;
        after.live.reset();
        changed.push_back(std::move(after));
        keep.push_back(id);
    }
    if (topmost == 0)
        return false;

    Shape whole = *d.find(regions[picked.front()].top);
    whole.subpaths = *merged;
    whole.fillRule = ShapeFillRule::NonZero;
    whole.live.reset();
    if (!remove && emptied.empty())
    {
        const std::vector<NodeId> made = d.insertBeside(changed, {Placed{topmost, true, std::move(whole)}});
        keep.insert(keep.end(), made.begin(), made.end());
    }
    else
    {
        if (!remove)
        {
            // A shape with nothing left becomes the merged one. It does not
            // overlap what is left of the others, so its place in the order
            // makes no difference to the picture.
            whole.id = emptied.back();
            emptied.pop_back();
            keep.push_back(whole.id);
            changed.push_back(std::move(whole));
        }
        d.modifyAndRemove(changed, emptied);
    }
    sel.set(keep);
    return true;
}
} // namespace shapebuilder
