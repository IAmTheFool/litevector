// Turns the move / line / cubic / close steps of a font outline into Paths.
#pragma once
#include <cmath>
#include <utility>
#include <vector>
#include "core/document/path.hpp"
#include "core/geometry/point.hpp"

class OutlineBuilder
{
public:
    void moveTo(Point p)
    {
        finishContour();
        path_.anchors.push_back(Anchor{p, {}, {}, false});
    }

    // A step before any moveTo is ignored; so is one that goes nowhere.
    void lineTo(Point p)
    {
        if (path_.anchors.empty() || p == path_.anchors.back().pos)
            return;
        path_.anchors.push_back(Anchor{p, {}, {}, false});
    }

    void cubicTo(Point c1, Point c2, Point p)
    {
        if (path_.anchors.empty())
            return;
        const Point from = path_.anchors.back().pos;
        if (c1 == from && c2 == from && p == from)
            return;
        path_.anchors.back().out = c1 - from;
        path_.anchors.push_back(Anchor{p, c2 - p, {}, false});
    }

    void close()
    {
        path_.closed = true;
        finishContour();
    }

    // The contours built so far. The builder is empty again afterwards.
    std::vector<Path> take()
    {
        finishContour();
        return std::exchange(paths_, {});
    }

private:
    // How close the end of a contour must come to its start to be that point,
    // and how straight two handles must be to make a smooth anchor. Fonts place
    // points on a grid of a thousandth of an em or finer.
    static constexpr double kSamePoint = 1e-6;
    static constexpr double kStraight = 1e-3; // sine of the angle between them

    void finishContour()
    {
        std::vector<Anchor>& a = path_.anchors;
        // A contour that returns to its start: the two ends are one anchor. Not
        // with only two, where one anchor would be left and the curve lost.
        if (path_.closed && a.size() > 2 && length(a.back().pos - a.front().pos) <= kSamePoint)
        {
            a.front().in = a.back().in;
            a.pop_back();
        }
        if (a.size() >= 2)
        {
            for (Anchor& anchor : a)
                anchor.smooth = isSmooth(anchor);
            paths_.push_back(std::move(path_));
        }
        path_ = Path{};
    }

    static bool isSmooth(const Anchor& a)
    {
        const double in = length(a.in);
        const double out = length(a.out);
        if (in == 0 || out == 0)
            return false;
        const double cross = a.in.x * a.out.y - a.in.y * a.out.x;
        const double dot = a.in.x * a.out.x + a.in.y * a.out.y;
        return dot < 0 && std::abs(cross) <= kStraight * in * out;
    }

    Path path_;
    std::vector<Path> paths_;
};
