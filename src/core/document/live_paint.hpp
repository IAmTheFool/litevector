#pragma once
// What a Live Paint group keeps: the gap setting and the colors given to faces and
// edges. A color is not tied to coordinates but to the path segments that bound
// what was painted, so it stays with its region when those paths are edited
// (live_paint_result.hpp finds the region again).

#include <compare>
#include <cstdint>
#include <vector>
#include "core/document/paint.hpp"
#include "core/geometry/point.hpp"

struct LiveSide
{
    std::uint32_t tag = 0; // of the member (NodeInfo::paintTag)
    std::uint32_t path = 0, segment = 0;
    // 0 or 1: a face's boundary runs along or against the segment. 2: the segment
    // of a painted edge. 3: a segment that meets an end of a painted edge.
    std::uint32_t side = 0;
    friend auto operator<=>(const LiveSide&, const LiveSide&) = default;
};

struct LiveColor
{
    bool edge = false;
    std::vector<LiveSide> sides; // sorted, no repeats
    Point at;                    // where it was, as fractions of the box of those members
    Paint paint;
    float width = 0.0f; // of an edge
    friend bool operator==(const LiveColor&, const LiveColor&) = default;
};

inline constexpr float kMaxPaintGap = 100.0f; // document units

struct LivePaint
{
    float gap = 0.0f; // open ends this close to a path close a region; 0: none
    std::vector<LiveColor> colors;
    friend bool operator==(const LivePaint&, const LivePaint&) = default;
};
