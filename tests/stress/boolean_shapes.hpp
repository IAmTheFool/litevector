#pragma once
#include <cmath>
#include <random>
#include "core/geometry/boolean/operand.hpp"
#include "core/geometry/shape_geometry.hpp"

// The random inputs of the stress test. Each pair comes from its kind and number
// alone, so a failure can be run again.
namespace stress
{
enum class Kind
{
    Blobs,       // curves that cross themselves and each other
    GridRects,   // shared sides and corners
    GridShapes,  // the same with circles
    NearCopies,  // a shape and itself, moved by 1e-2 to 1e-10
    NearBlobs,   // the same with curves
    FarAndScaled, // rotated, 0.01 to 10000 times as large, up to 1e5 away
    Tangents,    // circles that touch, or nearly do
    Hostile,     // anchors on a tiny grid: zero lengths, repeats, straight lines
    Count
};

inline constexpr const char* kNames[] = {"blobs",       "grid rects",     "grid shapes", "near copies",
                                         "near blobs",  "far and scaled", "tangents",    "hostile"};

struct Random
{
    std::mt19937 rng;
    double real(double lo, double hi) { return std::uniform_real_distribution<double>(lo, hi)(rng); }
    int whole(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); }
    // Separate statements: the order of evaluation inside braces is not to be
    // relied on across compilers.
    Point point(double lo, double hi)
    {
        const double x = real(lo, hi);
        const double y = real(lo, hi);
        return {x, y};
    }
    Point cell(int lo, int hi)
    {
        const int x = whole(lo, hi);
        const int y = whole(lo, hi);
        return {static_cast<double>(x), static_cast<double>(y)};
    }
};

inline Path blob(Random& r)
{
    Path p;
    p.closed = true;
    for (int i = 0, n = r.whole(2, 6); i < n; ++i)
    {
        Anchor a;
        a.pos = r.point(0, 100);
        a.in = r.point(-60, 60);
        a.out = r.point(-60, 60);
        p.anchors.push_back(a);
    }
    return p;
}

inline Path gridRect(Random& r)
{
    const Point at = r.cell(0, 6) * 10.0, size = r.cell(1, 4) * 10.0;
    Path p = shape::rectPath({at.x, at.y, at.x + size.x, at.y + size.y});
    if (r.whole(0, 1) != 0)
        std::swap(p.anchors[1], p.anchors[3]); // the other way round
    return p;
}

inline Path gridEllipse(Random& r)
{
    const Point at = r.cell(0, 4) * 10.0;
    const double radius = r.whole(1, 3) * 10.0;
    return shape::ellipsePath({at.x - radius, at.y - radius, at.x + radius, at.y + radius});
}

inline Path touching(Random& r)
{
    const double radius = r.whole(1, 4) * 5.0;
    const int column = r.whole(0, 8);
    const double y = r.whole(0, 1) * 10.0;
    double x = column * 5.0;
    if (r.whole(0, 2) == 0)
        x += std::pow(10.0, -r.whole(2, 9)); // nearly touching
    return shape::ellipsePath({x - radius, y - radius, x + radius, y + radius});
}

// Anything a damaged file or a careless hand could leave behind.
inline Path hostile(Random& r)
{
    Path p;
    p.closed = r.whole(0, 3) != 0;
    for (int i = 0, n = r.whole(1, 5); i < n; ++i)
    {
        Anchor a;
        a.pos = r.cell(0, 3) * 10.0;
        if (r.whole(0, 2) == 0)
        {
            a.in = r.cell(-2, 2) * 10.0;
            a.out = r.cell(-2, 2) * 10.0;
        }
        p.anchors.push_back(a);
    }
    return p;
}

inline void nudge(Random& r, std::vector<Path>& paths)
{
    const double size = std::pow(10.0, -r.whole(2, 10));
    for (Path& p : paths)
        for (Anchor& a : p.anchors)
            a.pos = a.pos + r.point(-size, size);
}

inline void place(Random& r, BooleanOperand& a, BooleanOperand& b)
{
    const double scale = std::pow(10.0, r.whole(-2, 4));
    const double away = std::pow(10.0, r.whole(0, 5));
    const double angle = r.real(0, 6.3);
    auto turn = [&](Point v)
    { return Point{v.x * std::cos(angle) - v.y * std::sin(angle), v.x * std::sin(angle) + v.y * std::cos(angle)} * scale; };
    for (BooleanOperand* o : {&a, &b})
        for (Path& p : o->paths)
            for (Anchor& anchor : p.anchors)
            {
                anchor.pos = turn(anchor.pos) + Point{away, away};
                anchor.in = turn(anchor.in);
                anchor.out = turn(anchor.out);
            }
}

inline Path shapeOf(Random& r, Kind kind)
{
    switch (kind)
    {
    case Kind::Blobs:
    case Kind::NearBlobs: return blob(r);
    case Kind::GridRects: return gridRect(r);
    case Kind::Tangents: return touching(r);
    case Kind::Hostile: return hostile(r);
    default: return r.whole(0, 1) != 0 ? gridEllipse(r) : gridRect(r);
    }
}

inline void makePair(Random& r, Kind kind, BooleanOperand& a, BooleanOperand& b)
{
    const bool curvy = kind == Kind::Blobs || kind == Kind::NearBlobs;
    for (BooleanOperand* o : {&a, &b})
    {
        for (int i = 0, n = r.whole(1, curvy ? 2 : 3); i < n; ++i)
            o->paths.push_back(shapeOf(r, kind));
        o->fillRule = r.whole(0, 3) == 0 ? ShapeFillRule::EvenOdd : ShapeFillRule::NonZero;
    }
    if (kind == Kind::NearCopies || kind == Kind::NearBlobs)
    {
        b = a;
        nudge(r, b.paths);
    }
    if (kind == Kind::FarAndScaled)
        place(r, a, b);
}
} // namespace stress
