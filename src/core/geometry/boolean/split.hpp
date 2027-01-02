#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>
#include "core/geometry/boolean/classify.hpp"
#include "core/geometry/boolean/graph.hpp"
#include "core/geometry/boolean/operand.hpp"
#include "core/geometry/boolean/winding.hpp"

// Cuts two operands into the edges of a Graph.
namespace boolean
{
namespace detail
{
// Every segment of an operand, cut where it turns back in x or y, so that no
// piece can cross itself. An open path is closed, as filling it closes it.
inline void addOperand(const BooleanOperand& operand, bool first, std::vector<Edge>& edges,
                       std::vector<Cubic>& sources)
{
    for (const Path& path : operand.paths)
    {
        const std::size_t n = path.anchors.size();
        for (std::size_t i = 0; n > 1 && i < n; ++i)
        {
            const bool closing = i + 1 == n && !path.closed;
            const Point from = path.anchors[i].pos, to = path.anchors[(i + 1) % n].pos;
            const Cubic c = closing ? Cubic{from, from, to, to} : path.segment(i);
            std::vector<double> ts = bezier::monotoneParams(c);
            // Drop what splitAt would ignore, so that ts and parts stay in step.
            std::erase_if(ts, [](double t) { return !(t > geom::kSameParam && t < 1 - geom::kSameParam); });
            const std::vector<Cubic> parts = bezier::splitAt(c, ts);
            ts.insert(ts.begin(), 0.0);
            ts.push_back(1.0);
            for (std::size_t k = 0; k < parts.size(); ++k)
                edges.push_back({parts[k], 0, 0, first ? 1 : 0, first ? 0 : 1, 0, 0, sources.size(), ts[k], ts[k + 1]});
            sources.push_back(c);
        }
    }
}

// Whether the whole edge lies within the snap distance of a point.
inline bool shrunk(const Cubic& c, Point p)
{
    return distance(c.p0, p) <= kSnap && distance(c.p1, p) <= kSnap && distance(c.p2, p) <= kSnap &&
           distance(c.p3, p) <= kSnap;
}

// Whether two edges between the same two vertices are the same curve.
inline bool coincide(const Cubic& a, const Cubic& b)
{
    const Cubic ea = evenSpeed(a), eb = evenSpeed(b);
    for (const double t : {0.25, 0.5, 0.75})
        if (closestOnCurve(eb, ea.at(t)).gap > 2 * kSnap || closestOnCurve(ea, eb.at(t)).gap > 2 * kSnap)
            return false;
    return true;
}

// Moves the ends onto shared vertices, drops edges that shrank to nothing, and
// makes one edge of those that lie on each other, adding up their windings. An
// edge whose windings cancel bounds nothing and goes too.
inline void snap(Graph& graph, bool keepCancelled = false)
{
    graph.vertices.clear();
    VertexPool pool(graph.vertices);
    std::vector<Edge> kept;
    std::map<std::pair<std::size_t, std::size_t>, std::vector<std::size_t>> byEnds;
    for (Edge e : graph.edges)
    {
        e.v0 = pool.at(e.c.p0);
        e.v1 = pool.at(e.c.p3);
        if (e.v0 == e.v1 && shrunk(e.c, graph.vertices[e.v0]))
            continue;
        const bool straight = e.c.isStraight();
        const Point d0 = graph.vertices[e.v0] - e.c.p0, d1 = graph.vertices[e.v1] - e.c.p3;
        e.c = {e.c.p0 + d0, e.c.p1 + d0, e.c.p2 + d1, e.c.p3 + d1};
        if (straight)
            e.c = {e.c.p0, e.c.p0, e.c.p3, e.c.p3};
        std::vector<std::size_t>& same = byEnds[std::minmax(e.v0, e.v1)];
        const auto twin = std::find_if(same.begin(), same.end(),
                                       [&](std::size_t i) { return coincide(kept[i].c, e.c); });
        if (twin == same.end())
        {
            same.push_back(kept.size());
            kept.push_back(e);
            continue;
        }
        Edge& into = kept[*twin];
        const int sign = into.v0 == e.v0 ? 1 : -1;
        into.windA += sign * e.windA;
        into.windB += sign * e.windB;
    }
    if (!keepCancelled)
        std::erase_if(kept, [](const Edge& e) { return e.windA == 0 && e.windB == 0; });
    graph.edges = std::move(kept);
}

inline bool awayFromEnds(const Edge& e, double t)
{
    const Point at = e.c.at(t);
    return distance(at, e.c.p0) > kSnap && distance(at, e.c.p3) > kSnap;
}

// Whether cutting `e` at t, where it meets `other` in a point, would make
// anything new. It would not at its own ends, nor where the two merely leave a vertex they share
// and are still together: curves that are tangent there stay within tolerance
// for far longer than the snap distance.
inline bool worthCutting(const Edge& e, const Edge& other, double t)
{
    if (!awayFromEnds(e, t))
        return false;
    const Cubic target = evenSpeed(other.c);
    for (const auto& [end, v] : {std::pair{0.0, e.v0}, std::pair{1.0, e.v1}})
    {
        if (v != other.v0 && v != other.v1)
            continue;
        bool together = true;
        for (const double f : {0.25, 0.5, 0.75})
            together = together && closestOnCurve(target, e.c.at(end + (t - end) * f)).gap <= kSamePoint;
        if (together)
            return false;
    }
    return true;
}

// The parameters where each edge has to be cut. Nothing if a search gave up.
inline std::optional<std::vector<std::vector<double>>> findCuts(const Graph& graph)
{
    const std::vector<Edge>& edges = graph.edges;
    std::vector<Bounds> boxes;
    std::vector<std::size_t> order;
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        boxes.push_back(hull(edges[i].c).expanded(kSnap));
        order.push_back(i);
    }
    // Sorted by left side, each edge is only tried against those that start
    // before it ends.
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return boxes[a].x0 < boxes[b].x0; });
    std::vector<std::vector<double>> cuts(edges.size());
    for (std::size_t m = 0; m < order.size(); ++m)
        for (std::size_t n = m + 1; n < order.size() && boxes[order[n]].x0 <= boxes[order[m]].x1; ++n)
        {
            const std::size_t i = order[m], j = order[n];
            if (!boxes[i].intersects(boxes[j]))
                continue;
            const std::optional<Intersections> found = intersect(edges[i].c, edges[j].c);
            if (!found)
                return std::nullopt;
            auto cut = [&](std::size_t at, std::size_t against, double t)
            {
                if (worthCutting(edges[at], edges[against], t))
                    cuts[at].push_back(t);
            };
            for (const Hit& h : found->hits)
            {
                cut(i, j, h.t);
                cut(j, i, h.s);
            }
            // The ends of a shared stretch are cut even next to a shared vertex:
            // running together from there is exactly what has to be cut apart.
            if (const std::optional<Overlap>& o = found->overlap)
                for (const auto& [t, s] : {std::pair{o->a0, o->b0}, std::pair{o->a1, o->b1}})
                {
                    if (awayFromEnds(edges[i], t))
                        cuts[i].push_back(t);
                    if (awayFromEnds(edges[j], s))
                        cuts[j].push_back(s);
                }
        }
    return cuts;
}

