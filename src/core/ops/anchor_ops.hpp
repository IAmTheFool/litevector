#pragma once
#include <cstddef>
#include <set>
#include "core/document/hit_test.hpp"
#include "core/document/path.hpp"

// Editing the anchors of one path. Each function returns the changed path and
// leaves its argument alone, so a tool can recompute from the path as it was when
// the drag began instead of piling up rounding errors. Pure, no document.
namespace anchorops
{
// The path with the anchors at `indices` moved by `delta`; their handles go
// along (they are offsets).
inline Path moveAnchors(const Path& before, const std::set<std::size_t>& indices, Point delta)
{
    Path out = before;
    for (std::size_t i : indices)
        if (i < out.anchors.size())
            out.anchors[i].pos = out.anchors[i].pos + delta;
    return out;
}

// The anchor with one handle set to `offset` from the anchor. A smooth anchor
// keeps its handles on one line: the other handle turns to face the opposite
// way and keeps its own length (or takes this one's, when it had none).
// `breakSmooth` (Alt) moves only this handle and makes the anchor a corner.
inline Anchor withHandle(Anchor a, HandleSide side, Point offset, bool breakSmooth)
{
    Point& moved = side == HandleSide::In ? a.in : a.out;
    Point& other = side == HandleSide::In ? a.out : a.in;
    const float otherLen = length(other);
    moved = offset;
    if (breakSmooth)
    {
        a.smooth = false;
        return a;
    }
    const float len = length(offset);
    if (a.smooth && len > 1e-6f)
        other = offset * (-(otherLen > 1e-6f ? otherLen : len) / len);
    return a;
}

// Alt-click on an anchor: a corner becomes smooth (handles along the line between
// its neighbours, a third of the way to each), a smooth anchor becomes a corner
// (no handles). An anchor with no neighbour stays as it is.
inline Path toggleSmooth(const Path& before, std::size_t index)
{
    Path out = before;
    const std::size_t n = out.anchors.size();
    if (index >= n)
        return out;
    Anchor& a = out.anchors[index];
    if (a.smooth || !isZero(a.in) || !isZero(a.out))
    {
        a.in = a.out = Point{};
        a.smooth = false;
        return out;
    }
    const bool hasPrev = out.closed || index > 0, hasNext = out.closed || index + 1 < n;
    const Point prev = out.anchors[(index + n - 1) % n].pos, next = out.anchors[(index + 1) % n].pos;
    Point dir{};
    if (hasPrev && hasNext)
        dir = next - prev;
    else if (hasNext)
        dir = next - a.pos;
    else if (hasPrev)
        dir = a.pos - prev;
    const float len = length(dir);
    if (len < 1e-6f)
        return out;
    dir = dir * (1.0f / len);
    if (hasNext)
        a.out = dir * (distance(a.pos, next) / 3.0f);
    if (hasPrev)
        a.in = dir * (-distance(a.pos, prev) / 3.0f);
    a.smooth = true;
    return out;
}

// The path without the anchors at `indices`. The closed flag stays.
inline Path deleteAnchors(const Path& before, const std::set<std::size_t>& indices)
{
    Path out;
    out.closed = before.closed;
    for (std::size_t i = 0; i < before.anchors.size(); ++i)
        if (!indices.contains(i))
            out.anchors.push_back(before.anchors[i]);
    return out;
}
} // namespace anchorops
