#pragma once
#include <cmath>
#include <cstdint>
#include "core/document/path.hpp"
#include "core/document/path_geometry.hpp"
#include "core/geometry/affine.hpp"
#include "core/geometry/shape_geometry.hpp"

// What a shape was made from, kept so the tool's options can still be changed
// after it is drawn: a rectangle with a corner radius, a regular polygon, a star.
// The shape's one path is always `placement` applied to a canonical shape built
// from the numbers here (livePath). The tools set it when they draw; everything
// that moves or reshapes the whole shape keeps `placement` in step
// (shape_transform.hpp); an edit to single anchors drops it, and a shape whose path
// no longer matches is just a path (isLive in shape_transform.hpp checks).
//
// The numbers of LiveKind are part of the .litevector format: never renumber.
enum class LiveKind : std::uint8_t
{
    Rect = 1,    // the box 0..width by 0..height, corners of `radius`
    Polygon = 2, // `count` corners on the unit circle, the first one at angle 0
    Star = 3,    // `count` tips on the unit circle, valleys at innerPercent / 100
};

inline constexpr int kMinLiveCount = 3;
inline constexpr int kMaxLiveCount = 1000;

struct LiveShape
{
    LiveKind kind = LiveKind::Rect;
    double width = 0, height = 0, radius = 0; // Rect, in the shape's own units
    int count = 0;                            // Polygon: sides, Star: tips
    int innerPercent = 50;                    // Star, 1 to 99
    Affine placement;                         // from the canonical shape to the document

    friend constexpr bool operator==(const LiveShape&, const LiveShape&) = default;
};

// The numbers are ones a document may hold: whole counts in range, finite sizes.
inline bool liveSane(const LiveShape& l)
{
    const double all[] = {l.width, l.height, l.radius, l.placement.a, l.placement.b, l.placement.c,
                          l.placement.d, l.placement.e, l.placement.f};
    for (double v : all)
        if (!std::isfinite(v))
            return false;
    if (l.width < 0 || l.height < 0 || l.radius < 0 || l.innerPercent < 1 || l.innerPercent > 99)
        return false;
    return l.kind == LiveKind::Rect || (l.count >= kMinLiveCount && l.count <= kMaxLiveCount);
}

// The path this describes, in document units.
inline Path livePath(const LiveShape& l)
{
    Path p;
    switch (l.kind)
    {
    case LiveKind::Rect:
        p = shape::roundedRectPath(Bounds{0, 0, l.width, l.height}, l.radius);
        break;
    case LiveKind::Polygon:
        p = shape::polygonPath({0, 0}, 1.0, l.count, 0.0);
        break;
    case LiveKind::Star:
        p = shape::starPath({0, 0}, 1.0, static_cast<double>(l.innerPercent) / 100.0, l.count, 0.0);
        break;
    }
    return transformed(p, l.placement);
}