inline std::vector<Edge> cutEdges(const std::vector<Edge>& edges, std::vector<std::vector<double>>& cuts)
{
    std::vector<Edge> out;
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        const Edge& e = edges[i];
        std::vector<double>& ts = cuts[i];
        std::erase_if(ts, [](double t) { return !(t > geom::kSameParam && t < 1 - geom::kSameParam); });
        roots::tidy(ts);
        ts.push_back(1.0);
        double from = 0.0;
        for (const double to : ts)
        {
            Edge part = e;
            part.c = bezier::piece(e.c, from, to);
            part.from = e.from + (e.to - e.from) * from;
            part.to = e.from + (e.to - e.from) * to;
            out.push_back(part);
            from = to;
        }
    }
    return out;
}
} // namespace detail

namespace detail
{
// The frame the graph is built in: moved near the origin and `size` units
// across. The tolerances are fixed distances, so without it a huge or far-off
// drawing would ask for more digits than a double has, and a tiny one would be
// all one point. The scale is a power of two and the shift a whole multiple of
// one, so going there and back loses nothing that matters.
struct Frame
{
    Point shift;
    double scale = 1;

    Point in(Point p) const { return (p - shift) * scale; }
    Point out(Point p) const { return p * (1.0 / scale) + shift; }
};

inline Frame workingFrame(const std::vector<Edge>& edges, double size)
{
    std::optional<Bounds> box;
    for (const Edge& e : edges)
        box = unitedBounds(box, hull(e.c));
    if (!box)
        return {};
    const double extent = std::max(box->width(), box->height());
    if (!(extent > 0.0))
        return {};
    const double step = std::exp2(std::ceil(std::log2(extent)));
    const Point middle{(box->x0 + box->x1) / 2, (box->y0 + box->y1) / 2};
    return {{std::round(middle.x / step) * step, std::round(middle.y / step) * step},
            std::exp2(std::round(std::log2(size / extent)))};
}
} // namespace detail

