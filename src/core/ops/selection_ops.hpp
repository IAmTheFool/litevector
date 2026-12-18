#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <map>
#include <set>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/affine.hpp"
#include "core/ops/anchor_ops.hpp"

// Operations on the selected shapes. Each one is a single undo step (or does
// nothing and records none), and leaves the selection pointing at what it should.
namespace selops
{
// The selected shapes that are on the page, bottom first.
inline std::vector<Shape> selectedShapes(const Drawing& d, const Selection& sel)
{
    std::vector<Shape> out;
    for (const Shape& s : d.shapes())
        if (sel.has(s.id))
            out.push_back(s);
    return out;
}

// The box around the selected shapes' paths, or nothing when none is selected.
inline std::optional<Bounds> selectionBounds(const Drawing& d, const Selection& sel)
{
    std::optional<Bounds> all;
    for (const Shape& s : d.shapes())
        if (sel.has(s.id))
            all = unitedBounds(all, pathsBounds(s.subpaths));
    return all;
}

inline void selectAll(const Drawing& d, Selection& sel)
{
    std::vector<ShapeId> ids;
    for (const Shape& s : d.shapes())
        ids.push_back(s.id);
    sel.set(ids);
}

// Removes the selected shapes.
inline void deleteShapes(Drawing& d, Selection& sel)
{
    d.removeShapes(sel.ids());
    sel.clear();
}

// Removes the selected anchors. A path left with fewer than two anchors goes too,
// and a shape left with no path goes with it.
inline void deleteAnchors(Drawing& d, Selection& sel)
{
    std::vector<ShapeId> gone;
    std::vector<Shape> changed;
    for (const Shape& s : d.shapes())
    {
        std::map<std::size_t, std::set<std::size_t>> bySubpath;
        for (const AnchorRef& a : sel.anchors())
            if (a.shape == s.id && a.subpath < s.subpaths.size())
                bySubpath[a.subpath].insert(a.index);
        if (bySubpath.empty())
            continue;
        Shape next = s;
        std::vector<Path> kept;
        for (std::size_t i = 0; i < s.subpaths.size(); ++i)
        {
            const auto it = bySubpath.find(i);
            if (it == bySubpath.end())
            {
                kept.push_back(s.subpaths[i]);
                continue;
            }
            Path trimmed = anchorops::deleteAnchors(s.subpaths[i], it->second);
            if (trimmed.anchors.size() >= 2)
                kept.push_back(std::move(trimmed));
        }
        next.subpaths = std::move(kept);
        if (next.subpaths.empty())
            gone.push_back(s.id);
        else
            changed.push_back(std::move(next));
    }
    d.replaceShapes(changed);
    d.removeShapes(gone);
    sel.prune(d.page());
    sel.clearAnchors();
}

// Applies `m` to every selected shape, as one step. False when nothing is selected.
inline bool transform(Drawing& d, const Selection& sel, const Affine& m)
{
    std::vector<Shape> changed = selectedShapes(d, sel);
    if (changed.empty())
        return false;
    for (Shape& s : changed)
        s.subpaths = transformed(s.subpaths, m);
    d.replaceShapes(changed);
    return true;
}

inline bool flip(Drawing& d, const Selection& sel, bool horizontal)
{
    const auto b = selectionBounds(d, sel);
    return b && transform(d, sel, Affine::scaling(b->center(), horizontal ? -1.0 : 1.0, horizontal ? 1.0 : -1.0));
}

// Turns the selection a quarter turn about the middle of its box.
inline bool rotate90(Drawing& d, const Selection& sel, bool clockwise)
{
    const auto b = selectionBounds(d, sel);
    constexpr double kQuarter = std::numbers::pi / 2;
    return b && transform(d, sel, Affine::rotation(b->center(), clockwise ? kQuarter : -kQuarter));
}

inline void arrange(Drawing& d, const Selection& sel, ZMove move) { d.reorder(sel.ids(), move); }

// Joins the selected shapes into one group (two or more are needed). Returns
// whether it did. Shapes keep their place in the drawing order.
inline bool group(Drawing& d, const Selection& sel)
{
    if (sel.count() < 2)
        return false;
    const std::uint32_t g = d.newGroupId();
    std::vector<Shape> changed = selectedShapes(d, sel);
    for (Shape& s : changed)
        s.group = g;
    d.replaceShapes(changed);
    return true;
}

// Takes the selected shapes out of their groups. Returns whether any was in one.
inline bool ungroup(Drawing& d, const Selection& sel)
{
    std::vector<Shape> changed;
    for (Shape s : selectedShapes(d, sel))
        if (s.group != 0)
        {
            s.group = 0;
            changed.push_back(std::move(s));
        }
    d.replaceShapes(changed);
    return !changed.empty();
}

// Closes the selected open paths (Join). Returns whether any was open.
inline bool closePaths(Drawing& d, const Selection& sel)
{
    std::vector<Shape> changed;
    for (Shape s : selectedShapes(d, sel))
    {
        bool any = false;
        for (Path& path : s.subpaths)
            if (!path.closed && path.anchors.size() >= 2)
            {
                path.closed = true;
                any = true;
            }
        if (any)
            changed.push_back(std::move(s));
    }
    d.replaceShapes(changed);
    return !changed.empty();
}
} // namespace selops
