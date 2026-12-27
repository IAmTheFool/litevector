#pragma once
#include <random>
#include <vector>
#include "boolean_oracle.hpp"
#include <algorithm>
#include "core/geometry/boolean/classify.hpp"
#include "core/geometry/boolean/split.hpp"

// What must hold for any graph, judged from the graph and the inputs alone.
namespace oracle
{
// Every outline that reaches a vertex leaves it again, so for each operand the
// windings in and out of each vertex balance. A lost or doubled edge breaks it.
inline int unbalancedVertices(const boolean::Graph& g)
{
    std::vector<int> a(g.vertices.size()), b(g.vertices.size());
    for (const boolean::Edge& e : g.edges)
    {
        a[e.v0] += e.windA;
        a[e.v1] -= e.windA;
        b[e.v0] += e.windB;
        b[e.v1] -= e.windB;
    }
    int bad = 0;
    for (std::size_t v = 0; v < g.vertices.size(); ++v)
        if (a[v] != 0 || b[v] != 0)
            ++bad;
    return bad;
}

// Random points where the winding number read from the graph differs from the
// one read from the inputs.
inline Verdict judgeGraph(const BooleanOperand& a, const BooleanOperand& b, const boolean::Graph& g,
                          int samples = 300)
{
    std::optional<Bounds> box;
    for (const std::vector<Path>* set : {&a.paths, &b.paths})
        for (const Path& p : *set)
            box = unitedBounds(box, pathBounds(p));
    Verdict verdict;
    if (!box)
        return verdict;
    const double extent = std::max(box->width(), box->height());
    const Polygons pa = polygons(a.paths, extent * 1e-4), pb = polygons(b.paths, extent * 1e-4);
    std::vector<std::vector<Point>> lines;
    for (const boolean::Edge& e : g.edges)
    {
        std::vector<Point> pts;
        for (int i = 0; i <= 64; ++i)
            pts.push_back(boolean::evenSpeed(e.c).at(i / 64.0));
        lines.push_back(pts);
    }
    std::mt19937 rng(3);
    std::uniform_real_distribution<double> x(box->x0, box->x1), y(box->y0, box->y1);
    for (int i = 0; i < samples * 4 && verdict.sampled < samples; ++i)
    {
        const Point p{x(rng), y(rng)};
        if (nearEdge(pa, p, extent * 5e-3) || nearEdge(pb, p, extent * 5e-3))
            continue;
        ++verdict.sampled;
        int wa = 0, wb = 0;
        for (std::size_t k = 0; k < lines.size(); ++k)
            for (std::size_t j = 0; j + 1 < lines[k].size(); ++j)
            {
                const Point s = lines[k][j], t = lines[k][j + 1];
                if ((s.y <= p.y) != (t.y <= p.y) && s.x + (p.y - s.y) * (t.x - s.x) / (t.y - s.y) > p.x)
                {
                    const int dir = t.y > s.y ? 1 : -1;
                    wa += dir * g.edges[k].windA;
                    wb += dir * g.edges[k].windB;
                }
            }
        if (wa != winding(pa, p) || wb != winding(pb, p))
            ++verdict.wrong;
    }
    return verdict;
}

// Whether q passes from one side of p to the other. Both are monotone edges.
// Judged at points of q that are clearly off p and have their closest point
// inside it, so a shared vertex or a tangency is not taken for a crossing.
inline bool passesThrough(const Cubic& p, const Cubic& q)
{
    const Cubic ep = boolean::evenSpeed(p), eq = boolean::evenSpeed(q);
    constexpr int kSteps = 100;
    int last = 0;
    for (int k = 0; k <= kSteps; ++k)
    {
        const Point at = eq.at(static_cast<double>(k) / kSteps);
        const boolean::Pair near_ = boolean::closestOnCurve(ep, at);
        if (near_.t <= 0.0 || near_.t >= 1.0 || near_.gap > 0.5)
        {
            last = 0; // nothing to compare across a break
            continue;
        }
        if (near_.gap < 1e-5)
            continue;
        const Point along = boolean::derivative(ep, near_.t), away = at - ep.at(near_.t);
        const int side = along.x * away.y - along.y * away.x > 0 ? 1 : -1;
        if (last != 0 && side != last)
            return true;
        last = side;
    }
    return false;
}

// Whether a stretch of q lies on p: its middle and both quarters are on it.
inline bool runsOn(const Cubic& p, const Cubic& q)
{
    const Cubic ep = boolean::evenSpeed(p), eq = boolean::evenSpeed(q);
    int on = 0;
    for (const double t : {0.25, 0.5, 0.75})
    {
        const boolean::Pair near_ = boolean::closestOnCurve(ep, eq.at(t));
        on += near_.gap < 1e-9 && near_.t > 0.0 && near_.t < 1.0 ? 1 : 0;
    }
    return on == 3;
}

// Pairs of edges that still cross, or run along each other.
inline int crossings(const boolean::Graph& g)
{
    int bad = 0;
    for (std::size_t i = 0; i < g.edges.size(); ++i)
        for (std::size_t j = i + 1; j < g.edges.size(); ++j)
        {
            const Cubic &p = g.edges[i].c, &q = g.edges[j].c;
            if (bezier::bounds(p).expanded(1.0).intersects(bezier::bounds(q)) && (passesThrough(p, q) || runsOn(p, q) || runsOn(q, p)))
                ++bad;
        }
    return bad;
}
} // namespace oracle

