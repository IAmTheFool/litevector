#pragma once
#include <algorithm>
#include <unordered_set>
#include <vector>
#include "core/document/object_bounds.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/scope.hpp"
#include "core/geometry/snap.hpp"

// The box of the part of a shape that shows through the masks above it.
inline std::optional<Bounds> clippedBounds(const Document& doc, const Shape& s, bool preview)
{
    auto box = shapeBounds(s, preview);
    const Node* n = findNode(doc, s.id);
    for (n = n ? findNode(doc, n->parent) : nullptr; box && n; n = findNode(doc, n->parent))
        if (const Shape* mask = clipMaskOf(doc, *n); mask && mask->id != s.id && isVisible(doc, mask->id))
            if (const auto m = pathsBounds(outlinePaths(*mask).inExpression()))
            {
                if (!box->intersects(*m))
                    return std::nullopt;
                box = Bounds{std::max(box->x0, m->x0), std::max(box->y0, m->y0),
                             std::min(box->x1, m->x1), std::min(box->y1, m->y1)};
            }
    return box;
}

// What there is to snap to in a document: the guides, the artboards' edges and
// centers, and the shown shapes (their box edges and centers, their anchors), except
// the ones in `exclude` (what is being moved).
inline constexpr std::size_t kMaxSnapPoints = 20000; // a huge drawing snaps to part of its anchors
inline constexpr std::size_t kNoArtboard = static_cast<std::size_t>(-1);

inline SnapTargets gatherSnapTargets(const Document& doc, const std::vector<NodeId>& exclude, const SnapSettings& settings,
                                     std::size_t skipArtboard = kNoArtboard)
{
    SnapTargets t;
    t.grid = settings.grid;
    if (settings.guides)
        for (const Guide& g : doc.guides)
            (g.vertical ? t.xs : t.ys).push_back(g.pos);
    for (std::size_t i = 0; i < doc.artboards.size(); ++i)
    {
        if (i == skipArtboard)
            continue;
        const Artboard& a = doc.artboards[i];
        for (double x : {static_cast<double>(a.x), a.x + a.width / 2.0, static_cast<double>(a.x + a.width)})
            t.xs.push_back(x);
        for (double y : {static_cast<double>(a.y), a.y + a.height / 2.0, static_cast<double>(a.y + a.height)})
            t.ys.push_back(y);
    }
    const std::unordered_set<NodeId> skip(exclude.begin(), exclude.end());
    for (const Shape* s : shownShapes(doc))
    {
        if (skip.contains(s->id))
            continue;
        if (const auto b = clippedBounds(doc, *s, settings.previewBounds))
        {
            t.xs.insert(t.xs.end(), {b->x0, b->center().x, b->x1});
            t.ys.insert(t.ys.end(), {b->y0, b->center().y, b->y1});
        }
        for (const Path& p : s->subpaths)
            for (const Anchor& a : p.anchors)
                if (t.points.size() < kMaxSnapPoints && insideClips(doc, s->id, a.pos))
                {
                    t.points.push_back(a.pos);
                    t.xs.push_back(a.pos.x);
                    t.ys.push_back(a.pos.y);
                }
    }
    sortTargets(t);
    return t;
}