namespace detail
{
// Whether the boundary of every operation closes on itself. It does when the
// windings beside the edges agree with each other all over the graph.
inline bool sound(const Graph& g, ShapeFillRule ruleA, ShapeFillRule ruleB)
{
    for (const BooleanOp op : {BooleanOp::Unite, BooleanOp::Subtract, BooleanOp::Intersect, BooleanOp::Exclude})
        if (!closes(g, boundary(g, op, ruleA, ruleB)))
            return false;
    return true;
}

// One attempt, with the drawing brought to `size` units across. Cutting moves
// ends a little, which can make new crossings, so it repeats until there is
// nothing left to cut.
inline std::optional<Graph> buildAt(std::vector<Edge> edges, double size)
{
    const Frame frame = workingFrame(edges, size);
    for (Edge& e : edges)
        e.c = {frame.in(e.c.p0), frame.in(e.c.p1), frame.in(e.c.p2), frame.in(e.c.p3)};
    Graph graph;
    graph.edges = std::move(edges);
    constexpr int kRounds = 8;
    for (int round = 0; round < kRounds; ++round)
    {
        snap(graph);
        std::optional<std::vector<std::vector<double>>> cuts = findCuts(graph);
        if (!cuts)
            return std::nullopt;
        if (std::all_of(cuts->begin(), cuts->end(), [](const std::vector<double>& c) { return c.empty(); }))
        {
            computeSides(graph);
            for (Edge& e : graph.edges)
                e.c = {frame.out(e.c.p0), frame.out(e.c.p1), frame.out(e.c.p2), frame.out(e.c.p3)};
            for (Point& v : graph.vertices)
                v = frame.out(v);
            return graph;
        }
        graph.edges = cutEdges(graph.edges, *cuts);
    }
    return std::nullopt;
}
} // namespace detail

// The tolerances are fixed, so curves that are apart by about as much as one of
// them can leave a graph that contradicts itself. That is detected, and another
// size is tried, which moves the tolerances against the drawing. Nothing is
// returned when no size gives a sound graph: the operation has then failed.
inline std::optional<Graph> buildGraph(const BooleanOperand& a, const BooleanOperand& b)
{
    std::vector<Edge> edges;
    std::vector<Cubic> sources;
    detail::addOperand(a, true, edges, sources);
    detail::addOperand(b, false, edges, sources);
    for (const double size : {1024.0, 64.0, 16384.0, 8.0})
    {
        std::optional<Graph> graph = detail::buildAt(edges, size);
        if (graph && detail::sound(*graph, a.fillRule, b.fillRule))
        {
            graph->sources = std::move(sources);
            return graph;
        }
    }
    return std::nullopt;
}
} // namespace boolean
