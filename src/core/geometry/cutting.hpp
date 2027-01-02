#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>
#include "core/geometry/bezier.hpp"
#include "core/geometry/shape_geometry.hpp"
#include "core/geometry/stroke_outline.hpp"
#include "core/ops/outline_ops.hpp"

// The geometry behind the Eraser, Path Eraser and Knife.
namespace cutting
{
// The area a round nib of this width covers along `path`.
inline std::optional<std::vector<Path>> swept(const Path& path, double width)
{
    ShapeStyle pen;
    pen.strokeWidth = static_cast<float>(width);
    pen.cap = StrokeCap::Round;
    pen.join = StrokeJoin::Round;
    pen.dash = 0;
    return stroke::outline({path}, pen);
}

// Closed contours sorted into separate pieces: each outline with its holes.
inline std::vector<std::vector<Path>> islands(const std::vector<Path>& contours)
{
    struct Contour
    {
        const Path* path;
        std::vector<Point> points;
        double area;
    };
    std::vector<Contour> all;
    for (const Path& p : contours)
    {
        std::vector<Point> points = selops::detail::sampled(p);
        const double area = selops::detail::winding(points);
        all.push_back({&p, std::move(points), area});
    }
    std::sort(all.begin(), all.end(), [](const Contour& a, const Contour& b) { return std::abs(a.area) > std::abs(b.area); });
    std::vector<std::vector<Path>> out;
    std::vector<const Contour*> outers;
    for (const Contour& c : all)
    {
        const bool hole = !outers.empty() && (c.area < 0) != (outers.front()->area < 0);
        std::size_t owner = outers.size();
        for (std::size_t i = outers.size(); hole && i-- > 0;) // the smallest first
            if (selops::detail::inside(c.points.front(), outers[i]->points))
            {
                owner = i;
                break;
            }
        if (owner < outers.size())
            out[owner].push_back(*c.path);
        else
        {
            outers.push_back(&c);
            out.push_back({*c.path});
        }
    }
    return out;
}

// What is left of a path after taking away everything within `radius` of `nib`.
// Nothing when the nib does not reach it. The kept curves do not change shape.
inline std::optional<std::vector<Path>> trim(const Path& path, const Path& nib, double radius)
{
    const auto erased = [&](Point p) {
        for (std::size_t i = 0; i < nib.segmentCount(); ++i)
            if (bezier::nearest(nib.segment(i), p).distance <= radius)
                return true;
        return false;
    };
    std::vector<Path> out;
    Path run;
    bool hit = false, startKept = false, endKept = false;
    const auto flush = [&] {
        if (run.anchors.size() >= 2)
            out.push_back(std::move(run));
        run = Path{};
    };
    const auto keep = [&](const Cubic& c) {
        if (run.anchors.empty())
            run.anchors.push_back(Anchor{c.p0, {}, {}, false});
        run.anchors.back().out = c.p1 - c.p0;
        run.anchors.push_back(Anchor{c.p3, c.p2 - c.p3, {}, false});
    };
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
    {
        const Cubic c = path.segment(i);
        const double rough = distance(c.p0, c.p1) + distance(c.p1, c.p2) + distance(c.p2, c.p3);
        const int steps = std::clamp(static_cast<int>(rough / std::max(radius * 0.25, 0.1)), 8, 2000);
        double from = 0;
        bool gone = erased(c.p0);
        if (i == 0)
            startKept = !gone;
        hit = hit || gone;
        for (int k = 1; k <= steps; ++k)
        {
            const double t = static_cast<double>(k) / steps;
            if (erased(c.at(t)) == gone)
                continue;
            double a = static_cast<double>(k - 1) / steps, b = t;
            for (int n = 0; n < 30; ++n) // where it changes
                (erased(c.at((a + b) / 2)) == gone ? a : b) = (a + b) / 2;
            if (!gone)
            {
                keep(bezier::piece(c, from, a));
                flush();
            }
            from = b;
            gone = !gone;
            hit = true;
        }
        if (!gone)
            keep(from == 0 ? c : bezier::piece(c, from, 1));
        endKept = !gone;
    }
    flush();
    if (!hit)
        return std::nullopt;
    // A closed path goes on through its start.
    if (path.closed && startKept && endKept && out.size() > 1)
    {
        Path joined = std::move(out.back());
        out.pop_back();
        joined.anchors.back().out = out.front().anchors.front().out;
        joined.anchors.insert(joined.anchors.end(), out.front().anchors.begin() + 1, out.front().anchors.end());
        out.front() = std::move(joined);
    }
    return out;
}
} // namespace cutting
