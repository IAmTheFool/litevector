#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>
#include "core/geometry/curve_fit.hpp"

// Redraws a path with fewer anchors. Anchors where the path turns sharply stay
// where they are; each run between them is sampled and fitted again
// (curve_fit.hpp), never further than the tolerance from the samples.
namespace pathsimplify
{
// A turn sharper than this at an anchor is meant, and is kept.
inline constexpr double kKeptTurn = std::numbers::pi / 6;
inline constexpr int kSamplesPerSegment = 32;

// The directions a cubic leaves its start and arrives at its end (unit length,
// zero for a cubic that is a single point).
inline Point startDirection(const Cubic& c)
{
    for (const Point to : {c.p1, c.p2, c.p3})
        if (distance(to, c.p0) > 1e-9)
            return curvefit::detail::unit(to - c.p0);
    return {};
}
inline Point endDirection(const Cubic& c)
{
    for (const Point from : {c.p2, c.p1, c.p0})
        if (distance(c.p3, from) > 1e-9)
            return curvefit::detail::unit(c.p3 - from);
    return {};
}

// The path, simplified; the path itself when that would not save an anchor.
inline Path simplify(const Path& before, double tolerance)
{
    const std::size_t count = before.segmentCount();
    if (count < 2 || tolerance <= 0)
        return before;
    auto isCorner = [&](std::size_t i) // at the start of segment i
    {
        const Point in = endDirection(before.segment((i + count - 1) % count));
        const Point out = startDirection(before.segment(i));
        return std::acos(std::clamp(dot(in, out), -1.0, 1.0)) > kKeptTurn;
    };
    std::size_t start = 0; // a closed path is taken from a corner, if it has one
    bool smoothSeam = before.closed && !isCorner(0);
    if (smoothSeam)
        for (std::size_t i = 1; i < count && smoothSeam; ++i)
            if (isCorner(i))
                start = i, smoothSeam = false;

    Path out;
    out.anchors.push_back(Anchor{before.segment(start).p0, {}, {}, false});
    std::size_t done = 0;
    while (done < count)
    {
        const std::size_t first = (start + done) % count;
        std::size_t last; // set by the loop, which runs at least once
        std::vector<Point> samples{before.segment(first).p0};
        do
        {
            last = (start + done) % count;
            const Cubic c = before.segment(last);
            for (int i = 1; i <= kSamplesPerSegment; ++i)
                if (const Point p = c.at(static_cast<double>(i) / kSamplesPerSegment); distance(p, samples.back()) > 1e-9)
                    samples.push_back(p);
            ++done;
        } while (done < count && !isCorner((start + done) % count));
        if (samples.size() < 2)
            continue;
        Point t1 = startDirection(before.segment(first)), t2 = -endDirection(before.segment(last));
        if (smoothSeam) // one run, from the first anchor round to itself
            t1 = curvefit::detail::unit(t1 - t2), t2 = -t1;
        curvefit::detail::fitRun(out, samples, 0, samples.size() - 1, t1, t2, tolerance, tolerance * 4);
    }
    if (before.closed && out.anchors.size() > 2)
    {
        out.anchors.front().in = out.anchors.back().in;
        out.anchors.front().smooth = smoothSeam;
        out.anchors.pop_back();
        out.closed = true;
    }
    const bool usable = out.closed == before.closed && out.anchors.size() >= 2;
    return usable && out.anchors.size() < before.anchors.size() ? out : before;
}
} // namespace pathsimplify
