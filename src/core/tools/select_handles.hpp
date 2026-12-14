#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include "core/geometry/affine.hpp"
#include "core/geometry/bounds.hpp"

// The eight scale handles around the selection's box, and the rotate zone just
// outside its corners. Pure geometry for the Select tool.
enum class BoxHandle
{
    None,
    NW,
    N,
    NE,
    E,
    SE,
    S,
    SW,
    W,
    Rotate,
};

namespace boxhandle
{
inline constexpr double kHandleHit = 6.0;  // screen units: how near a handle counts
inline constexpr double kRotateZone = 20.0; // screen units: how far outside a corner rotates

inline constexpr BoxHandle kScaleHandles[8] = {BoxHandle::NW, BoxHandle::N, BoxHandle::NE, BoxHandle::E,
                                               BoxHandle::SE, BoxHandle::S, BoxHandle::SW, BoxHandle::W};

inline Point position(const Bounds& b, BoxHandle h)
{
    const Point c = b.center();
    switch (h)
    {
    case BoxHandle::NW: return {b.x0, b.y0};
    case BoxHandle::N: return {c.x, b.y0};
    case BoxHandle::NE: return {b.x1, b.y0};
    case BoxHandle::E: return {b.x1, c.y};
    case BoxHandle::SE: return {b.x1, b.y1};
    case BoxHandle::S: return {c.x, b.y1};
    case BoxHandle::SW: return {b.x0, b.y1};
    case BoxHandle::W: return {b.x0, c.y};
    default: return c;
    }
}

inline BoxHandle opposite(BoxHandle h)
{
    switch (h)
    {
    case BoxHandle::NW: return BoxHandle::SE;
    case BoxHandle::N: return BoxHandle::S;
    case BoxHandle::NE: return BoxHandle::SW;
    case BoxHandle::E: return BoxHandle::W;
    case BoxHandle::SE: return BoxHandle::NW;
    case BoxHandle::S: return BoxHandle::N;
    case BoxHandle::SW: return BoxHandle::NE;
    case BoxHandle::W: return BoxHandle::E;
    default: return h;
    }
}

// The handle under `p`. `px` is the size of one screen unit in document units.
// A scale handle wins over the rotate zone.
inline BoxHandle hit(const Bounds& b, Point p, double px)
{
    for (BoxHandle h : kScaleHandles)
        if (distance(position(b, h), p) <= kHandleHit * px)
            return h;
    if (!b.contains(p))
        for (BoxHandle h : {BoxHandle::NW, BoxHandle::NE, BoxHandle::SE, BoxHandle::SW})
            if (distance(position(b, h), p) <= kRotateZone * px)
                return BoxHandle::Rotate;
    return BoxHandle::None;
}

// The scaling a drag of `handle` to `pointer` makes. The opposite side stays put
// (the centre with `fromCenter`); `proportional` scales both axes alike (corner
// handles). An axis the box has no extent on is not scaled, and a factor never
// collapses to zero (it may go negative: the shapes flip).
inline Affine scale(const Bounds& b, BoxHandle handle, Point pointer, bool proportional, bool fromCenter)
{
    const Point held = position(b, handle);
    const Point fixed = fromCenter ? b.center() : position(b, opposite(handle));
    const bool moveX = handle != BoxHandle::N && handle != BoxHandle::S;
    const bool moveY = handle != BoxHandle::E && handle != BoxHandle::W;
    auto factor = [](double to, double from, double fix, bool moves)
    {
        if (!moves || std::fabs(from - fix) < 1e-4)
            return 1.0;
        const double f = (to - fix) / (from - fix);
        return std::fabs(f) < 0.01 ? (f < 0 ? -0.01 : 0.01) : f;
    };
    double sx = factor(pointer.x, held.x, fixed.x, moveX), sy = factor(pointer.y, held.y, fixed.y, moveY);
    if (proportional && moveX && moveY)
        sx = sy = std::fabs(sx) > std::fabs(sy) ? sx : sy;
    return Affine::scaling(fixed, sx, sy);
}

// The turn about `center` that takes the direction to `start` onto the direction
// to `pointer`; with `snap` a multiple of 15 degrees.
inline Affine rotate(Point center, Point start, Point pointer, bool snap)
{
    double angle = std::atan2(pointer.y - center.y, pointer.x - center.x) -
                  std::atan2(start.y - center.y, start.x - center.x);
    if (snap)
    {
        constexpr double kStep = std::numbers::pi / 12; // 15 degrees
        angle = std::round(angle / kStep) * kStep;
    }
    return Affine::rotation(center, angle);
}
} // namespace boxhandle
