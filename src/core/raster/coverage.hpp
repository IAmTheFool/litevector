#pragma once
// Which part of each pixel a set of polygons covers. Every pixel row is cut
// into kSubRows lines; along a line the covered stretches are exact. Overlapping
// polygons are resolved by the fill rule before anything is added up, so
// overlaps never come out darker or lighter.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>
#include "core/document/path.hpp"
#include "core/geometry/point.hpp"

namespace raster
{
inline constexpr int kSubRows = 16;

// One side of a polygon, stored top down; `direction` is which way it ran.
struct Edge
{
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int direction = 1;
};

// Polygons in pixel coordinates, ready to be filled.
struct Area
{
    std::vector<Edge> edges; // by y0 after seal()
    ShapeFillRule rule = ShapeFillRule::NonZero;
    double minX = 1e300, minY = 1e300, maxX = -1e300, maxY = -1e300;

    bool empty() const { return edges.empty(); }

    // A closed polygon (the last point joins the first).
    void add(const std::vector<Point>& points)
    {
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            const Point a = points[i], b = points[(i + 1) % points.size()];
            minX = std::min(minX, a.x);
            maxX = std::max(maxX, a.x);
            minY = std::min(minY, a.y);
            maxY = std::max(maxY, a.y);
            if (a.y < b.y)
                edges.push_back({a.x, a.y, b.x, b.y, 1});
            else if (b.y < a.y)
                edges.push_back({b.x, b.y, a.x, a.y, -1});
        }
    }
    void seal()
    {
        std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { return a.y0 < b.y0; });
    }
};

// Calls `paint(y, firstX, endX, cover)` for every pixel row of `area` within
// rows [top, bottom) of a picture `width` pixels wide; cover[x] is 0 to 1.
class Scanner
{
public:
    explicit Scanner(int width)
        : width_(width), partial_(static_cast<std::size_t>(width) + 1), delta_(static_cast<std::size_t>(width) + 1),
          cover_(static_cast<std::size_t>(width))
    {
    }

    template <class Paint>
    void scan(const Area& area, int top, int bottom, Paint paint)
    {
        if (area.empty() || area.maxY <= top || area.minY >= bottom)
            return;
        const int from = std::max(top, static_cast<int>(std::floor(std::max(area.minY, 0.0))));
        const int to = static_cast<int>(std::ceil(std::min(area.maxY, static_cast<double>(bottom))));
        active_.clear();
        std::size_t next = 0;
        for (int y = from; y < to; ++y)
        {
            while (next < area.edges.size() && area.edges[next].y0 < y + 1)
                active_.push_back(&area.edges[next++]);
            std::erase_if(active_, [y](const Edge* e) { return e->y1 <= y; });
            lo_ = width_;
            hi_ = 0;
            for (int i = 0; i < kSubRows; ++i)
                line(y + (i + 0.5) / kSubRows, area.rule);
            if (lo_ >= hi_)
                continue;
            float run = 0.0f;
            for (int x = lo_; x < hi_; ++x)
            {
                const auto at = static_cast<std::size_t>(x);
                run += delta_[at];
                cover_[at] = std::clamp(run + partial_[at], 0.0f, 1.0f);
            }
            paint(y, lo_, hi_, cover_.data());
            std::fill(partial_.begin() + lo_, partial_.begin() + hi_ + 1, 0.0f);
            std::fill(delta_.begin() + lo_, delta_.begin() + hi_ + 1, 0.0f);
        }
    }

private:
    void line(double y, ShapeFillRule rule)
    {
        crossings_.clear();
        for (const Edge* e : active_)
            if (y >= e->y0 && y < e->y1)
                crossings_.emplace_back(e->x0 + (e->x1 - e->x0) * (y - e->y0) / (e->y1 - e->y0), e->direction);
        std::sort(crossings_.begin(), crossings_.end());
        int winding = 0;
        double start = 0;
        for (const auto& [x, direction] : crossings_)
        {
            const bool was = inside(winding, rule);
            winding += direction;
            const bool is = inside(winding, rule);
            if (!was && is)
                start = x;
            else if (was && !is)
                span(start, x);
        }
    }
    static bool inside(int winding, ShapeFillRule rule)
    {
        return rule == ShapeFillRule::EvenOdd ? winding % 2 != 0 : winding != 0;
    }
    void span(double a, double b)
    {
        a = std::clamp(a, 0.0, static_cast<double>(width_));
        b = std::clamp(b, 0.0, static_cast<double>(width_));
        if (!(b > a))
            return;
        constexpr float kWeight = 1.0f / kSubRows;
        const int first = static_cast<int>(a), last = static_cast<int>(b);
        const auto i = static_cast<std::size_t>(first), j = static_cast<std::size_t>(last);
        if (first == last)
            partial_[i] += static_cast<float>(b - a) * kWeight;
        else
        {
            partial_[i] += static_cast<float>(first + 1 - a) * kWeight;
            delta_[i + 1] += kWeight;
            delta_[j] -= kWeight;
            partial_[j] += static_cast<float>(b - last) * kWeight;
        }
        lo_ = std::min(lo_, first);
        hi_ = std::max(hi_, std::min(last + 1, width_));
    }

    int width_, lo_ = 0, hi_ = 0;
    std::vector<float> partial_, delta_, cover_;
    std::vector<const Edge*> active_;
    std::vector<std::pair<double, int>> crossings_;
};
} // namespace raster
