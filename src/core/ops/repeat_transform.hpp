#pragma once
#include <cmath>
#include <numbers>
#include <optional>
#include <variant>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/ops/clipboard_ops.hpp"
#include "core/ops/transform_ops.hpp"

// A transform that can be done again (Transform Again): one Affine for the whole
// selection, or Transform Each, and whether it moves the objects or a copy of them.
namespace xform
{
// Transform Each: every selected thing (a group is one) is scaled, mirrored and
// turned about its own reference point, then moved.
struct Each
{
    double scaleX = 1, scaleY = 1; // factors; 1 leaves the size
    double moveX = 0, moveY = 0;   // document units
    double angle = 0;              // degrees, clockwise on screen
    bool reflectX = false;         // mirror left and right
    bool reflectY = false;         // mirror top and bottom
    Ref ref = Ref::Center;
};

struct Repeat
{
    std::variant<Affine, Each> what;
    bool copy = false;
};

inline double radians(double degrees) { return degrees * std::numbers::pi / 180.0; }

// What `e` does to a thing whose box is `b`.
inline Affine eachAffine(const Each& e, const Bounds& b)
{
    const Point p = refPoint(b, e.ref);
    const Affine size = Affine::scaling(p, e.reflectX ? -e.scaleX : e.scaleX, e.reflectY ? -e.scaleY : e.scaleY);
    return Affine::translation({e.moveX, e.moveY}).after(Affine::rotation(p, radians(e.angle)).after(size));
}

// Mirrors across the line through `origin` at `degrees` (0 is horizontal, 90 vertical).
inline Affine reflection(Point origin, double degrees)
{
    const Affine turn = Affine::rotation(origin, radians(degrees));
    const Affine back = Affine::rotation(origin, radians(-degrees));
    return turn.after(Affine::scaling(origin, 1, -1).after(back));
}

// Slants by `degrees` along the axis through `origin` at `axisDegrees`. A positive
// angle on a horizontal axis leans the top to the right.
inline Affine shearing(Point origin, double degrees, double axisDegrees)
{
    const double k = -std::tan(radians(degrees));
    const Affine slant{1, 0, k, 1, -k * origin.y, 0};
    const Affine turn = Affine::rotation(origin, radians(axisDegrees));
    const Affine back = Affine::rotation(origin, radians(-axisDegrees));
    return turn.after(slant.after(back));
}

// Art is kept within this distance of the origin, so that repeating a transform
// cannot run it off to numbers that mean nothing.
inline constexpr double kFarthest = 1e7;

namespace repeat_detail
{
inline void boundsOf(const Subtree& t, std::optional<Bounds>& all)
{
    if (const Shape* s = std::get_if<Shape>(&t.content))
        all = unitedBounds(all, pathsBounds(outlinePaths(*s).inExpression()));
    for (const Subtree& c : t.children)
        boundsOf(c, all);
}

// Transforms the shape. False when it ends up too far away (or is not a number).
inline bool place(Shape& s, const Affine& m, bool scaleStrokes)
{
    transformShape(s, m, scaleStrokes);
    bool ok = true;
    if (const auto b = pathsBounds(outlinePaths(s).inExpression()))
        for (const double v : {b->x0, b->y0, b->x1, b->y1})
            ok = ok && std::fabs(v) <= kFarthest;
    return ok;
}

inline bool placeTree(Subtree& t, const Affine& m, bool scaleStrokes)
{
    bool ok = true;
    if (Shape* s = std::get_if<Shape>(&t.content))
        ok = place(*s, m, scaleStrokes);
    for (Subtree& c : t.children)
        ok = placeTree(c, m, scaleStrokes) && ok;
    return ok;
}
} // namespace repeat_detail

enum class Outcome { Done, Nothing, TooFar };

// Does `r` to the selection as one undo step. A copy goes on top inside `parent`
// and becomes the selection, so that doing it again carries on from the copy.
inline Outcome perform(Drawing& d, Selection& sel, const Repeat& r, NodeId parent, bool scaleStrokes)
{
    const Each* each = std::get_if<Each>(&r.what);
    const auto affineFor = [&](const std::optional<Bounds>& box) -> Affine
    {
        if (!each)
            return std::get<Affine>(r.what);
        return box ? eachAffine(*each, *box) : Affine{};
    };

    if (r.copy)
    {
        std::vector<Subtree> trees = clipops::selectedSubtrees(d, sel);
        if (trees.empty() || parent == 0)
            return Outcome::Nothing;
        for (Subtree& t : trees)
        {
            std::optional<Bounds> box;
            repeat_detail::boundsOf(t, box);
            if (!repeat_detail::placeTree(t, affineFor(box), scaleStrokes))
                return Outcome::TooFar;
        }
        sel.set(d.addSubtrees(std::move(trees), parent));
        return Outcome::Done;
    }

    std::vector<Shape> changed;
    for (const NodeId item : orderedItems(d.document(), sel.ids()))
    {
        Selection one;
        one.only(item);
        std::vector<Shape> shapes = selops::selectedShapes(d, one);
        std::optional<Bounds> box;
        for (const Shape& s : shapes)
            box = unitedBounds(box, pathsBounds(outlinePaths(s).inExpression()));
        const Affine m = affineFor(box);
        for (Shape& s : shapes)
        {
            const Shape before = s;
            if (!repeat_detail::place(s, m, scaleStrokes))
                return Outcome::TooFar;
            if (!(s == before))
                changed.push_back(std::move(s));
        }
    }
    if (changed.empty())
        return Outcome::Nothing;
    d.replaceShapes(changed);
    return Outcome::Done;
}
} // namespace xform
