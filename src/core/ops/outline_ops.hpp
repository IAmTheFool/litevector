#pragma once
#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/path_offset.hpp"

// Object > Simplify and Offset Path, on the selected shapes. Each is one undo step.
namespace selops
{
struct SimplifyResult
{
    std::size_t before = 0, after = 0; // anchors
};

inline SimplifyResult simplify(Drawing& d, const Selection& sel, double tolerance)
{
    SimplifyResult result;
    std::vector<Shape> changed;
    for (NodeId id : structure::editableShapes(d.document(), sel.shapeIds(d.document())))
    {
        Shape s = *d.find(id);
        bool shorter = false;
        for (Path& path : s.subpaths)
        {
            const Path drawn = livecorner::rounded(path); // what is seen is what is simplified
            result.before += drawn.anchors.size();
            Path next = pathsimplify::simplify(drawn, tolerance);
            shorter = shorter || next.anchors.size() < drawn.anchors.size();
            path = std::move(next);
            result.after += path.anchors.size();
        }
        if (shorter)
        {
            s.live.reset();
            changed.push_back(std::move(s));
        }
    }
    if (!changed.empty())
        d.replaceShapes(changed);
    return result;
}

namespace detail
{
inline std::vector<Point> sampled(const Path& path)
{
    std::vector<Point> out;
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
    {
        const Cubic c = path.segment(i);
        for (int k = 0; k < 16; ++k)
            out.push_back(c.at(k / 16.0));
    }
    return out;
}

// Twice the area inside the outline: positive when it runs clockwise on screen.
inline double winding(const std::vector<Point>& p)
{
    double sum = 0;
    for (std::size_t i = 0; i < p.size(); ++i)
        sum += pathoffset::detail::cross(p[i], p[(i + 1) % p.size()]);
    return sum;
}

inline bool inside(Point q, const std::vector<Point>& p)
{
    bool in = false;
    for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
        if ((p[i].y > q.y) != (p[j].y > q.y) && q.x < (p[j].x - p[i].x) * (q.y - p[i].y) / (p[j].y - p[i].y) + p[i].x)
            in = !in;
    return in;
}

// Shrunk past nothing, the offset turns inside out and runs too close to the
// original: most of it, then, is nearer than the distance asked for. Judged from
// a few hundred points against straight pieces of the original: exact enough, and
// quick on a heavy path.
inline bool collapsed(const Path& result, const Path& source, double distanceAsked)
{
    const std::vector<Point> points = sampled(result), outline = sampled(source);
    const std::size_t stride = std::max<std::size_t>(1, points.size() / 200);
    std::size_t looked = 0, tooNear = 0;
    for (std::size_t i = 0; i < points.size(); i += stride, ++looked)
        for (std::size_t k = 0; k < outline.size(); ++k)
            if (bezier::distanceToSegment(points[i], outline[k], outline[(k + 1) % outline.size()]) < distanceAsked * 0.9)
            {
                ++tooNear;
                break;
            }
    return tooNear * 2 > looked;
}

// The offset of one shape. For closed paths a positive distance grows the filled
// area: outlines move outwards and holes (a path inside another) shrink.
inline std::vector<Path> offsetPaths(const Shape& s, double amount)
{
    const auto kind = s.style.join == StrokeJoin::Round   ? pathoffset::Join::Round
                      : s.style.join == StrokeJoin::Bevel ? pathoffset::Join::Bevel
                                                        : pathoffset::Join::Miter;
    std::vector<Path> out;
    for (std::size_t i = 0; i < s.subpaths.size(); ++i)
    {
        const Path& path = s.subpaths[i];
        double d = amount;
        if (path.closed && path.anchors.size() > 1)
        {
            const std::vector<Point> own = sampled(path);
            std::size_t around = 0;
            for (std::size_t k = 0; k < s.subpaths.size(); ++k)
                if (k != i && s.subpaths[k].closed && s.subpaths[k].segmentCount() > 0 &&
                    inside(path.anchors[0].pos, sampled(s.subpaths[k])))
                    ++around;
            if ((winding(own) < 0) != (around % 2 == 1))
                d = -d;
        }
        Path next = pathoffset::offset(path, d, kind, static_cast<double>(s.style.miterLimit));
        const bool shrinking = path.closed && d * winding(sampled(path)) < 0;
        if (!next.anchors.empty() && !(shrinking && collapsed(next, path, std::fabs(d))))
            out.push_back(std::move(next));
    }
    return out;
}
} // namespace detail

// Adds the offset of each selected shape, with its look, and selects the new ones.
// Outwards (positive) they go just under the original, so they read as a border;
// inwards just over it. Returns how many were made.
inline std::size_t offsetShapes(Drawing& d, Selection& sel, double amount)
{
    if (amount == 0)
        return 0;
    std::vector<Placed> added;
    for (NodeId id : structure::editableShapes(d.document(), sel.shapeIds(d.document())))
    {
        Shape s = *d.find(id);
        s.subpaths = livecorner::rounded(s.subpaths);
        s.subpaths = detail::offsetPaths(s, amount);
        s.live.reset();
        s.clipping = false; // the new outline is never a mask
        if (!s.subpaths.empty())
            added.push_back(Placed{id, amount < 0, std::move(s)});
    }
    if (added.empty())
        return 0;
    const std::vector<NodeId> made = d.insertBeside({}, std::move(added));
    sel.set(made);
    sel.clearAnchors();
    return made.size();
}
} // namespace selops
