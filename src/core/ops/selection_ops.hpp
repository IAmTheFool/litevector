#pragma once
#include "core/document/object_bounds.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <map>
#include <set>
#include <vector>
#include "core/document/clip.hpp"
#include "core/document/drawing.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/scope.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/affine.hpp"
#include "core/ops/anchor_ops.hpp"

// Operations on the selection. Each one is a single undo step (or does nothing and
// records none), and leaves the selection pointing at what it should. A selected
// group is one thing for group, arrange, copy and delete, and its shapes are the
// shapes for move, style and align (Selection::shapeIds).
namespace selops
{
// The shapes the selection stands for that can be edited, bottom first.
inline std::vector<Shape> selectedShapes(const Drawing& d, const Selection& sel)
{
    std::vector<Shape> out;
    for (NodeId id : sel.shapeIds(d.document()))
        if (const Shape* s = d.find(id))
            out.push_back(*s);
    return out;
}

// The boxes of the selected things (see core/document/object_bounds.hpp), or
// nothing when none is selected.
inline std::optional<ObjectBox> selectionBox(const Drawing& d, const Selection& sel, bool preview = false)
{
    std::optional<ObjectBox> all;
    for (NodeId item : orderedItems(d.document(), sel.ids()))
        all = uniteBoxes(all, objectBox(d.document(), item, preview));
    return all;
}

inline std::optional<Bounds> selectionBounds(const Drawing& d, const Selection& sel, bool preview = false)
{
    const auto box = selectionBox(d, sel, preview);
    return box ? std::optional(box->visible) : std::nullopt;
}

// Selects everything that can be picked: what a click on each shape would select,
// so a group is selected whole. Inside an isolation root, only what is in it.
inline void selectAll(const Drawing& d, Selection& sel, NodeId isolationRoot = 0)
{
    std::vector<NodeId> ids;
    for (const Shape& s : d.shapes())
        if (isSelectable(d.document(), s.id, isolationRoot))
            if (const NodeId unit = selectionUnit(d.document(), s.id, isolationRoot))
                ids.push_back(unit);
    sel.set(ids);
}

// Replaces a selection that holds groups by their shapes (the Direct Selection tool
// works on shapes and anchors). Does nothing, and keeps the anchors, when the
// selection already holds only shapes.
inline void expandToShapes(const Drawing& d, Selection& sel)
{
    const bool onlyShapes = std::all_of(sel.nodes().begin(), sel.nodes().end(), [&](NodeId id) { return d.find(id) != nullptr; });
    if (!onlyShapes)
        sel.set(sel.shapeIds(d.document()));
}

// Removes the selected shapes, and the shapes of the selected groups.
inline void deleteShapes(Drawing& d, Selection& sel)
{
    d.removeShapes(sel.ids());
    sel.clear();
}

// Removes the selected anchors. A path left with fewer than two anchors goes too,
// and a shape left with no path goes with it.
inline void deleteAnchors(Drawing& d, Selection& sel)
{
    std::vector<NodeId> gone;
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
        next.live.reset();
        if (next.subpaths.empty())
            gone.push_back(s.id);
        else
            changed.push_back(std::move(next));
    }
    d.modifyAndRemove(changed, gone); // one step, even when both happen
    sel.prune(d.document());
    sel.clearAnchors();
}

// Applies `m` to every selected shape, as one step. False when nothing is selected.
inline bool transform(Drawing& d, const Selection& sel, const Affine& m, bool scaleStrokes = false)
{
    std::vector<Shape> changed = selectedShapes(d, sel);
    if (changed.empty())
        return false;
    for (Shape& s : changed)
        transformShape(s, m, scaleStrokes);
    d.replaceShapes(changed);
    return true;
}

// The mirror and the quarter turn about the middle of the selection's box.
inline std::optional<Affine> flipMatrix(const Drawing& d, const Selection& sel, bool horizontal)
{
    const auto b = selectionBounds(d, sel);
    if (!b)
        return std::nullopt;
    return Affine::scaling(b->center(), horizontal ? -1.0 : 1.0, horizontal ? 1.0 : -1.0);
}

inline std::optional<Affine> quarterTurnMatrix(const Drawing& d, const Selection& sel, bool clockwise)
{
    const auto b = selectionBounds(d, sel);
    if (!b)
        return std::nullopt;
    constexpr double kQuarter = std::numbers::pi / 2;
    return Affine::rotation(b->center(), clockwise ? kQuarter : -kQuarter);
}

inline bool flip(Drawing& d, const Selection& sel, bool horizontal)
{
    const auto m = flipMatrix(d, sel, horizontal);
    return m && transform(d, sel, *m);
}

// Turns the selection a quarter turn about the middle of its box.
inline bool rotate90(Drawing& d, const Selection& sel, bool clockwise)
{
    const auto m = quarterTurnMatrix(d, sel, clockwise);
    return m && transform(d, sel, *m);
}

inline void arrange(Drawing& d, const Selection& sel, ZMove move) { d.reorder(sel.ids(), move); }

// Joins the selected things (shapes and groups) into one new group (two or more are
// needed) and selects it. The new group goes just above the topmost of them.
// Returns its id, or 0 when nothing was done.
inline NodeId group(Drawing& d, Selection& sel)
{
    const NodeId id = d.group(sel.ids());
    if (id != 0)
        sel.only(id);
    return id;
}

// Groups the selection with its topmost object as the clipping mask and selects
// the group. 0 when the top object is a group, or fewer than two are selected.
inline NodeId makeClip(Drawing& d, Selection& sel)
{
    const NodeId id = d.group(sel.ids(), true);
    if (id != 0)
        sel.only(id);
    return id;
}

// Whether a selected group clips, or a selected shape is a mask.
inline bool canReleaseClip(const Drawing& d, const Selection& sel)
{
    for (NodeId id : sel.ids())
        if (const Node* n = findNode(d.document(), id); n && (clipMaskOf(d.document(), *n) || isClipMask(d.document(), id)))
            return true;
    return false;
}

// Dissolves the selected groups, one level, and selects what was in them. Returns
// whether any group was dissolved.
inline bool ungroup(Drawing& d, Selection& sel)
{
    std::vector<NodeId> released;
    for (NodeId id : orderedItems(d.document(), sel.ids()))
        if (const Node* n = findNode(d.document(), id); n && isGroup(n->content))
            released.insert(released.end(), n->children.begin(), n->children.end());
    if (!d.ungroup(sel.ids()))
        return false;
    sel.set(released);
    sel.prune(d.document()); // a locked member of the group stays out of the selection
    return true;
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
                s.live.reset();
                any = true;
            }
        if (any)
            changed.push_back(std::move(s));
    }
    d.replaceShapes(changed);
    return !changed.empty();
}
} // namespace selops
