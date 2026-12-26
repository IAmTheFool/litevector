#pragma once
#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/ops/anchor_ops.hpp"

// One end of one open path of a shape.
struct PathEnd
{
    NodeId shape = 0;
    std::size_t subpath = 0;
    bool atEnd = false; // the last anchor rather than the first
    friend constexpr bool operator==(const PathEnd&, const PathEnd&) = default;
};

// The path that end belongs to: it must exist, be open and have two anchors or more.
inline const Path* openPath(const Drawing& d, const PathEnd& end)
{
    const Shape* s = d.find(end.shape);
    if (!s || end.subpath >= s->subpaths.size())
        return nullptr;
    const Path& path = s->subpaths[end.subpath];
    return path.closed || path.anchors.size() < 2 ? nullptr : &path;
}

inline Point endPoint(const Path& path, const PathEnd& end)
{
    return end.atEnd ? path.anchors.back().pos : path.anchors.front().pos;
}

// Joining and cutting whole paths. Pure, like anchorops.
namespace pathops
{
// Anchors closer than this are the same point.
inline constexpr double kSamePoint = 1e-6;

// The same curve, run the other way.
inline Path reversed(const Path& before)
{
    Path out = before;
    std::reverse(out.anchors.begin(), out.anchors.end());
    for (Anchor& a : out.anchors)
        std::swap(a.in, a.out);
    return out;
}

// `a` followed by `b`, with the handles as they are. Where a's last anchor and
// b's first are the same point they become one.
inline Path append(const Path& a, const Path& b)
{
    Path out = a;
    std::size_t from = 0;
    if (!out.anchors.empty() && !b.anchors.empty() && distance(out.anchors.back().pos, b.anchors.front().pos) < kSamePoint)
    {
        out.anchors.back().out = b.anchors.front().out;
        out.anchors.back().smooth = false;
        from = 1;
    }
    out.anchors.insert(out.anchors.end(), b.anchors.begin() + static_cast<std::ptrdiff_t>(from), b.anchors.end());
    return out;
}

// `a` and `b` joined by a straight line (or at one point, when their ends meet).
inline Path join(Path a, Path b)
{
    if (!a.anchors.empty() && !b.anchors.empty() && distance(a.anchors.back().pos, b.anchors.front().pos) >= kSamePoint)
    {
        Anchor &last = a.anchors.back(), &first = b.anchors.front();
        last.out = first.in = Point{};
        last.smooth = first.smooth = false;
    }
    return append(a, b);
}

// The open path, closed. Ends on the same point become one anchor.
inline Path close(const Path& before)
{
    Path out = before;
    if (out.anchors.size() > 2 && distance(out.anchors.front().pos, out.anchors.back().pos) < kSamePoint)
    {
        out.anchors.front().in = out.anchors.back().in;
        out.anchors.front().smooth = false;
        out.anchors.pop_back();
    }
    out.closed = true;
    return out;
}

// The path cut at anchor `index`. A closed path gives one open path that starts
// and ends there; an open one gives the two pieces. Nothing to cut (an end of an
// open path, or no such anchor) gives an empty list.
inline std::vector<Path> cutAtAnchor(const Path& before, std::size_t index)
{
    const std::size_t n = before.anchors.size();
    if (n < 2 || index >= n || (!before.closed && (index == 0 || index + 1 == n)))
        return {};
    auto startingAt = [](Path p) // the cut leaves no handle pointing across it
    {
        p.anchors.front().in = Point{};
        p.anchors.front().smooth = false;
        p.anchors.back().out = Point{};
        p.anchors.back().smooth = false;
        return p;
    };
    Path first, second;
    if (before.closed)
    {
        for (std::size_t i = 0; i <= n; ++i)
            first.anchors.push_back(before.anchors[(index + i) % n]);
        return {startingAt(first)};
    }
    const auto at = before.anchors.begin() + static_cast<std::ptrdiff_t>(index);
    first.anchors.assign(before.anchors.begin(), at + 1);
    second.anchors.assign(at, before.anchors.end());
    first.anchors.back().out = second.anchors.front().in = Point{};
    first.anchors.back().smooth = second.anchors.front().smooth = false;
    return {first, second};
}
} // namespace pathops
