#pragma once
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <vector>
#include "core/geometry/boolean/graph.hpp"

// The winding number on both sides of every edge of a graph, found by casting a
// ray from a point of the edge and counting what it crosses. Edges are monotone
// and end at shared vertices, so an edge is crossed exactly when the ray passes
// between the heights of its two ends: there are no special cases at vertices.
namespace boolean
{
namespace detail
{
// An edge seen with the axes swapped or not, so that the ray always runs
// towards larger x.
struct RayEdge
{
    Cubic c;
    double y0 = 0, y1 = 0; // the heights of its two vertices
};

inline std::vector<RayEdge> rayEdges(const Graph& g, bool swapped)
{
    auto turn = [swapped](Point p) { return swapped ? Point{p.y, p.x} : p; };
    std::vector<RayEdge> out;
    out.reserve(g.edges.size());
    for (const Edge& e : g.edges)
        out.push_back({{turn(e.c.p0), turn(e.c.p1), turn(e.c.p2), turn(e.c.p3)},
                       turn(g.vertices[e.v0]).y,
                       turn(g.vertices[e.v1]).y});
    return out;
}

// The x of a monotone edge at a height between those of its ends.
inline double xAtHeight(const RayEdge& e, double y)
{
    const bool rising = e.y1 > e.y0;
    double lo = 0, hi = 1;
    for (int step = 0; step < 60; ++step)
    {
        const double mid = (lo + hi) / 2;
        if ((e.c.at(mid).y < y) == rising)
            lo = mid;
        else
            hi = mid;
    }
    return e.c.at((lo + hi) / 2).x;
}

// What a ray from edge `self` towards larger x counts.
struct Cast
{
    int a = 0, b = 0;
    double clearance = std::numeric_limits<double>::infinity(); // to the nearest other edge
};

inline Cast cast(const Graph& g, const std::vector<RayEdge>& edges, std::size_t self, Point from)
{
    Cast out;
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        const RayEdge& e = edges[i];
        if (i == self || (e.y0 <= from.y) == (e.y1 <= from.y))
            continue;
        // The control points bound x: most edges need no solving.
        const double left = std::min({e.c.p0.x, e.c.p1.x, e.c.p2.x, e.c.p3.x});
        const double right = std::max({e.c.p0.x, e.c.p1.x, e.c.p2.x, e.c.p3.x});
        if (right < from.x - 1.0)
            continue;
        const double x = left > from.x + 1.0 ? left : xAtHeight(e, from.y);
        out.clearance = std::min(out.clearance, std::fabs(x - from.x));
        if (x > from.x)
        {
            const int direction = e.y1 > e.y0 ? 1 : -1;
            out.a += direction * g.edges[i].windA;
            out.b += direction * g.edges[i].windB;
        }
    }
    return out;
}
} // namespace detail

// Fills sideA and sideB of every edge. Call it on a finished graph, in the units
// buildGraph() works in.
inline void computeSides(Graph& g)
{
    const std::vector<detail::RayEdge> upright = detail::rayEdges(g, false), turned = detail::rayEdges(g, true);
    for (std::size_t i = 0; i < g.edges.size(); ++i)
    {
        Edge& e = g.edges[i];
        // The ray goes across the edge, not along it.
        const Point chord = e.c.p3 - e.c.p0;
        const bool swapped = std::fabs(chord.x) > std::fabs(chord.y);
        const std::vector<detail::RayEdge>& edges = swapped ? turned : upright;
        const Cubic even = evenSpeed(edges[i].c);
        detail::Cast best;
        best.clearance = -1;
        // The middle, unless something else passes very close to it there.
        for (const double t : {0.5, 0.25, 0.75, 0.375, 0.625})
        {
            const detail::Cast found = detail::cast(g, edges, i, even.at(t));
            if (found.clearance > best.clearance)
                best = found;
            if (best.clearance > kSamePoint)
                break;
        }
        // The ray starts on the side of larger x. A rising edge has its positive
        // side at smaller x.
        const bool rising = edges[i].y1 > edges[i].y0;
        int a = best.a + (rising ? e.windA : 0), b = best.b + (rising ? e.windB : 0);
        // Swapping the axes mirrors the plane: windings change sign, and the two
        // sides change places.
        if (swapped)
        {
            a = e.windA - a;
            b = e.windB - b;
        }
        e.sideA = a;
        e.sideB = b;
    }
}
} // namespace boolean
