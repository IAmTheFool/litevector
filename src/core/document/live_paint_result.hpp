#pragma once
// The regions and edges of a Live Paint group, which of them each kept color
// belongs to, and the shapes the group is painted as. Cached in the group and
// rebuilt when a member or a color changes.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>
#include "core/document/document.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/shape_transform.hpp"
#include "core/geometry/planar_faces.hpp"

struct LivePaintResult
{
    struct Member
    {
        std::uint32_t tag = 0;
        std::vector<Path> paths;
        ShapeStyle style;
        friend bool operator==(const Member&, const Member&) = default;
    };
    struct Region // a face or a stretch of edge
    {
        bool edge = false;
        std::vector<Path> paths;
        std::vector<LiveSide> sides;
        Point at;
        std::optional<std::size_t> color; // in LivePaint::colors
    };
    NodeId id = 0;
    std::vector<Member> members;
    LivePaint paint;
    std::vector<Region> regions;
    std::vector<Shape> shapes; // bottom first: colored faces, the members' strokes, colored edges
};

namespace livepaint
{
// The shown shapes under the group, in drawing order.
inline std::vector<LivePaintResult::Member> members(const Document& doc, const Node& group)
{
    std::vector<LivePaintResult::Member> out;
    auto visit = [&](auto&& self, const Node& n) -> void
    {
        if (!n.info.visible)
            return;
        if (const Shape* s = std::get_if<Shape>(&n.content))
            out.push_back({n.info.paintTag, drawnPaths(*s).inExpression(), s->style});
        for (NodeId c : n.children)
            if (const Node* child = findNode(doc, c))
                self(self, *child);
    };
    for (NodeId c : group.children)
        if (const Node* child = findNode(doc, c))
            visit(visit, *child);
    return out;
}

// The members' segments, with lines across the gaps at open ends.
inline std::vector<planar::Segment> segments(const std::vector<LivePaintResult::Member>& members, double gap)
{
    std::vector<planar::Segment> out;
    struct End
    {
        Point at;
        std::size_t segment;
    };
    std::vector<End> ends;
    for (std::uint32_t m = 0; m < members.size(); ++m)
        for (std::uint32_t p = 0; p < members[m].paths.size(); ++p)
        {
            const Path& path = members[m].paths[p];
            const std::size_t n = path.anchors.size(), count = n < 2 ? 0 : (path.closed ? n : n - 1);
            for (std::uint32_t i = 0; i < count; ++i)
                out.push_back({path.segment(i), m, p, i, false});
            if (count > 0 && !path.closed)
            {
                ends.push_back({path.anchors.front().pos, out.size() - count});
                ends.push_back({path.anchors.back().pos, out.size() - 1});
            }
        }
    const std::size_t real = out.size();
    for (const End& end : ends)
    {
        std::optional<Point> to;
        double best = gap;
        bool touching = false;
        for (std::size_t s = 0; s < real; ++s)
        {
            if (s == end.segment)
                continue;
            const boolean::Pair near = boolean::closestOnCurve(out[s].c, end.at);
            touching = touching || near.gap < 0.01;
            if (near.gap <= best)
                best = near.gap, to = out[s].c.at(near.t);
        }
        if (touching || !to || best <= 0.0)
            continue;
        const Point past = *to + (*to - end.at) * (0.01 / best); // so that it surely meets
        out.push_back({Cubic{end.at, end.at, past, past}, 0, 0, 0, true});
    }
    return out;
}

// `p` as fractions of the box around the members that `sides` name.
inline Point within(const std::vector<LivePaintResult::Member>& members, const std::vector<LiveSide>& sides, Point p)
{
    std::optional<Bounds> box;
    for (const auto& m : members)
        if (std::ranges::any_of(sides, [&](const LiveSide& s) { return s.tag == m.tag; }))
            box = unitedBounds(box, pathsBounds(m.paths));
    if (!box)
        return {};
    return {(p.x - box->x0) / std::max(box->width(), 1e-9), (p.y - box->y0) / std::max(box->height(), 1e-9)};
}

inline void sortUnique(std::vector<LiveSide>& sides)
{
    std::ranges::sort(sides);
    const auto rest = std::ranges::unique(sides);
    sides.erase(rest.begin(), rest.end());
}

// How alike two sets of sides are, 0 to 1. Without segments only the paths count.
inline double alike(std::vector<LiveSide> a, std::vector<LiveSide> b, bool segments)
{
    for (auto* set : {&a, &b})
    {
        if (!segments)
            for (LiveSide& s : *set)
                s.segment = 0;
        sortUnique(*set);
    }
    std::vector<LiveSide> both;
    std::ranges::set_intersection(a, b, std::back_inserter(both));
    const std::size_t all = a.size() + b.size() - both.size();
    return all == 0 ? 0.0 : static_cast<double>(both.size()) / static_cast<double>(all);
}

// Gives each color to the region most like the one it was put on, best matches
// first; a region takes one color and a color one region.
inline void match(const LivePaint& paint, std::vector<LivePaintResult::Region>& regions)
{
    std::vector<std::tuple<double, double, double, std::size_t, std::size_t>> pairs;
    for (std::size_t c = 0; c < paint.colors.size(); ++c)
        for (std::size_t r = 0; r < regions.size(); ++r)
        {
            const LiveColor& color = paint.colors[c];
            if (color.edge != regions[r].edge)
                continue;
            const double paths = alike(color.sides, regions[r].sides, false);
            if (paths >= 0.5)
                pairs.push_back({-paths, -alike(color.sides, regions[r].sides, true),
                                 distance(color.at, regions[r].at), c, r});
        }
    std::ranges::sort(pairs);
    std::vector<bool> used(paint.colors.size());
    for (const auto& [paths, segments, far, c, r] : pairs)
        if (!used[c] && !regions[r].color)
            used[c] = true, regions[r].color = c;
}

inline Point middleOf(const Path& path)
{
    Point sum{};
    for (const Anchor& a : path.anchors)
        sum = sum + a.pos;
    return sum * (1.0 / static_cast<double>(std::max<std::size_t>(path.anchors.size(), 1)));
}

inline LivePaintResult build(NodeId id, std::vector<LivePaintResult::Member> members, const LivePaint& paint)
{
    LivePaintResult out{id, std::move(members), paint, {}, {}};
    const std::vector<planar::Segment> segs = segments(out.members, static_cast<double>(paint.gap));
    const std::optional<planar::Faces> faces = planar::build(segs);
    const auto side = [&](std::size_t s, std::uint32_t which)
    { return LiveSide{out.members[segs[s].member].tag, segs[s].path, segs[s].index, which}; };
    const auto add = [&](bool edge, std::vector<Path> paths, std::vector<LiveSide> sides)
    {
        sortUnique(sides);
        const Point at = within(out.members, sides, middleOf(paths.front()));
        out.regions.push_back({edge, std::move(paths), std::move(sides), at, std::nullopt});
    };
    if (faces)
    {
        for (const planar::Face& face : faces->faces)
        {
            std::vector<LiveSide> sides;
            for (const auto& [s, against] : face.sides)
                if (!segs[s].gap)
                    sides.push_back(side(s, against ? 1u : 0u));
            add(false, face.paths, std::move(sides));
        }
        for (const planar::Stretch& stretch : faces->stretches)
        {
            std::vector<LiveSide> sides;
            for (const std::size_t s : stretch.segments)
                sides.push_back(side(s, 2));
            for (const std::size_t s : stretch.meeting)
                sides.push_back(side(s, 3));
            add(true, {stretch.path}, std::move(sides));
        }
    }
    match(paint, out.regions);

    const auto colored = [&](bool edge)
    {
        for (const auto& region : out.regions)
        {
            if (region.edge != edge || !region.color)
                continue;
            const LiveColor& color = paint.colors[*region.color];
            Shape s;
            s.id = id;
            s.subpaths = region.paths;
            s.fillRule = ShapeFillRule::EvenOdd;
            s.style.fill = edge ? std::nullopt : std::optional<Paint>(color.paint);
            s.style.stroke = edge ? std::optional<Paint>(color.paint) : std::nullopt;
            s.style.strokeWidth = edge ? color.width : s.style.strokeWidth;
            s.style.cap = StrokeCap::Round;
            s.style.join = StrokeJoin::Round;
            fitGradients(s);
            out.shapes.push_back(std::move(s));
        }
    };
    colored(false);
    for (const auto& m : out.members)
        if (m.style.stroke)
        {
            Shape s;
            s.id = id;
            s.subpaths = m.paths;
            s.style = m.style;
            s.style.fill.reset();
            out.shapes.push_back(std::move(s));
        }
    colored(true);
    return out;
}
} // namespace livepaint

