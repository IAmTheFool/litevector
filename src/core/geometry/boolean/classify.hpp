#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>
#include "core/geometry/boolean/graph.hpp"
#include "core/geometry/boolean/operand.hpp"

// Which edges of a graph bound the result of an operation.
namespace boolean
{
struct BoundaryEdge
{
    std::size_t edge = 0; // into Graph::edges
    bool reversed = false;
};

// The edges with the result on one side only, each directed so that the result
// is on its positive side. Traced that way, outlines and holes wind opposite
// ways, and the winding number is 1 inside the result and 0 outside.
inline std::vector<BoundaryEdge> boundary(const Graph& g, BooleanOp op, ShapeFillRule ruleA, ShapeFillRule ruleB)
{
    std::vector<BoundaryEdge> out;
    for (std::size_t i = 0; i < g.edges.size(); ++i)
    {
        const Edge& e = g.edges[i];
        const bool positive = combine(op, filled(e.sideA, ruleA), filled(e.sideB, ruleB));
        const bool negative = combine(op, filled(e.sideA - e.windA, ruleA), filled(e.sideB - e.windB, ruleB));
        if (positive != negative)
            out.push_back({i, negative});
    }
    return out;
}

// Whether the boundary leaves every vertex as often as it reaches it, so that it
// can be traced into closed loops.
inline bool closes(const Graph& g, const std::vector<BoundaryEdge>& edges)
{
    std::vector<int> balance(g.vertices.size());
    for (const BoundaryEdge& k : edges)
    {
        const Edge& e = g.edges[k.edge];
        balance[e.v0] += k.reversed ? -1 : 1;
        balance[e.v1] -= k.reversed ? -1 : 1;
    }
    return std::all_of(balance.begin(), balance.end(), [](int n) { return n == 0; });
}
} // namespace boolean
