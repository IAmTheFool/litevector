#pragma once
// What "the box of an object" means, in one place, for the selection box, the
// Transform panel, Align and snapping.
//
//   geometry   the box of the paths
//   visible    the same, or with Preview Bounds the box of what is painted
//              (stroke included)
//
// A clip group is as large as its mask: what the mask cuts away does not count.

#include <algorithm>
#include <cmath>
#include <optional>
#include "core/document/clip.hpp"
#include "core/geometry/affine.hpp"
#include "core/geometry/stroke_outline.hpp"

struct ObjectBox
{
    Bounds visible;
    Bounds geometry;
};

inline std::optional<Bounds> shapeBounds(const Shape& s, bool preview)
{
    auto box = pathsBounds(outlinePaths(s).inExpression());
    if (!box || !preview || !s.style.stroke || s.clipping)
        return box;
    // The real outline, so miters, caps and dashes are measured, not guessed.
    const DrawnPaths drawn = drawnPaths(s);
    if (const auto outline = stroke::outline(drawn.get(), s.style))
        return unitedBounds(box, pathsBounds(*outline));
    return box->expanded(static_cast<double>(s.style.strokeWidth) / 2);
}

inline std::optional<ObjectBox> uniteBoxes(const std::optional<ObjectBox>& a, const std::optional<ObjectBox>& b)
{
    if (!a)
        return b;
    if (!b)
        return a;
    return ObjectBox{a->visible.united(b->visible), a->geometry.united(b->geometry)};
}

// The box of a shape or group, counting the shapes that can be edited.
inline std::optional<ObjectBox> objectBox(const Document& doc, NodeId id, bool preview)
{
    const Node* n = findNode(doc, id);
    if (!n)
        return std::nullopt;
    if (const Shape* s = std::get_if<Shape>(&n->content))
    {
        const auto geometry = pathsBounds(outlinePaths(*s).inExpression());
        const auto visible = shapeBounds(*s, preview);
        if (!geometry || !visible || !isEditable(doc, id))
            return std::nullopt;
        return ObjectBox{*visible, *geometry};
    }
    std::optional<ObjectBox> all;
    for (NodeId c : n->children)
        all = uniteBoxes(all, objectBox(doc, c, preview));
    if (const Shape* mask = clipMaskOf(doc, *n); all && mask && isVisible(doc, mask->id))
        if (const auto box = pathsBounds(outlinePaths(*mask).inExpression()))
            return ObjectBox{*box, *box}; // a mask's stroke is not drawn
    return all;
}

// `m` was worked out on the visible box. When strokes keep their width, scaling
// the paths by `m` would miss that box, so this gives the transform of the paths
// that lands the visible box where `m` puts it. Only for scales and moves.
inline Affine fitToVisible(const ObjectBox& box, const Affine& m, bool scaleStrokes)
{
    const Bounds& v = box.visible;
    const Bounds& g = box.geometry;
    if (scaleStrokes || v == g || m.b != 0 || m.c != 0)
        return m;
    // One axis: scale `a` and shift `e`.
    const auto fit = [](double a, double e, double v0, double v1, double g0, double g1)
    {
        double before = g0 - v0, after = v1 - g1; // what the stroke adds on each side
        if (a < 0)
            std::swap(before, after); // mirrored
        const double low = std::min(a * v0, a * v1) + e + before;
        const double high = std::max(a * v0, a * v1) + e - after;
        if (g1 - g0 <= 0) // a straight line has no size to scale on this axis
            return std::pair{1.0, (low + high) / 2 - g0};
        const double size = std::max(high - low, 0.001); // never thinner than this
        const double scale = std::copysign(size / (g1 - g0), a);
        return std::pair{scale, low - (scale > 0 ? scale * g0 : scale * g1)};
    };
    const auto [a, e] = fit(m.a, m.e, v.x0, v.x1, g.x0, g.x1);
    const auto [d, f] = fit(m.d, m.f, v.y0, v.y1, g.y0, g.y1);
    return Affine{a, 0, 0, d, e, f};
}
