#pragma once
// A stroke as polygons: a quad along every piece of the flattened path, a wedge
// at every corner and a cap at every end, all turned the same way, so that a
// non-zero fill of them is their union. Works in pixel coordinates.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <utility>
#include <vector>
#include "core/document/path.hpp"
#include "core/document/shape.hpp"
#include "core/geometry/bezier.hpp"
#include "core/raster/coverage.hpp"

namespace raster
{
inline constexpr double kFlatness = 0.1; // pixels
inline constexpr double kMaxDashCount = 1e6;

struct Vertex
{
    Point at;
    bool corner = false; // an anchor of the path, which gets the stroke's join
};
struct Polyline
{
    std::vector<Vertex> points;
    bool closed = false; // then the last point is joined to the first
};

// `path` as straight pieces, every coordinate multiplied by `scale`.
inline Polyline flattened(const Path& path, double scale)
{
    Polyline out{{}, path.closed};
    if (path.anchors.empty())
        return out;
    out.points.push_back({path.anchors.front().pos * scale, true});
    std::vector<Point> pts;
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
    {
        const Cubic c = path.segment(i);
        pts.clear();
        if (c.isStraight())
            pts.push_back(c.p3 * scale);
        else
            bezier::flattenInto(Cubic{c.p0 * scale, c.p1 * scale, c.p2 * scale, c.p3 * scale}, kFlatness, pts);
        for (std::size_t k = 0; k < pts.size(); ++k)
            if (distance(pts[k], out.points.back().at) > 1e-9)
                out.points.push_back({pts[k], k + 1 == pts.size()});
            else if (k + 1 == pts.size())
                out.points.back().corner = true;
    }
    if (out.closed && out.points.size() > 1 && distance(out.points.front().at, out.points.back().at) <= 1e-9)
        out.points.pop_back();
    return out;
}

// The dashes of a line, each an open line. The pattern starts where it does.
inline std::vector<Polyline> dashed(const Polyline& line, double dash, double gap)
{
    std::vector<Vertex> points = line.points;
    if (line.closed && !points.empty())
        points.push_back(points.front());
    double total = 0;
    for (std::size_t i = 1; i < points.size(); ++i)
        total += distance(points[i - 1].at, points[i].at);
    if (!(dash + gap > 0) || total / (dash + gap) > kMaxDashCount)
        return {line}; // too fine to see: solid
    std::vector<Polyline> out;
    Polyline current;
    bool on = true;
    double left = dash;
    for (std::size_t i = 1; i < points.size(); ++i)
    {
        const Point a = points[i - 1].at, b = points[i].at;
        const double length = distance(a, b);
        double at = 0;
        while (at < length)
        {
            const double step = std::min(left, length - at);
            if (on)
            {
                if (current.points.empty())
                    current.points.push_back({lerp(a, b, at / length), false});
                const bool whole = at + step >= length;
                current.points.push_back({lerp(a, b, (at + step) / length), whole && points[i].corner});
            }
            at += step;
            left -= step;
            if (left > 1e-9)
                break;
            if (on && !current.points.empty())
                out.push_back(std::exchange(current, {}));
            on = !on;
            left = on ? dash : gap;
        }
    }
    if (!current.points.empty())
        out.push_back(std::move(current));
    return out;
}

class Stroker
{
public:
    Stroker(Area& out, const ShapeStyle& style, double width)
        : out_(out), join_(style.join), cap_(style.cap), miterLimit_(style.miterLimit), half_(width / 2)
    {
    }

    void add(const Polyline& line)
    {
        const std::size_t n = line.points.size();
        if (n < 2)
            return;
        const std::size_t pieces = line.closed ? n : n - 1;
        const auto direction = [&](std::size_t i)
        {
            const Point d = line.points[(i + 1) % n].at - line.points[i % n].at;
            const double len = length(d);
            return len > 0 ? d * (1.0 / len) : Point{1, 0};
        };
        for (std::size_t i = 0; i < pieces; ++i)
        {
            const Point a = line.points[i].at, b = line.points[(i + 1) % n].at, side = normal(direction(i));
            polygon({a + side, b + side, b - side, a - side});
        }
        for (std::size_t i = line.closed ? 0 : 1; i < (line.closed ? n : n - 1); ++i)
            join(line.points[i], direction((i + n - 1) % n), direction(i));
        if (!line.closed)
        {
            cap(line.points.front().at, -direction(0));
            cap(line.points.back().at, direction(n - 2));
        }
    }

private:
    Point normal(Point d) const { return Point{-d.y, d.x} * half_; }

    void polygon(std::vector<Point> p)
    {
        double twice = 0;
        for (std::size_t i = 1; i + 1 < p.size(); ++i)
        {
            const Point u = p[i] - p[0], v = p[i + 1] - p[0];
            twice += u.x * v.y - u.y * v.x;
        }
        if (twice < 0)
            std::reverse(p.begin(), p.end());
        out_.add(p);
    }

    // A slice of the disc at `center`, from `from` turning by `sweep` radians.
    void fan(Point center, Point from, double sweep)
    {
        const double most = 2 * std::acos(std::clamp(1 - kFlatness / half_, -1.0, 1.0));
        const double step = std::clamp(most, 0.01, std::numbers::pi / 4);
        const int n = std::max(1, static_cast<int>(std::ceil(std::fabs(sweep) / step)));
        std::vector<Point> p{center};
        for (int i = 0; i <= n; ++i)
        {
            const double a = sweep * i / n, c = std::cos(a), s = std::sin(a);
            p.push_back(center + Point{from.x * c - from.y * s, from.x * s + from.y * c});
        }
        polygon(std::move(p));
    }

    void join(const Vertex& v, Point in, Point after)
    {
        const double det = in.x * after.y - in.y * after.x, along = dot(in, after);
        const double turn = std::fabs(std::atan2(det, along));
        if (turn < 1e-6)
            return;
        const double sign = det > 0 ? -1.0 : 1.0; // the outer side
        const Point a = normal(in) * sign, b = normal(after) * sign;
        // Inside a curve the pieces only need their gap closed, unless it shows.
        const bool smoothBend = !v.corner && half_ * (1 - std::cos(turn / 2)) <= kFlatness;
        const bool round = !smoothBend && (join_ == StrokeJoin::Round || !v.corner);
        if (round)
        {
            double sweep = std::atan2(a.x * b.y - a.y * b.x, dot(a, b));
            if (turn > std::numbers::pi - 1e-3) // doubling back: go round the front
                sweep = a.x * in.y - a.y * in.x > 0 ? std::numbers::pi : -std::numbers::pi;
            return fan(v.at, a, sweep);
        }
        if (v.corner && join_ == StrokeJoin::Miter && std::fabs(det) > 1e-9)
        {
            const Point gap = b - a;
            const Point tip = a + in * ((gap.x * after.y - gap.y * after.x) / det);
            if (length(tip) <= miterLimit_ * half_)
                return polygon({v.at, v.at + a, v.at + tip, v.at + b});
        }
        polygon({v.at, v.at + a, v.at + b});
    }

    void cap(Point end, Point outward)
    {
        const Point side = normal(outward), ahead = outward * half_;
        if (cap_ == StrokeCap::Square)
            polygon({end + side, end + side + ahead, end - side + ahead, end - side});
        else if (cap_ == StrokeCap::Round)
            fan(end, side, -std::numbers::pi);
    }

    Area& out_;
    StrokeJoin join_;
    StrokeCap cap_;
    double miterLimit_, half_;
};
} // namespace raster
