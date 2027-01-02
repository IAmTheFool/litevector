#pragma once
#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/geometry/boolean/boolean.hpp"

// The Pathfinder's Outline: the segments of the shapes, cut where they meet.
namespace pathfinder
{
// The results of an operation, bottom to top. Nothing when the engine could not
// do it.
using Result = std::optional<std::vector<Shape>>;

namespace detail
{
// A new shape with the look of `like` and these paths.
inline Shape piece(const Shape& like, std::vector<Path> paths)
{
    Shape s = like;
    s.id = 0;
    s.subpaths = std::move(paths);
    s.fillRule = ShapeFillRule::NonZero; // holes run the other way round
    s.live.reset();
    s.text.reset();
    return s;
}

// The outlines of the shapes, cut wherever they meet, each piece once and in the
// color of the topmost shape it belongs to. Open paths are cut too.
inline Result outline(const Drawing& d, const std::vector<NodeId>& ids)
{
    using boolean::Edge;
    std::vector<Edge> edges;
    std::vector<Cubic> sources;
    std::vector<std::size_t> owner; // of each source: an index into ids
    for (std::size_t k = 0; k < ids.size(); ++k)
        for (const Path& path : livecorner::rounded(d.find(ids[k])->subpaths))
        {
            const std::size_t before = sources.size();
            boolean::detail::addOperand({{path}}, true, edges, sources);
            // addOperand closes an open path, as filling does; that side is not drawn.
            if (!path.closed && sources.size() > before)
            {
                std::erase_if(edges, [&](const Edge& e) { return e.source + 1 == sources.size(); });
                sources.pop_back();
            }
            owner.resize(sources.size(), k);
        }

    const boolean::detail::Frame frame = boolean::detail::workingFrame(edges, 1024.0);
    for (Edge& e : edges)
        e.c = {frame.in(e.c.p0), frame.in(e.c.p1), frame.in(e.c.p2), frame.in(e.c.p3)};
    boolean::Graph graph;
    const auto weld = [&graph]
    {
        graph.vertices.clear();
        boolean::VertexPool pool(graph.vertices);
        for (Edge& e : graph.edges)
        {
            e.v0 = pool.at(e.c.p0);
            e.v1 = pool.at(e.c.p3);
        }
    };
    graph.edges = std::move(edges);
    weld();
    auto cuts = boolean::detail::findCuts(graph);
    if (!cuts)
        return std::nullopt;
    graph.edges = boolean::detail::cutEdges(graph.edges, *cuts);
    weld();
    std::erase_if(graph.edges,
                  [&](const Edge& e) { return e.v0 == e.v1 && boolean::detail::shrunk(e.c, graph.vertices[e.v0]); });

    // The engine also cuts curves where they turn back. Where nothing else
    // meets such a cut, the two parts are joined again.
    std::vector<int> degree(graph.vertices.size());
    for (const Edge& e : graph.edges)
    {
        ++degree[e.v0];
        ++degree[e.v1];
    }
    std::vector<Edge> whole;
    for (const Edge& e : graph.edges)
    {
        if (whole.empty() || whole.back().source != e.source || whole.back().v1 != e.v0 || degree[e.v0] != 2)
        {
            whole.push_back(e);
            continue;
        }
        Edge& last = whole.back();
        last.v1 = e.v1;
        last.to = e.to;
        if (sources[e.source].isStraight())
            last.c = {last.c.p0, last.c.p0, e.c.p3, e.c.p3};
        else
        {
            const Cubic c = bezier::piece(sources[e.source], last.from, last.to);
            last.c = {frame.in(c.p0), frame.in(c.p1), frame.in(c.p2), frame.in(c.p3)};
        }
    }

    // From the top down, so that of two edges on each other the upper one stays.
    std::map<std::pair<std::size_t, std::size_t>, std::vector<Cubic>> seen;
    std::vector<Shape> out;
    for (auto e = whole.rbegin(); e != whole.rend(); ++e)
    {
        std::vector<Cubic>& same = seen[std::minmax(e->v0, e->v1)];
        if (std::any_of(same.begin(), same.end(),
                        [&](const Cubic& c) { return boolean::detail::coincide(c, e->c); }))
            continue;
        same.push_back(e->c);
        const Shape& s = *d.find(ids[owner[e->source]]);
        const std::optional<Paint> paint = s.style.fill ? s.style.fill : s.style.stroke;
        if (!paint)
            continue;
        const Point a = frame.out(e->c.p0), b = frame.out(e->c.p1), c = frame.out(e->c.p2), z = frame.out(e->c.p3);
        const bool straight = e->c.isStraight();
        Path path;
        path.anchors = {Anchor{a, {}, straight ? Point{} : b - a, false}, Anchor{z, straight ? Point{} : c - z, {}, false}};
        Shape made = piece(s, {std::move(path)});
        made.style = {};
        made.style.fill.reset();
        made.style.stroke = paint;
        made.style.strokeWidth = 1.0f;
        made.style.opacity = s.style.opacity;
        made.style.blend = s.style.blend;
        out.push_back(std::move(made));
    }
    std::reverse(out.begin(), out.end());
    return out;
}
} // namespace detail
} // namespace pathfinder
