#pragma once
#include <cmath>
#include <cstdint>
#include "core/document/path.hpp"
#include "core/document/path_geometry.hpp"
#include "core/geometry/affine.hpp"
#include "core/geometry/shape_extras.hpp"

// What a shape was made from, kept so the tool's options can still be changed
// after it is drawn: a rectangle with its corners, an ellipse or a pie, a regular polygon, a star.
// The shape's one path is always `placement` applied to a canonical shape built
// from the numbers here (livePath). The tools set it when they draw; everything
// that moves or reshapes the whole shape keeps `placement` in step
// (shape_transform.hpp); an edit to single anchors drops it, and a shape whose path
// no longer matches is just a path (isLive in shape_transform.hpp checks).
//
// The numbers of LiveKind are part of the .litevector format: never renumber
// (io/litevector_live.hpp: record 5 is a rectangle too).
enum class LiveKind : std::uint8_t
{
    Rect = 1,    // the box 0..width by 0..height with `corners`
    Polygon = 2, // `count` corners on the unit circle, the first one at angle 0
    Star = 3,    // `count` tips on the unit circle, valleys at innerPercent / 100
    Ellipse = 4, // inscribed in the box, sliced from pieStart to pieEnd
};

inline constexpr int kMinLiveCount = 3;
inline constexpr int kMaxLiveCount = 1000;

struct LiveShape
{
    LiveKind kind = LiveKind::Rect;
    double width = 0, height = 0;             // Rect and Ellipse, in the shape's own units
    shape::Corners corners{};                 // Rect
    double pieStart = 0, pieEnd = 360;        // Ellipse: degrees (shape::piePath)
    int count = 0;                            // Polygon: sides, Star: tips
    int innerPercent = 50;                    // Star, 1 to 99
    Affine placement;                         // from the canonical shape to the document

    friend constexpr bool operator==(const LiveShape&, const LiveShape&) = default;
};

// Four round corners of one radius.
inline shape::Corners uniformCorners(double radius)
{
    shape::Corners c;
    c.fill({radius, shape::CornerType::Round});
    return c;
}

// All round and of one radius: what a plain corner radius can say.
inline bool plainCorners(const shape::Corners& c)
{
    return c == uniformCorners(c[0].radius);
}

// The numbers are ones a document may hold: whole counts in range, finite sizes.
inline bool liveSane(const LiveShape& l)
{
    const double all[] = {l.width,       l.height,      l.pieStart,    l.pieEnd,      l.placement.a, l.placement.b, l.placement.c,
                          l.placement.d, l.placement.e, l.placement.f};
    for (double v : all)
        if (!std::isfinite(v))
            return false;
    for (const shape::Corner& c : l.corners)
        if (!std::isfinite(c.radius) || c.radius < 0)
            return false;
    if (l.pieStart < 0 || l.pieStart > 360 || l.pieEnd < 0 || l.pieEnd > 360)
        return false;
    if (l.width < 0 || l.height < 0 || l.innerPercent < 1 || l.innerPercent > 99)
        return false;
    return l.kind == LiveKind::Rect || l.kind == LiveKind::Ellipse || (l.count >= kMinLiveCount && l.count <= kMaxLiveCount);
}

// The path this describes, in document units.
inline Path livePath(const LiveShape& l)
{
    Path p;
    switch (l.kind)
    {
    case LiveKind::Rect:
        p = shape::corneredRectPath(Bounds{0, 0, l.width, l.height}, l.corners);
        break;
    case LiveKind::Ellipse:
        p = shape::piePath(Bounds{0, 0, l.width, l.height}, l.pieStart, l.pieEnd);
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
