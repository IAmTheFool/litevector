#pragma once
// The regions that a set of paths, open or closed, cuts the plane into, and the
// stretches of path between crossings. Built on the boolean engine's cutting.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>
#include "core/geometry/boolean/rebuild.hpp"
#include "core/geometry/boolean/split.hpp"

namespace planar
{
// One input segment and where it came from. `gap` marks an invisible closing line.
struct Segment
{
    Cubic c;
    std::uint32_t member = 0, path = 0, index = 0;
    bool gap = false;
};

struct Face
{
    std::vector<Path> paths;                  // the outline, then the holes
    std::vector<std::pair<std::size_t, bool>> sides; // (segment, runs against it)
};

struct Stretch // part of one path between junctions
{
    Path path;
    std::vector<std::size_t> segments; // it runs along
    std::vector<std::size_t> meeting;  // others at its ends
};

struct Faces
{
    std::vector<Face> faces;
    std::vector<Stretch> stretches;
};

namespace detail
{
using boolean::Edge;
using boolean::Graph;
using boolean::detail::Step;

inline std::optional<Graph> cut(const std::vector<Segment>& segments, double size)
{
    std::vector<Edge> edges;
    for (std::size_t s = 0; s < segments.size(); ++s)
    {
        const Cubic c = segments[s].c;
        std::vector<double> ts = bezier::monotoneParams(c);
        std::erase_if(ts, [](double t) { return !(t > geom::kSameParam && t < 1 - geom::kSameParam); });
        const std::vector<Cubic> parts = bezier::splitAt(c, ts);
        ts.insert(ts.begin(), 0.0);
        ts.push_back(1.0);
        for (std::size_t k = 0; k < parts.size(); ++k)
            edges.push_back({parts[k], 0, 0, 1, 0, 0, 0, s, ts[k], ts[k + 1]});
    }
    const boolean::detail::Frame frame = boolean::detail::workingFrame(edges, size);
    for (Edge& e : edges)
        e.c = {frame.in(e.c.p0), frame.in(e.c.p1), frame.in(e.c.p2), frame.in(e.c.p3)};
    Graph graph;
    graph.edges = std::move(edges);
    for (int round = 0; round < 8; ++round)
    {
        boolean::detail::snap(graph, true);
        auto cuts = boolean::detail::findCuts(graph);
        if (!cuts)
            return std::nullopt;
        if (std::all_of(cuts->begin(), cuts->end(), [](const std::vector<double>& c) { return c.empty(); }))
        {
            for (Edge& e : graph.edges)
                e.c = {frame.out(e.c.p0), frame.out(e.c.p1), frame.out(e.c.p2), frame.out(e.c.p3)};
            for (Point& v : graph.vertices)
                v = frame.out(v);
            for (const Segment& s : segments)
                graph.sources.push_back(s.c);
            return graph;
        }
        graph.edges = boolean::detail::cutEdges(graph.edges, *cuts);
    }
    return std::nullopt;
}

// Half edge 2e runs along edge e, 2e + 1 against it.
inline Step stepOf(const Graph& g, std::size_t h)
{
    const Edge& e = g.edges[h / 2];
    if (h % 2 != 0)
        return {{e.c.p3, e.c.p2, e.c.p1, e.c.p0}, e.v1, e.v0, e.source, e.to, e.from};
    return {e.c, e.v0, e.v1, e.source, e.from, e.to};
}

// The cycles of half edges that keep a region on one side. Edges with the same
// region on both sides (loose ends and bridges) are dropped until none is left.
inline std::vector<std::vector<std::size_t>> cycles(const Graph& g, std::vector<bool>& alive)
{
    alive.assign(g.edges.size(), true);
    for (;;)
    {
        std::vector<std::vector<std::pair<double, std::size_t>>> leaving(g.vertices.size());
        for (std::size_t h = 0; h < 2 * g.edges.size(); ++h)
            if (alive[h / 2])
            {
                const Step s = stepOf(g, h);
                leaving[s.from].push_back({boolean::detail::heading(s.c), h});
            }
        for (auto& at : leaving)
            std::sort(at.begin(), at.end());
        std::vector<std::size_t> next(2 * g.edges.size()), cycleOf(2 * g.edges.size(), 0);
        for (const auto& at : leaving)
            for (std::size_t i = 0; i < at.size(); ++i)
                // Arriving along the twin of at[i], leave by the one clockwise of it.
                next[at[i].second ^ 1] = at[(i + at.size() - 1) % at.size()].second;
        std::vector<std::vector<std::size_t>> out;
        for (std::size_t first = 0; first < next.size(); ++first)
        {
            if (!alive[first / 2] || cycleOf[first] != 0)
                continue;
            out.emplace_back();
            for (std::size_t h = first; cycleOf[h] == 0; h = next[h])
            {
                cycleOf[h] = out.size();
                out.back().push_back(h);
            }
        }
        bool dropped = false;
        for (std::size_t e = 0; e < g.edges.size(); ++e)
            if (alive[e] && cycleOf[2 * e] == cycleOf[2 * e + 1])
                alive[e] = false, dropped = true;
        if (!dropped)
            return out;
    }
}

inline double signedArea(const Graph& g, const std::vector<std::size_t>& cycle)
{
    double area = 0;
    for (const std::size_t h : cycle)
    {
        const Step s = stepOf(g, h);
        Point last = s.c.p0;
        for (int i = 1; i <= 16; ++i)
        {
            const Point next = s.c.at(i / 16.0);
            area += last.x * next.y - next.x * last.y;
            last = next;
        }
    }
    return area / 2;
}

inline Path pathOf(const Graph& g, const std::vector<std::size_t>& cycle)
{
    std::vector<Step> steps;
    for (const std::size_t h : cycle)
        steps.push_back(stepOf(g, h));
    boolean::detail::simplify(g.sources, steps);
    return boolean::detail::toPath(std::move(steps));
}

// Runs of edges of one path, through vertices that only two edges meet at.
inline std::vector<Stretch> stretches(const Graph& g, const std::vector<Segment>& segments,
                                      const std::vector<bool>& alive)
{
    std::vector<std::vector<std::size_t>> at(g.vertices.size()); // half edges leaving
    for (std::size_t h = 0; h < 2 * g.edges.size(); ++h)
        if (alive[h / 2])
            at[stepOf(g, h).from].push_back(h);
    const auto pathKey = [&](std::size_t h)
    {
        const Segment& s = segments[g.edges[h / 2].source];
        return std::pair{std::pair{s.member, s.path}, s.gap};
    };
    const auto onward = [&](std::size_t h) -> std::optional<std::size_t>
    {
        const auto& out = at[stepOf(g, h).to];
        if (out.size() != 2)
            return std::nullopt;
        const std::size_t other = out[0] == (h ^ 1) ? out[1] : out[0];
        return pathKey(other) == pathKey(h) ? std::optional(other) : std::nullopt;
    };
    std::vector<bool> used(g.edges.size());
    std::vector<Stretch> out;
    for (std::size_t e = 0; e < g.edges.size(); ++e)
    {
        if (!alive[e] || used[e] || segments[g.edges[e].source].gap)
            continue;
        // Go back to the start (or once round a loop), then collect forwards.
        std::size_t start = 2 * e + 1;
        for (std::size_t n = 0; n < g.edges.size(); ++n)
        {
            const auto on = onward(start);
            if (!on || *on / 2 == e)
                break;
            start = *on;
        }
        std::vector<Step> steps;
        Stretch stretch;
        std::size_t h = start ^ 1, last = h;
        for (std::optional<std::size_t> now = h; now && !used[*now / 2]; now = onward(*now))
        {
            last = *now;
            used[last / 2] = true;
            steps.push_back(stepOf(g, last));
            stretch.segments.push_back(g.edges[last / 2].source);
        }
        for (const std::size_t v : {stepOf(g, h).from, stepOf(g, last).to})
            for (const std::size_t other : at[v])
                if (pathKey(other) != pathKey(h) && !segments[g.edges[other / 2].source].gap)
                    stretch.meeting.push_back(g.edges[other / 2].source);
        const bool closed = steps.front().from == steps.back().to;
        std::vector<Step> merged;
        for (const Step& s : steps)
            if (merged.empty() || !boolean::detail::join(g.sources, merged.back(), s))
                merged.push_back(s);
        if (closed)
            stretch.path = boolean::detail::toPath(std::move(merged));
        else
        {
            for (const Step& s : merged)
            {
                if (stretch.path.anchors.empty())
                    stretch.path.anchors.push_back({s.c.p0, {}, {}, false});
                stretch.path.anchors.back().out = s.c.p1 - s.c.p0;
                stretch.path.anchors.push_back({s.c.p3, s.c.p2 - s.c.p3, {}, false});
            }
            stretch.path.closed = false;
        }
        out.push_back(std::move(stretch));
    }
    return out;
}
} // namespace detail

// Nothing when the cutting engine gives up.
inline std::optional<Faces> build(const std::vector<Segment>& segments)
{
    std::optional<boolean::Graph> graph;
    for (const double size : {1024.0, 64.0, 16384.0})
    {
        graph = detail::cut(segments, size);
        if (graph)
            break;
    }
    if (!graph)
        return std::nullopt;
    std::vector<bool> alive;
    const auto cycles = detail::cycles(*graph, alive);
    Faces out;
    std::vector<double> areas;
    std::vector<std::size_t> holes;
    std::vector<std::vector<std::size_t>> vertices; // of each face
    for (std::size_t i = 0; i < cycles.size(); ++i)
    {
        const double area = detail::signedArea(*graph, cycles[i]);
        if (area <= 1e-6)
        {
            holes.push_back(i);
            continue;
        }
        Face face{{detail::pathOf(*graph, cycles[i])}, {}};
        vertices.emplace_back();
        for (const std::size_t h : cycles[i])
        {
            face.sides.push_back({graph->edges[h / 2].source, h % 2 != 0});
            vertices.back().push_back(detail::stepOf(*graph, h).from);
        }
        out.faces.push_back(std::move(face));
        areas.push_back(area);
    }
    // The outline of a separate piece is a hole in the smallest face around it.
    for (const std::size_t i : holes)
    {
        const std::size_t v = detail::stepOf(*graph, cycles[i].front()).from;
        std::optional<std::size_t> in;
        for (std::size_t f = 0; f < out.faces.size(); ++f)
            if ((!in || areas[f] < areas[*in]) && std::ranges::find(vertices[f], v) == vertices[f].end() &&
                pathsContain({out.faces[f].paths.front()}, ShapeFillRule::EvenOdd, graph->vertices[v]))
                in = f;
        if (!in || -detail::signedArea(*graph, cycles[i]) >= areas[*in])
            continue;
        out.faces[*in].paths.push_back(detail::pathOf(*graph, cycles[i]));
        for (const std::size_t h : cycles[i])
            out.faces[*in].sides.push_back({graph->edges[h / 2].source, h % 2 != 0});
    }
    out.stretches = detail::stretches(*graph, segments, alive);
    return out;
}
} // namespace planar
