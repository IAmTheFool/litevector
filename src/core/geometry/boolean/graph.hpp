#pragma once
#include <cmath>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>
#include "core/geometry/boolean/intersect.hpp"

// The inputs of a boolean operation as edges between shared vertices. Once built,
// no two edges cross or run along each other: they meet only at vertices.
namespace boolean
{
// Ends closer than this become one vertex, in the units buildGraph() works in. Above kSamePoint, because an
// intersection is only that accurate on each of its two curves.
inline constexpr double kSnap = 4 * kSamePoint;

struct Edge
{
    Cubic c; // from vertex v0 to vertex v1
    std::size_t v0 = 0, v1 = 0;
    // How many times the operands' outlines run along this edge, counted with
    // direction: +1 for v0 to v1, -1 for the other way.
    int windA = 0, windB = 0;
    // Each operand's winding number beside the edge, on its positive side: where
    // cross(direction, point - edge) > 0. The other side has sideA - windA.
    int sideA = 0, sideB = 0;
    // The input segment it was cut from, and the part of it, for putting curves
    // back together. `from` and `to` mean nothing for a straight segment.
    std::size_t source = 0;
    double from = 0, to = 1;
};

struct Graph
{
    std::vector<Point> vertices;
    std::vector<Edge> edges;
    std::vector<Cubic> sources; // the input segments, as they were given
};

// Finds the vertex at a point, or makes one. A grid of cells the size of the
// snap distance keeps the search local.
class VertexPool
{
public:
    explicit VertexPool(std::vector<Point>& points) : points_(points) {}

    std::size_t at(Point p)
    {
        const double cx = std::floor(p.x / kSnap), cy = std::floor(p.y / kSnap);
        for (const double dx : {-1.0, 0.0, 1.0})
            for (const double dy : {-1.0, 0.0, 1.0})
                if (const auto cell = cells_.find({cx + dx, cy + dy}); cell != cells_.end())
                    for (const std::size_t v : cell->second)
                        if (distance(points_[v], p) <= kSnap)
                            return v;
        points_.push_back(p);
        cells_[{cx, cy}].push_back(points_.size() - 1);
        return points_.size() - 1;
    }

private:
    std::vector<Point>& points_;
    std::map<std::pair<double, double>, std::vector<std::size_t>> cells_;
};
} // namespace boolean
