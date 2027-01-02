#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "core/geometry/curve_fit.hpp"
#include "core/ops/anchor_ops.hpp"

// Fitting a new curve over a stretch of a path, leaving the rest as it is. A
// place on a path is `s` = segment + t, from 0 to segmentCount().
namespace redraw
{
// Points along the path from `a` forward to `b` (a closed path may wrap).
inline std::vector<Point> sample(const Path& path, double a, double b)
{
    const double n = static_cast<double>(path.segmentCount());
    if (path.closed && b <= a)
        b += n;
    const int steps = std::max(2, static_cast<int>(std::ceil((b - a) * 24)));
    std::vector<Point> out;
    for (int i = 0; i <= steps; ++i)
    {
        double s = a + (b - a) * i / steps;
        if (s > n)
            s -= n;
        const double seg = std::min(std::floor(s), n - 1);
        out.push_back(path.segment(static_cast<std::size_t>(seg)).at(s - seg));
    }
    return out;
}

// `path` with the stretch from `a` to `b` replaced by a curve fitted to
// `stroke`, which runs from `a` to `b`. On an open path the two may be in either
// order; on a closed one the stretch goes forward from `a`. The cuts split the
// curves exactly, so nothing outside the stretch moves. Nothing when the two
// places are the same.
inline std::optional<Path> replaceStretch(const Path& path, double a, double b, std::vector<Point> stroke,
                                          double tolerance, double span)
{
    const double count = static_cast<double>(path.segmentCount());
    const auto snap = [&](double s) {
        if (std::abs(s - std::round(s)) < 0.01)
            s = std::round(s);
        return path.closed && s >= count ? s - count : s;
    };
    if (count < 1)
        return std::nullopt;
    a = snap(a);
    b = snap(b);
    if (std::abs(a - b) < 1e-3 || stroke.size() < 2)
        return std::nullopt;
    const bool swapped = a > b;
    const double low = std::min(a, b), high = std::max(a, b);
    const double lowSeg = std::floor(low), highSeg = std::floor(high);
    const bool splitLow = low != lowSeg, splitHigh = high != highSeg;

    Path cut = path;
    if (splitHigh)
        cut = anchorops::insertAnchor(cut, static_cast<std::size_t>(highSeg), high - highSeg);
    if (splitLow)
    {
        double t = low - lowSeg;
        if (splitHigh && lowSeg == highSeg) // that segment is shorter now
            t /= high - highSeg;
        cut = anchorops::insertAnchor(cut, static_cast<std::size_t>(lowSeg), t);
    }
    std::size_t from = static_cast<std::size_t>(std::ceil(low));
    std::size_t to = static_cast<std::size_t>(std::ceil(high)) + (splitLow ? 1 : 0);
    if (swapped)
    {
        if (cut.closed)
            std::swap(from, to); // forward from `a`, which is the higher one
        else
            std::reverse(stroke.begin(), stroke.end());
    }

    Anchor first = cut.anchors[from], last = cut.anchors[to];
    stroke.front() = first.pos;
    stroke.back() = last.pos;
    Path fitted = curvefit::fit(stroke, tolerance, span);
    if (fitted.anchors.size() < 2)
        return std::nullopt;
    const auto inLine = [](Point in, Point out) {
        return dot(in, out) < 0 && std::abs(in.x * out.y - in.y * out.x) <= 0.02 * length(in) * length(out);
    };
    first.out = fitted.anchors.front().out;
    first.smooth = inLine(first.in, first.out);
    last.in = fitted.anchors.back().in;
    last.smooth = inLine(last.in, last.out);
    fitted.anchors.front() = first;
    fitted.anchors.back() = last;

    Path out;
    out.closed = cut.closed;
    if (cut.closed)
    {
        std::rotate(cut.anchors.begin(), cut.anchors.begin() + static_cast<std::ptrdiff_t>(from), cut.anchors.end());
        to = (to + cut.anchors.size() - from) % cut.anchors.size();
        from = 0;
    }
    out.anchors.assign(cut.anchors.begin(), cut.anchors.begin() + static_cast<std::ptrdiff_t>(from));
    out.anchors.insert(out.anchors.end(), fitted.anchors.begin(), fitted.anchors.end());
    out.anchors.insert(out.anchors.end(), cut.anchors.begin() + static_cast<std::ptrdiff_t>(to) + 1, cut.anchors.end());
    return out;
}
} // namespace redraw
