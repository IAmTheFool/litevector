#pragma once
#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>
#include "core/document/shape.hpp"
#include "core/geometry/path_offset.hpp"

// Offsetting one path of a shape, knowing which side of it is filled. Used by
// Offset Path and by inside and outside stroke alignment.
namespace selops::detail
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

// Path `i` of `paths` moved by `amount`: for a closed path a positive amount
// grows the filled area. Nothing when it shrinks away.
inline std::optional<Path> offsetOne(const std::vector<Path>& paths, std::size_t i, double amount, StrokeJoin join,
                                     float miterLimit)
{
    const auto kind = join == StrokeJoin::Round   ? pathoffset::Join::Round
                      : join == StrokeJoin::Bevel ? pathoffset::Join::Bevel
                                                  : pathoffset::Join::Miter;
    const Path& path = paths[i];
    double d = amount;
    if (path.closed && path.anchors.size() > 1)
    {
        const std::vector<Point> own = sampled(path);
        std::size_t around = 0;
        for (std::size_t k = 0; k < paths.size(); ++k)
            if (k != i && paths[k].closed && paths[k].segmentCount() > 0 &&
                inside(path.anchors[0].pos, sampled(paths[k])))
                ++around;
        if ((winding(own) < 0) != (around % 2 == 1))
            d = -d;
    }
    Path next = pathoffset::offset(path, d, kind, static_cast<double>(miterLimit));
    const bool shrinking = path.closed && d * winding(sampled(path)) < 0;
    if (next.anchors.empty() || (shrinking && collapsed(next, path, std::fabs(d))))
        return std::nullopt;
    return next;
}
} // namespace selops::detail
