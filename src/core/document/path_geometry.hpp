#pragma once
#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <vector>
#include "core/document/path.hpp"
#include "core/geometry/affine.hpp"
#include "core/geometry/bezier.hpp"
#include "core/geometry/bounds.hpp"

// Measuring and moving paths. Pure functions of a Path; no document, no UI.

// How close to straight the flattened curve is kept, in document units.
inline constexpr double kFlattenTolerance = 0.05;

// The path as a polyline. A closed path ends on its first point again. An empty
// path gives no points, a single anchor gives that one point.
inline std::vector<Point> flatten(const Path& path, double tolerance = kFlattenTolerance)
{
    std::vector<Point> out;
    if (path.anchors.empty())
        return out;
    out.push_back(path.anchors[0].pos);
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
    {
        const Cubic c = path.segment(i);
        if (c.isStraight())
            out.push_back(c.p3);
        else
            bezier::flattenInto(c, tolerance, out);
    }
    return out;
}

// The tight box of the curve (not of the anchors and handles), or nothing for an
// empty path.
inline std::optional<Bounds> pathBounds(const Path& path)
{
    if (path.anchors.empty())
        return std::nullopt;
    const Point p0 = path.anchors[0].pos;
    Bounds b{p0.x, p0.y, p0.x, p0.y};
    for (const Anchor& a : path.anchors)
        b = b.united(Bounds{a.pos.x, a.pos.y, a.pos.x, a.pos.y});
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
        b = b.united(bezier::bounds(path.segment(i)));
    return b;
}

// The path moved by `m`: anchors as points, handles as vectors.
inline Path transformed(const Path& path, const Affine& m)
{
    Path out = path;
    const double scale = std::sqrt(std::fabs(m.a * m.d - m.b * m.c)); // corner radii grow with the shape
    for (Anchor& a : out.anchors)
    {
        a.radius *= scale;
        a.pos = m.apply(a.pos);
        a.in = m.applyVector(a.in);
        a.out = m.applyVector(a.out);
    }
    return out;
}

// The shortest distance from `p` to the drawn line of the path (the closing
// segment only for a closed one). Infinity for an empty path.
inline double distanceToPath(const Path& path, Point p)
{
    const std::vector<Point> pts = flatten(path);
    if (pts.empty())
        return std::numeric_limits<double>::infinity();
    if (pts.size() == 1)
        return distance(p, pts[0]);
    double best = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i + 1 < pts.size(); ++i)
        best = std::min(best, bezier::distanceToSegment(p, pts[i], pts[i + 1]));
    return best;
}

// How many times the path winds around `p` (counter-clockwise positive, in
// y-down screen terms whatever sign that gives). An open path is closed for this,
// the way fills treat it everywhere. Fewer than three points enclose nothing: 0.
inline int windingNumber(const Path& path, Point p)
{
    const std::vector<Point> pts = flatten(path);
    if (pts.size() < 3)
        return 0;
    int winding = 0;
    for (std::size_t i = 0; i < pts.size(); ++i)
    {
        const Point a = pts[i], b = pts[(i + 1) % pts.size()];
        const double cross = (b.x - a.x) * (p.y - a.y) - (p.x - a.x) * (b.y - a.y);
        if (a.y <= p.y)
        {
            if (b.y > p.y && cross > 0)
                ++winding;
        }
        else if (b.y <= p.y && cross < 0)
            --winding;
    }
    return winding;
}

// Whether `p` is inside the filled area of one path, by the non-zero winding rule.
inline bool pathContains(const Path& path, Point p)
{
    return windingNumber(path, p) != 0;
}

// Whether the segment a-b touches the box (an end inside, or a crossing of a side).
inline bool segmentTouchesBounds(Point a, Point b, const Bounds& r)
{
    if (r.contains(a) || r.contains(b))
        return true;
    auto crosses = [](Point p, Point q, Point s, Point t)
    {
        auto side = [](Point u, Point v, Point w) { return (v.x - u.x) * (w.y - u.y) - (v.y - u.y) * (w.x - u.x); };
        const double d1 = side(p, q, s), d2 = side(p, q, t), d3 = side(s, t, p), d4 = side(s, t, q);
        return ((d1 > 0) != (d2 > 0)) && ((d3 > 0) != (d4 > 0));
    };
    const Point tl{r.x0, r.y0}, tr{r.x1, r.y0}, br{r.x1, r.y1}, bl{r.x0, r.y1};
    return crosses(a, b, tl, tr) || crosses(a, b, tr, br) || crosses(a, b, br, bl) || crosses(a, b, bl, tl);
}

// Whether the drawn line of the path touches the box.
inline bool pathTouchesBounds(const Path& path, const Bounds& r)
{
    const std::vector<Point> pts = flatten(path);
    if (pts.size() == 1)
        return r.contains(pts[0]);
    for (std::size_t i = 0; i + 1 < pts.size(); ++i)
        if (segmentTouchesBounds(pts[i], pts[i + 1], r))
            return true;
    return false;
}


// ---- several paths drawn as one shape (a compound path) ----

// The tight box of all the paths, or nothing when none has an anchor.
inline std::optional<Bounds> pathsBounds(const std::vector<Path>& paths)
{
    std::optional<Bounds> all;
    for (const Path& p : paths)
        if (const auto b = pathBounds(p))
            all = all ? all->united(*b) : *b;
    return all;
}

// Every path moved by `m`.
inline std::vector<Path> transformed(const std::vector<Path>& paths, const Affine& m)
{
    std::vector<Path> out;
    out.reserve(paths.size());
    for (const Path& p : paths)
        out.push_back(transformed(p, m));
    return out;
}

// The shortest distance from `p` to the drawn line of any of the paths.
inline double distanceToPaths(const std::vector<Path>& paths, Point p)
{
    double best = std::numeric_limits<double>::infinity();
    for (const Path& path : paths)
        best = std::min(best, distanceToPath(path, p));
    return best;
}

// Whether `p` is inside the filled area of the paths taken together. The winding
// numbers of all the paths are added, so a path inside another one cuts a hole
// when it runs the other way (non-zero) or always (even-odd; the parity of the
// total winding is the parity of the crossings).
inline bool pathsContain(const std::vector<Path>& paths, ShapeFillRule rule, Point p)
{
    int total = 0;
    for (const Path& path : paths)
        total += windingNumber(path, p);
    return rule == ShapeFillRule::EvenOdd ? (total % 2) != 0 : total != 0;
}

// Whether the drawn line of any of the paths touches the box.
inline bool pathsTouchBounds(const std::vector<Path>& paths, const Bounds& r)
{
    for (const Path& p : paths)
        if (pathTouchesBounds(p, r))
            return true;
    return false;
}
