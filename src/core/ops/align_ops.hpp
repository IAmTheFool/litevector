#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/object_bounds.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/affine.hpp"
#include "core/ops/selection_ops.hpp"

enum class Alignment
{
    Left,
    HCenter,
    Right,
    Top,
    VCenter,
    Bottom,
};

// What Align and Distribute work against.
enum class AlignTo
{
    Selection, // the box around the selected things (a single one uses the artboard)
    Artboard,  // the active artboard
    Key,       // the selection's key object, which does not move
};

enum class Axis
{
    Horizontal,
    Vertical,
};

struct AlignSettings
{
    AlignTo to = AlignTo::Selection;
    bool autoSpacing = true; // Distribute Spacing shares out the room there is
    double spacing = 0.0;    // otherwise this gap, in document units
};

// All of these move whole things (a group's shapes together) as one undo step and
// return false when nothing moved.
namespace alignops
{
namespace detail
{
// One selected thing: a shape, or a group with its shapes.
struct Unit
{
    NodeId item = 0;
    std::vector<Shape> shapes;
    Bounds box;
    Point delta{};
};

inline std::vector<Unit> units(const Drawing& d, const Selection& sel, bool preview)
{
    std::vector<Unit> out;
    for (NodeId item : orderedItems(d.document(), sel.ids()))
    {
        Unit u;
        u.item = item;
        for (NodeId id : editableShapesUnder(d.document(), item))
            if (const Shape* s = d.find(id))
                u.shapes.push_back(*s);
        if (const auto box = objectBox(d.document(), item, preview))
        {
            u.box = box->visible;
            out.push_back(std::move(u));
        }
    }
    return out;
}

inline const Unit* keyUnit(const std::vector<Unit>& units, const Selection& sel)
{
    for (const Unit& u : units)
        if (u.item == sel.key())
            return &u;
    return nullptr;
}

inline Bounds boundsOfAll(const std::vector<Unit>& units)
{
    std::optional<Bounds> all;
    for (const Unit& u : units)
        all = unitedBounds(all, u.box);
    return all.value_or(Bounds{});
}

inline Bounds boardBox(const Drawing& d, std::size_t artboard)
{
    return artboardBounds(d.document().artboards[artboardIndex(d.document(), artboard)]);
}

inline bool apply(Drawing& d, std::vector<Unit>& units)
{
    std::vector<Shape> changed;
    for (Unit& u : units)
    {
        if (isZero(u.delta))
            continue;
        for (Shape& s : u.shapes)
        {
            transformShape(s, Affine::translation(u.delta));
            changed.push_back(std::move(s));
        }
    }
    d.replaceShapes(changed);
    return !changed.empty();
}

inline double low(const Bounds& b, Axis a) { return a == Axis::Horizontal ? b.x0 : b.y0; }
inline double high(const Bounds& b, Axis a) { return a == Axis::Horizontal ? b.x1 : b.y1; }
inline double& along(Point& p, Axis a) { return a == Axis::Horizontal ? p.x : p.y; }

// Shifts every move by the same amount so that the key object stays where it is.
inline void holdKey(std::vector<Unit>& units, const Selection& sel, Axis axis)
{
    double shift = 0.0;
    for (Unit& u : units)
        if (u.item == sel.key())
            shift = along(u.delta, axis);
    for (Unit& u : units)
        along(u.delta, axis) -= shift;
}
} // namespace detail

// Lines every selected thing up on one side or centre of the target. With
// AlignTo::Key and no key object nothing moves.
inline bool align(Drawing& d, const Selection& sel, Alignment how, std::size_t artboard = 0,
                  AlignTo to = AlignTo::Selection, bool preview = false)
{
    std::vector<detail::Unit> units = detail::units(d, sel, preview);
    if (units.empty())
        return false;
    Bounds target;
    if (to == AlignTo::Key)
    {
        const detail::Unit* key = detail::keyUnit(units, sel);
        if (!key)
            return false;
        target = key->box;
    }
    else if (to == AlignTo::Artboard || units.size() == 1)
        target = detail::boardBox(d, artboard);
    else
        target = detail::boundsOfAll(units);

    for (detail::Unit& u : units)
    {
        const Bounds& b = u.box;
        switch (how)
        {
        case Alignment::Left: u.delta.x = target.x0 - b.x0; break;
        case Alignment::HCenter: u.delta.x = target.center().x - b.center().x; break;
        case Alignment::Right: u.delta.x = target.x1 - b.x1; break;
        case Alignment::Top: u.delta.y = target.y0 - b.y0; break;
        case Alignment::VCenter: u.delta.y = target.center().y - b.center().y; break;
        case Alignment::Bottom: u.delta.y = target.y1 - b.y1; break;
        }
    }
    return detail::apply(d, units);
}

// Distribute objects: makes the chosen edges or centres of the things evenly
// spaced. The first and last stay (with AlignTo::Artboard they go to the
// artboard's sides, and with AlignTo::Key the key object is the one that stays).
inline bool distribute(Drawing& d, const Selection& sel, Alignment how, std::size_t artboard = 0,
                       AlignTo to = AlignTo::Selection, bool preview = false)
{
    std::vector<detail::Unit> units = detail::units(d, sel, preview);
    if (units.size() < (to == AlignTo::Artboard ? 2u : 3u) || (to == AlignTo::Key && !detail::keyUnit(units, sel)))
        return false;
    const bool horizontal = how == Alignment::Left || how == Alignment::HCenter || how == Alignment::Right;
    const Axis axis = horizontal ? Axis::Horizontal : Axis::Vertical;
    // Where in the box the chosen point is: 0 the low side, 1 the high one.
    const double at = how == Alignment::Left || how == Alignment::Top       ? 0.0
                      : how == Alignment::Right || how == Alignment::Bottom ? 1.0
                                                                            : 0.5;
    const auto point = [&](const detail::Unit& u) { return std::lerp(detail::low(u.box, axis), detail::high(u.box, axis), at); };
    std::ranges::stable_sort(units, {}, point);

    double first = point(units.front()), last = point(units.back());
    if (to == AlignTo::Artboard)
    {
        const Bounds board = detail::boardBox(d, artboard);
        first += detail::low(board, axis) - detail::low(units.front().box, axis);
        last += detail::high(board, axis) - detail::high(units.back().box, axis);
    }
    const double step = (last - first) / static_cast<double>(units.size() - 1);
    for (std::size_t i = 0; i < units.size(); ++i)
        detail::along(units[i].delta, axis) = first + step * static_cast<double>(i) - point(units[i]);
    if (to == AlignTo::Key)
        detail::holdKey(units, sel, axis);
    return detail::apply(d, units);
}

// Distribute spacing: the same gap between each thing and the next, taken in the
// order of their centres. With `gap` that is the gap, and the first thing (or the
// key object) stays; with AlignTo::Artboard the first goes to the artboard's
// side. Without it the room between the outer sides (of the first and last thing,
// or of the artboard) is shared out, which needs three things, or two on an artboard.
inline bool distributeSpacing(Drawing& d, const Selection& sel, Axis axis, std::optional<double> gap = std::nullopt,
                              std::size_t artboard = 0, AlignTo to = AlignTo::Selection, bool preview = false)
{
    std::vector<detail::Unit> units = detail::units(d, sel, preview);
    const std::size_t needed = gap || to == AlignTo::Artboard ? 2u : 3u;
    if (units.size() < needed || (gap && !std::isfinite(*gap)) || (to == AlignTo::Key && !detail::keyUnit(units, sel)))
        return false;
    std::ranges::stable_sort(units, {}, [axis](const detail::Unit& u) { return detail::low(u.box, axis) + detail::high(u.box, axis); });

    const Bounds board = detail::boardBox(d, artboard);
    double position = to == AlignTo::Artboard ? detail::low(board, axis) : detail::low(units.front().box, axis);
    double space = gap.value_or(0.0);
    if (!gap)
    {
        double room = (to == AlignTo::Artboard ? detail::high(board, axis) : detail::high(units.back().box, axis)) - position;
        for (const detail::Unit& u : units)
            room -= detail::high(u.box, axis) - detail::low(u.box, axis);
        space = room / static_cast<double>(units.size() - 1);
    }
    for (detail::Unit& u : units)
    {
        detail::along(u.delta, axis) = position - detail::low(u.box, axis);
        position += detail::high(u.box, axis) - detail::low(u.box, axis) + space;
    }
    if (to == AlignTo::Key)
        detail::holdKey(units, sel, axis);
    return detail::apply(d, units);
}
} // namespace alignops
