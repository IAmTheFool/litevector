#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>
#include "core/geometry/boolean/classify.hpp"
#include "core/geometry/boolean/curve_point.hpp"

// Turns the boundary edges of a result back into closed paths.
namespace boolean
{
namespace detail
{
// One edge of a loop, in the direction it is traced.
struct Step
{
    Cubic c;
    std::size_t from = 0, to = 0; // vertices
    std::size_t source = 0;
    double t0 = 0, t1 = 0; // on the source; t0 > t1 when traced against it
};

inline std::vector<Step> steps(const Graph& g, const std::vector<BoundaryEdge>& kept)
{
    std::vector<Step> out;
    for (const BoundaryEdge& k : kept)
    {
        const Edge& e = g.edges[k.edge];
        if (k.reversed)
            out.push_back({{e.c.p3, e.c.p2, e.c.p1, e.c.p0}, e.v1, e.v0, e.source, e.to, e.from});
        else
            out.push_back({e.c, e.v0, e.v1, e.source, e.from, e.to});
    }
    return out;
}

// The direction in which a step leaves its first vertex, judged a little way
// along so that curves tangent there still differ.
inline double heading(const Cubic& c)
{
    const Point d = evenSpeed(c).at(0.05) - c.p0;
    return std::atan2(d.y, d.x);
}

// Walks the steps into loops. Where there is a choice it turns as sharply as it
// can towards the result, and a loop is cut off as soon as the walk comes back
// to a vertex, so none passes through a vertex twice.
inline std::vector<std::vector<Step>> loops(const std::vector<Step>& all, std::size_t vertices)
{
    std::vector<std::vector<std::size_t>> leaving(vertices);
    for (std::size_t i = 0; i < all.size(); ++i)
        leaving[all[i].from].push_back(i);
    std::vector<bool> used(all.size());
    std::vector<std::vector<Step>> out;
    constexpr double kTurn = 2 * std::numbers::pi;
    for (std::size_t first = 0; first < all.size(); ++first)
    {
        if (used[first])
            continue;
        used[first] = true;
        std::vector<Step> walk{all[first]};
        while (!walk.empty())
        {
            const Step& last = walk.back();
            const auto back = std::find_if(walk.begin(), walk.end(),
                                           [&](const Step& s) { return s.from == last.to; });
            if (back != walk.end())
            {
                out.emplace_back(back, walk.end());
                walk.erase(back, walk.end());
                continue;
            }
            const Cubic arriving{last.c.p3, last.c.p2, last.c.p1, last.c.p0};
            const double from = heading(arriving);
            std::size_t best = all.size();
            double bestTurn = 2 * kTurn;
            for (const std::size_t i : leaving[last.to])
            {
                if (used[i])
                    continue;
                double turn = std::fmod(from - heading(all[i].c) + 2 * kTurn, kTurn);
                if (turn <= 0.0)
                    turn = kTurn;
                if (turn < bestTurn)
                {
                    best = i;
                    bestTurn = turn;
                }
            }
            if (best == all.size())
                break; // cannot happen when the boundary closes
            used[best] = true;
            walk.push_back(all[best]);
        }
    }
    return out;
}

// Whether two straight steps continue one line.
inline bool inLine(const Step& a, const Step& b)
{
    const Point u = a.c.p3 - a.c.p0, v = b.c.p3 - b.c.p0;
    return dot(u, v) > 0 && bezier::distanceToSegment(a.c.p3, a.c.p0, b.c.p3) <= 1e-9 * (length(u) + length(v));
}

// Makes one step of `a` and the `b` after it, if they are parts of one input
// curve or of one straight line.
inline bool join(const std::vector<Cubic>& sources, Step& a, const Step& b)
{
    if (a.c.isStraight() && b.c.isStraight())
    {
        if (!inLine(a, b))
            return false;
        a.c = {a.c.p0, a.c.p0, b.c.p3, b.c.p3};
        a.to = b.to;
        return true;
    }
    const bool forward = a.t1 > a.t0;
    if (a.source != b.source || forward != (b.t1 > b.t0) || std::fabs(a.t1 - b.t0) > geom::kSameParam)
        return false;
    // Cut again from the input curve: it is more exact than gluing the pieces.
    const Cubic part = bezier::piece(sources[a.source], std::min(a.t0, b.t1), std::max(a.t0, b.t1));
    const Cubic turned = forward ? part : Cubic{part.p3, part.p2, part.p1, part.p0};
    const Point d0 = a.c.p0 - turned.p0, d1 = b.c.p3 - turned.p3;
    a.c = {a.c.p0, turned.p1 + d0, turned.p2 + d1, b.c.p3};
    a.to = b.to;
    a.t1 = b.t1;
    return true;
}

inline void simplify(const std::vector<Cubic>& sources, std::vector<Step>& loop)
{
    std::vector<Step> out;
    for (const Step& s : loop)
        if (out.empty() || !join(sources, out.back(), s))
            out.push_back(s);
    // The walk may have started in the middle of a curve.
    while (out.size() > 2 && join(sources, out.back(), out.front()))
        out.erase(out.begin());
    loop = std::move(out);
}

inline Path toPath(std::vector<Step> loop)
{
    // A closed path needs two anchors to have any segment.
    if (loop.size() == 1)
    {
        const Cubic whole = loop.front().c;
        loop.front().c = bezier::piece(whole, 0.0, 0.5);
        loop.push_back(loop.front());
        loop.back().c = bezier::piece(whole, 0.5, 1.0);
    }
    Path path;
    path.closed = true;
    for (std::size_t i = 0; i < loop.size(); ++i)
    {
        const Cubic &c = loop[i].c, &before = loop[(i + loop.size() - 1) % loop.size()].c;
        Anchor a{c.p0, before.p2 - before.p3, c.p1 - c.p0, false};
        const double in = length(a.in), out = length(a.out);
        a.smooth = in > 0 && out > 0 && dot(a.in, a.out) < -0.9999 * in * out;
        path.anchors.push_back(a);
    }
    return path;
}

// Whether a loop holds next to no area for its length.
inline bool sliver(const std::vector<Step>& loop)
{
    double area = 0, around = 0;
    const Point origin = loop.front().c.p0;
    for (const Step& s : loop)
    {
        const Cubic even = evenSpeed(s.c);
        Point last = s.c.p0 - origin;
        for (int i = 1; i <= 16; ++i)
        {
            const Point next = even.at(i / 16.0) - origin;
            area += last.x * next.y - next.x * last.y;
            around += distance(last, next);
            last = next;
        }
    }
    return std::fabs(area) / 2 <= 1e-9 * around * around;
}
} // namespace detail

// The closed paths that trace the boundary. Outlines and holes run opposite
// ways, so the result fills the same under either fill rule.
inline std::vector<Path> rebuild(const Graph& g, const std::vector<BoundaryEdge>& kept)
{
    std::vector<Path> out;
    for (std::vector<detail::Step>& loop : detail::loops(detail::steps(g, kept), g.vertices.size()))
    {
        detail::simplify(g.sources, loop);
        if (!detail::sliver(loop))
            out.push_back(detail::toPath(std::move(loop)));
    }
    return out;
}
} // namespace boolean
