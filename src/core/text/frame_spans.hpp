// The room a shape leaves for one line of text: the widest stretch that is
// inside it over the whole height of the line.
#pragma once
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/path.hpp"
#include "core/geometry/bezier.hpp"

struct Span
{
    double x0 = 0, x1 = 0;
    double width() const { return x1 - x0; }
};

class FrameSpans
{
public:
    // Open paths count as closed, as they do when filled.
    FrameSpans(const std::vector<Path>& paths, ShapeFillRule rule) : evenOdd_(rule == ShapeFillRule::EvenOdd)
    {
        for (const Path& path : paths)
        {
            std::vector<Point> line;
            for (std::size_t i = 0; i < path.segmentCount(); ++i)
            {
                const Cubic c = path.segment(i);
                if (line.empty())
                    line.push_back(c.p0);
                bezier::flattenInto(c, 0.1, line);
            }
            if (line.size() > 1)
                polygons_.push_back(std::move(line));
        }
    }

    std::optional<Span> widest(double top, double height) const
    {
        std::vector<Span> room = inside(top + height * 0.05);
        for (const double at : {0.5, 0.95})
            room = both(room, inside(top + height * at));
        const auto best = std::max_element(room.begin(), room.end(),
                                           [](const Span& a, const Span& b) { return a.width() < b.width(); });
        return best == room.end() ? std::nullopt : std::optional<Span>(*best);
    }

private:
    std::vector<Span> inside(double y) const
    {
        std::vector<std::pair<double, int>> crossings;
        for (const std::vector<Point>& p : polygons_)
            for (std::size_t i = 0; i < p.size(); ++i)
            {
                const Point a = p[i], b = p[(i + 1) % p.size()];
                if ((a.y <= y) != (b.y <= y))
                    crossings.emplace_back(a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y), a.y <= y ? 1 : -1);
            }
        std::sort(crossings.begin(), crossings.end());
        std::vector<Span> out;
        int winding = 0;
        for (std::size_t i = 0; i + 1 < crossings.size(); ++i)
        {
            winding += crossings[i].second;
            const bool in = evenOdd_ ? (i % 2 == 0) : winding != 0;
            if (!in)
                continue;
            if (!out.empty() && out.back().x1 >= crossings[i].first)
                out.back().x1 = crossings[i + 1].first;
            else
                out.push_back(Span{crossings[i].first, crossings[i + 1].first});
        }
        return out;
    }

    static std::vector<Span> both(const std::vector<Span>& a, const std::vector<Span>& b)
    {
        std::vector<Span> out;
        for (const Span& x : a)
            for (const Span& y : b)
                if (const Span s{std::max(x.x0, y.x0), std::min(x.x1, y.x1)}; s.width() > 0)
                    out.push_back(s);
        return out;
    }

    std::vector<std::vector<Point>> polygons_;
    bool evenOdd_ = false;
};
