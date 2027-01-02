#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include "core/geometry/bezier.hpp"
#include "core/geometry/point.hpp"

// How a fill decides what is inside when the paths of one shape overlap or nest.
//   NonZero  inside unless the outlines wind around the point an equal number of
//            times each way (an inner path in the same direction stays filled)
//   EvenOdd  inside when a ray from the point crosses an odd number of outlines
//            (every inner path cuts a hole)
// Named like ShapeStyle, not FillRule, because liteui has a global FillRule. The
// numbers are part of the .litevector format: never renumber.
enum class ShapeFillRule : std::uint8_t
{
    NonZero = 0,
    EvenOdd = 1,
};

namespace shape
{
// How a corner is cut, of a live rectangle or of any anchor. The .litevector
// format holds these numbers plus 1: never renumber.
enum class CornerType : std::uint8_t
{
    Round = 0,    // a quarter circle bulging out
    Inverted = 1, // a quarter circle around the corner, biting in
    Chamfer = 2,  // a straight cut
};
} // namespace shape

// One anchor point of a path. `in` and `out` are the two Bézier handles as
// OFFSETS from `pos` (not positions), so moving an anchor moves its handles with
// it and a corner without handles is just two zero offsets.
//   smooth  the handles are kept on one line: dragging one turns the other.
//           A corner's handles move on their own.
struct Anchor
{
    Point pos;
    Point in;  // offset of the handle toward the previous anchor
    Point out; // offset of the handle toward the next anchor
    bool smooth = false;
    // Live corners (core/geometry/live_corners.hpp): how far this corner is
    // rounded in the drawn path. The anchor itself stays sharp; 0 is no rounding.
    double radius = 0;
    shape::CornerType corner = shape::CornerType::Round;

    friend constexpr bool operator==(const Anchor&, const Anchor&) = default;
};

// An ordered list of anchors, joined by cubic segments. A closed path also has
// a segment from the last anchor back to the first. This is the only geometry
// the document knows: a rectangle is four corner anchors, an ellipse four
// smooth ones, a line two.
struct Path
{
    std::vector<Anchor> anchors;
    bool closed = false;

    friend constexpr bool operator==(const Path&, const Path&) = default;

    // 0 for fewer than two anchors, otherwise one per gap (one more if closed).
    std::size_t segmentCount() const
    {
        const std::size_t n = anchors.size();
        if (n < 2)
            return 0;
        return closed ? n : n - 1;
    }

    // Segment i runs from anchor i to anchor i + 1 (wrapping, for the closing one).
    Cubic segment(std::size_t i) const
    {
        const Anchor& a = anchors[i];
        const Anchor& b = anchors[(i + 1) % anchors.size()];
        return Cubic{a.pos, a.pos + a.out, b.pos + b.in, b.pos};
    }
};