namespace oracle
{
// Every vertex is left as often as it is reached by the boundary. A single edge
// with a wrong winding beside it breaks this, however thin the shapes are.
inline int openVertices(const boolean::Graph& g, const std::vector<boolean::BoundaryEdge>& kept)
{
    std::vector<int> balance(g.vertices.size());
    for (const boolean::BoundaryEdge& k : kept)
    {
        const boolean::Edge& e = g.edges[k.edge];
        balance[e.v0] += k.reversed ? -1 : 1;
        balance[e.v1] -= k.reversed ? -1 : 1;
    }
    return static_cast<int>(std::count_if(balance.begin(), balance.end(), [](int n) { return n != 0; }));
}

// Random points where the boundary does not wind exactly once around the
// result, and not at all around the rest.
inline Verdict judgeBoundary(const BooleanOperand& a, const BooleanOperand& b, BooleanOp op,
                             const boolean::Graph& g, const std::vector<boolean::BoundaryEdge>& kept,
                             int samples = 300)
{
    std::optional<Bounds> box;
    for (const std::vector<Path>* set : {&a.paths, &b.paths})
        for (const Path& p : *set)
            box = unitedBounds(box, pathBounds(p));
    Verdict verdict;
    if (!box)
        return verdict;
    const double extent = std::max(box->width(), box->height());
    const Polygons pa = polygons(a.paths, extent * 1e-4), pb = polygons(b.paths, extent * 1e-4);
    std::vector<std::vector<Point>> lines;
    for (const boolean::BoundaryEdge& k : kept)
    {
        std::vector<Point> pts;
        for (int i = 0; i <= 64; ++i)
            pts.push_back(boolean::evenSpeed(g.edges[k.edge].c).at((k.reversed ? 64 - i : i) / 64.0));
        lines.push_back(pts);
    }
    std::mt19937 rng(5);
    std::uniform_real_distribution<double> x(box->x0, box->x1), y(box->y0, box->y1);
    for (int i = 0; i < samples * 4 && verdict.sampled < samples; ++i)
    {
        const Point p{x(rng), y(rng)};
        if (nearEdge(pa, p, extent * 5e-3) || nearEdge(pb, p, extent * 5e-3))
            continue;
        ++verdict.sampled;
        int w = 0;
        for (const std::vector<Point>& pts : lines)
            for (std::size_t j = 0; j + 1 < pts.size(); ++j)
                if ((pts[j].y <= p.y) != (pts[j + 1].y <= p.y) &&
                    pts[j].x + (p.y - pts[j].y) * (pts[j + 1].x - pts[j].x) / (pts[j + 1].y - pts[j].y) > p.x)
                    w += pts[j + 1].y > pts[j].y ? 1 : -1;
        const bool want = boolean::combine(op, boolean::filled(winding(pa, p), a.fillRule),
                                           boolean::filled(winding(pb, p), b.fillRule));
        if (w != (want ? 1 : 0))
            ++verdict.wrong;
    }
    return verdict;
}
} // namespace oracle