// Of a Live Paint group, else null. Valid until the next edit.
inline const LivePaintResult* livePaintOf(const Document& doc, const Node& n)
{
    const Group* g = std::get_if<Group>(&n.content);
    if (!g || !g->live)
        return nullptr;
    std::vector<LivePaintResult::Member> members = livepaint::members(doc, n);
    if (!g->liveCache || g->liveCache->id != n.id || g->liveCache->members != members || !(g->liveCache->paint == *g->live))
        g->liveCache = std::make_shared<const LivePaintResult>(livepaint::build(n.id, std::move(members), *g->live));
    return g->liveCache.get();
}

// The nearest Live Paint group above the node, or null.
inline const LivePaintResult* enclosingLivePaint(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    for (n = n ? findNode(doc, n->parent) : nullptr; n; n = findNode(doc, n->parent))
        if (const LivePaintResult* live = livePaintOf(doc, *n))
            return live;
    return nullptr;
}

// The face of the result that holds the point (colored only, if asked).
inline std::optional<std::size_t> faceAt(const LivePaintResult& live, Point p, bool coloredOnly = false)
{
    for (std::size_t i = 0; i < live.regions.size(); ++i)
    {
        const auto& r = live.regions[i];
        if (!r.edge && (!coloredOnly || r.color) && pathsContain(r.paths, ShapeFillRule::EvenOdd, p))
            return i;
    }
    return std::nullopt;
}

// The edge nearest to the point, within `reach`.
inline std::optional<std::size_t> edgeAt(const LivePaintResult& live, Point p, double reach)
{
    std::optional<std::size_t> out;
    for (std::size_t i = 0; i < live.regions.size(); ++i)
        if (const auto& r = live.regions[i]; r.edge)
            if (const double d = distanceToPaths(r.paths, p); d <= reach)
                reach = d, out = i;
    return out;
}
