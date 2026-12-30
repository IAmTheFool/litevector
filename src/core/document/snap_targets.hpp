#pragma once
#include <algorithm>
#include <unordered_set>
#include <vector>
#include "core/document/path_geometry.hpp"
#include "core/document/scope.hpp"
#include "core/geometry/snap.hpp"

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
        if (const auto b = pathsBounds(s->subpaths))
        {
            t.xs.insert(t.xs.end(), {b->x0, b->center().x, b->x1});
            t.ys.insert(t.ys.end(), {b->y0, b->center().y, b->y1});
        }
        for (const Path& p : s->subpaths)
            for (const Anchor& a : p.anchors)
                if (t.points.size() < kMaxSnapPoints)
                {
                    t.points.push_back(a.pos);
                    t.xs.push_back(a.pos.x);
                    t.ys.push_back(a.pos.y);
                }
    }
    sortTargets(t);
    return t;
}
