#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>
#include "core/geometry/bounds.hpp"
#include "core/geometry/point.hpp"

// Snapping: pulling a point (or the edges of a box being moved) to the nearest thing
// worth lining up with, when it is within a tolerance. Pure maths; the document side
// (which things are worth it) is in core/document/snap_targets.hpp.

// What snapping does, set in the View menu and handed to the tools.
struct SnapSettings
{
    bool enabled = false;
    bool guides = true; // snap to the document's guides
    double grid = 0;    // snap to a grid of this spacing (document units); 0 for none
    bool previewBounds = false; // a shape's box includes its stroke
};

// Where a position can snap to. `xs` and `ys` are lines (a vertical line at x, a
// horizontal one at y): edges, centers, guides, the x or y of an anchor. `points` are
// anchors, which take the pointer on both axes at once. Keep xs and ys sorted
// (sortTargets) before snapping.
struct SnapTargets
{
    std::vector<double> xs, ys;
    std::vector<Point> points;
    double grid = 0;
};

inline void sortTargets(SnapTargets& t)
{
    for (std::vector<double>* v : {&t.xs, &t.ys})
    {
        std::sort(v->begin(), v->end());
        v->erase(std::unique(v->begin(), v->end()), v->end());
    }
}

// A line that was snapped to (drawn as a temporary alignment line), and the point
// when it was a point that was snapped to.
struct SnapMark
{
    bool vertical = false;
    double pos = 0;
    std::optional<Point> at;
    friend bool operator==(const SnapMark&, const SnapMark&) = default;
};

struct SnapResult
{
    Point p;
    std::vector<SnapMark> marks;
};

namespace snap_detail
{
// The sorted line nearest to v, within tol.
inline std::optional<double> nearest(double v, const std::vector<double>& sorted, double tol)
{
    if (sorted.empty())
        return std::nullopt;
    const auto it = std::lower_bound(sorted.begin(), sorted.end(), v);
    std::optional<double> best;
    double bestDist = tol;
    for (auto c : {it == sorted.begin() ? sorted.end() : it - 1, it})
        if (c != sorted.end() && std::fabs(*c - v) <= bestDist)
        {
            bestDist = std::fabs(*c - v);
            best = *c;
        }
    return best;
}

// The nearest of the lines and the grid (a line wins a tie).
inline std::optional<double> onAxis(double v, const std::vector<double>& lines, double grid, double tol)
{
    std::optional<double> best = nearest(v, lines, tol);
    if (grid > 0)
    {
        const double g = std::round(v / grid) * grid;
        if (std::fabs(g - v) <= tol && (!best || std::fabs(g - v) < std::fabs(*best - v)))
            best = g;
    }
    return best;
}
} // namespace snap_detail

// Snaps a point: to the nearest anchor within tol if there is one (both axes), else
// each axis to its nearest line or grid line.
inline SnapResult snapPoint(Point p, const SnapTargets& t, double tol)
{
    SnapResult r{p, {}};
    const Point* nearestPoint = nullptr;
    double best = tol;
    for (const Point& q : t.points)
        if (const double d = distance(p, q); d <= best)
        {
            best = d;
            nearestPoint = &q;
        }
    if (nearestPoint)
    {
        r.p = *nearestPoint;
        r.marks = {{true, nearestPoint->x, *nearestPoint}, {false, nearestPoint->y, std::nullopt}};
        return r;
    }
    if (const auto x = snap_detail::onAxis(p.x, t.xs, t.grid, tol))
    {
        r.p.x = *x;
        r.marks.push_back({true, *x, std::nullopt});
    }
    if (const auto y = snap_detail::onAxis(p.y, t.ys, t.grid, tol))
    {
        r.p.y = *y;
        r.marks.push_back({false, *y, std::nullopt});
    }
    return r;
}

// How much to move a box (already at its wanted place) so that its left, middle or
// right edge lines up with a vertical line, and its top, middle or bottom with a
// horizontal one: the closest such pair on each axis within tol. The grid pulls the
// left and top edges only.
struct BoxSnap
{
    Point delta;
    std::vector<SnapMark> marks;
};

inline BoxSnap snapBox(const Bounds& box, const SnapTargets& t, double tol)
{
    BoxSnap out{{0, 0}, {}};
    const auto axis = [&](double lo, double hi, const std::vector<double>& lines, double grid, bool vertical, double& shift)
    {
        std::optional<double> bestLine;
        double bestMove = tol * 2;
        const double mid = (lo + hi) / 2;
        for (double edge : {lo, mid, hi})
            if (const auto c = snap_detail::onAxis(edge, lines, edge == lo ? grid : 0.0, tol))
                if (std::fabs(*c - edge) < std::fabs(bestMove))
                {
                    bestMove = *c - edge;
                    bestLine = c; // the optional itself
                }
        if (bestLine)
        {
            shift = bestMove;
            out.marks.push_back({vertical, *bestLine, std::nullopt});
        }
    };
    axis(box.x0, box.x1, t.xs, t.grid, true, out.delta.x);
    axis(box.y0, box.y1, t.ys, t.grid, false, out.delta.y);
    return out;
}
