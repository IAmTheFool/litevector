#pragma once
#include <algorithm>
#include <cmath>
#include "core/style/style_defaults.hpp"
#include "core/tools/shape_tool.hpp"

// A rectangle: four corner anchors. Shift makes a square, Alt draws from the
// center. Kept only if both sides are at least `minDist`.
class RectTool final : public ShapeTool
{
protected:
    std::optional<Path> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        const Bounds box = shape::makeBox(start, end, mods.shift, mods.alt);
        if (box.width() < minDist || box.height() < minDist)
            return std::nullopt;
        return shape::rectPath(box);
    }
};

// An ellipse inscribed in the dragged box: four smooth anchors. Shift makes a
// circle, Alt draws from the center.
class EllipseTool final : public ShapeTool
{
protected:
    std::optional<Path> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        const Bounds box = shape::makeBox(start, end, mods.shift, mods.alt);
        if (box.width() < minDist || box.height() < minDist)
            return std::nullopt;
        return shape::ellipsePath(box);
    }
};

// A straight line of two anchors. Shift snaps it to 45 degrees, Alt draws it from
// its middle. It has no fill, and a stroke even when the current style has none.
class LineTool final : public ShapeTool
{
protected:
    std::optional<Path> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        if (mods.shift)
            end = shape::constrainLine(start, end);
        if (distance(start, end) < minDist)
            return std::nullopt;
        if (mods.alt)
            return shape::linePath(start * 2.0 - end, end);
        return shape::linePath(start, end);
    }
    ShapeStyle styleFor(const ShapeStyle& current) const override
    {
        ShapeStyle s = current;
        s.fill.reset();
        if (!s.stroke)
            s.stroke = kDefaultLineColor;
        return s;
    }
};

// A regular polygon, dragged from its center: the first corner follows the
// pointer, Shift keeps the polygon upright.
class PolygonTool final : public ShapeTool
{
public:
    static constexpr int kSides = 6;

protected:
    std::optional<Path> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        const double r = distance(start, end);
        if (r < minDist)
            return std::nullopt;
        const double angle = mods.shift ? -shape::kPi / 2 : std::atan2(end.y - start.y, end.x - start.x);
        return shape::polygonPath(start, r, kSides, angle);
    }
};

// A star dragged from its center: the first tip follows the pointer, Shift keeps
// the star upright.
class StarTool final : public ShapeTool
{
public:
    static constexpr int kPoints = 5;
    static constexpr double kInnerRatio = 0.5; // inner radius / outer radius

protected:
    std::optional<Path> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        const double r = distance(start, end);
        if (r < minDist)
            return std::nullopt;
        const double angle = mods.shift ? -shape::kPi / 2 : std::atan2(end.y - start.y, end.x - start.x);
        return shape::starPath(start, r, r * kInnerRatio, kPoints, angle);
    }
};
