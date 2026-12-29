// A path by distance along it: where a point `d` from the start is, and which
// way the path runs there.
#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>
#include "core/document/path.hpp"
#include "core/geometry/bezier.hpp"

class PathSampler
{
public:
    struct At
    {
        Point pos;
        Point dir{1, 0}; // unit length
    };

    explicit PathSampler(const Path& path) : closed_(path.closed)
    {
        for (std::size_t i = 0; i < path.segmentCount(); ++i)
        {
            const Cubic c = path.segment(i);
            if (points_.empty())
                points_.push_back(c.p0);
            bezier::flattenInto(c, 0.05, points_);
        }
        lengths_.assign(points_.size(), 0);
        for (std::size_t i = 1; i < points_.size(); ++i)
            lengths_[i] = lengths_[i - 1] + length(points_[i] - points_[i - 1]);
    }

    double total() const { return lengths_.empty() ? 0 : lengths_.back(); }
    bool closed() const { return closed_; }

    // A closed path goes round; an open one stops at its ends.
    At at(double d) const
    {
        if (total() <= 0)
            return At{points_.empty() ? Point{} : points_.front(), {1, 0}};
        if (closed_)
            d = std::fmod(std::fmod(d, total()) + total(), total());
        d = std::clamp(d, 0.0, total());
        const auto it = std::upper_bound(lengths_.begin() + 1, lengths_.end() - 1, d);
        const auto i = static_cast<std::size_t>(it - lengths_.begin());
        const Point step = points_[i] - points_[i - 1];
        const double len = lengths_[i] - lengths_[i - 1];
        if (len <= 0)
            return At{points_[i], {1, 0}};
        const double t = (d - lengths_[i - 1]) / len;
        return At{points_[i - 1] + Point{step.x * t, step.y * t}, {step.x / len, step.y / len}};
    }

    // The distance along the path of its point nearest to `p`.
    double nearest(Point p) const
    {
        double best = 0, score = std::numeric_limits<double>::max();
        for (std::size_t i = 1; i < points_.size(); ++i)
        {
            const Point step = points_[i] - points_[i - 1];
            const double squared = step.x * step.x + step.y * step.y;
            const Point rel = p - points_[i - 1];
            const double t = squared > 0 ? std::clamp((rel.x * step.x + rel.y * step.y) / squared, 0.0, 1.0) : 0.0;
            const double away = length(points_[i - 1] + Point{step.x * t, step.y * t} - p);
            if (away < score)
                score = away, best = lengths_[i - 1] + (lengths_[i] - lengths_[i - 1]) * t;
        }
        return best;
    }

private:
    std::vector<Point> points_;
    std::vector<double> lengths_;
    bool closed_ = false;
};
