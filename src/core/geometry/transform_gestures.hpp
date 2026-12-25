#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include "core/geometry/affine.hpp"
#include "core/geometry/point.hpp"

// The transform each of the Rotate, Scale, Reflect and Shear tools makes from a drag:
// the pointer went from `start` to `cur`, around (or along an axis through) `origin`.
// Pure maths; core/tools/transform_tools.hpp does the gesture. `minDist` is how close
// to the origin counts as "on it" (a direction cannot be read from there): nothing is
// returned then, and the tool leaves the shapes as they were.
namespace gesture
{
inline constexpr double kPi = 3.14159265358979323846;

inline double angleOf(Point from, Point to) { return std::atan2(to.y - from.y, to.x - from.x); }

// An angle rounded to a multiple of 45 degrees.
inline double snapAngle(double radians)
{
    const double step = kPi / 4;
    return std::round(radians / step) * step;
}

// Turns by the angle the pointer went around the origin (Shift: in steps of 45 degrees).
inline std::optional<Affine> rotate(Point origin, Point start, Point cur, bool steps, double minDist)
{
    if (distance(start, origin) < minDist || distance(cur, origin) < minDist)
        return std::nullopt;
    double a = angleOf(origin, cur) - angleOf(origin, start);
    if (steps)
        a = snapAngle(a);
    return Affine::rotation(origin, a);
}

// Stretches from the origin so that the pressed point comes to the pointer: the same
// both ways by the ratio of the distances, or (Shift) each way by its own ratio, which
// may be negative (a flip). A way with no distance to read from is left as it is.
inline std::optional<Affine> scale(Point origin, Point start, Point cur, bool eachWay, double minDist)
{
    if (!eachWay)
    {
        const double r0 = distance(start, origin);
        if (r0 < minDist)
            return std::nullopt;
        const double f = std::max(distance(cur, origin) / r0, 1e-3);
        return Affine::scaling(origin, f, f);
    }
    const double dx = start.x - origin.x, dy = start.y - origin.y;
    if (std::fabs(dx) < minDist && std::fabs(dy) < minDist)
        return std::nullopt;
    const double sx = std::fabs(dx) >= minDist ? (cur.x - origin.x) / dx : 1.0;
    const double sy = std::fabs(dy) >= minDist ? (cur.y - origin.y) / dy : 1.0;
    return Affine::scaling(origin, sx, sy);
}

// A mirror along the line from the origin through the pointer (Shift: the line held to
// steps of 45 degrees).
inline std::optional<Affine> reflect(Point origin, Point cur, bool steps, double minDist)
{
    if (distance(cur, origin) < minDist)
        return std::nullopt;
    double a = angleOf(origin, cur);
    if (steps)
        a = snapAngle(a);
    const double c = std::cos(2 * a), s = std::sin(2 * a);
    const Affine mirror{c, s, s, -c, 0, 0}; // about a line through (0, 0)
    return Affine::translation(origin).after(mirror.after(Affine::translation({-origin.x, -origin.y})));
}

// Slants the shapes sideways so that the pressed point follows the pointer across: a
// horizontal slant (points on the origin's horizontal line stay), or with `vertical` a
// vertical one. The distance from the origin to the pressed point is taken as at least
// minDist, so a press on the axis does not give an enormous slant.
inline std::optional<Affine> shear(Point origin, Point start, Point cur, bool vertical, double minDist)
{
    const double across = vertical ? start.x - origin.x : start.y - origin.y; // from the axis
    const double along = vertical ? cur.y - start.y : cur.x - start.x;        // how far it went
    const double lever = std::fabs(across) < minDist ? (across < 0 ? -minDist : minDist) : across;
    const double k = along / lever;
    const Affine slant = vertical ? Affine{1, k, 0, 1, 0, 0} : Affine{1, 0, k, 1, 0, 0};
    return Affine::translation(origin).after(slant.after(Affine::translation({-origin.x, -origin.y})));
}
} // namespace gesture
