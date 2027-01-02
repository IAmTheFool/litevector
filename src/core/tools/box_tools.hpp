#pragma once
#include <algorithm>
#include <cmath>
#include "core/style/style_defaults.hpp"
#include "core/tools/shape_tool.hpp"

namespace shape
{
// Puts the unit circle at `center`, with radius `r`, turned by `angle`.
inline Affine aroundCenter(Point center, double r, double angle)
{
    return Affine::translation(center).after(Affine::rotation({0, 0}, angle).after(Affine::scaling({0, 0}, r, r)));
}
// No fill, and a stroke even when the current style has none: the look of the
// tools that draw lines.
inline ShapeStyle lineStyle(ShapeStyle s)
{
    s.fill.reset();
    if (!s.stroke)
        s.stroke = Paint{kDefaultLineColor};
    return s;
}
} // namespace shape

// A rectangle with the corners of the options: one anchor for a sharp corner, two
// for a cut one. Shift makes a square, Alt draws from the center. Kept only if both sides are at least `minDist`.
class RectTool final : public ShapeTool
{
protected:
    std::optional<Made> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        const Bounds box = shape::makeBox(start, end, mods.shift, mods.alt);
        if (box.width() < minDist || box.height() < minDist)
            return std::nullopt;
        LiveShape live;
        live.kind = LiveKind::Rect;
        live.width = box.width();
        live.height = box.height();
        live.corners = options_.corners;
        live.placement = Affine::translation({box.x0, box.y0});
        return Made{{livePath(live)}, live};
    }
};

// An ellipse inscribed in the dragged box, or the pie slice of it that the options
// ask for. Shift makes a circle, Alt draws from the center.
class EllipseTool final : public ShapeTool
{
protected:
    std::optional<Made> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        const Bounds box = shape::makeBox(start, end, mods.shift, mods.alt);
        if (box.width() < minDist || box.height() < minDist)
            return std::nullopt;
        LiveShape live;
        live.kind = LiveKind::Ellipse;
        live.width = box.width();
        live.height = box.height();
        live.pieStart = options_.pieStart;
        live.pieEnd = options_.pieEnd;
        live.placement = Affine::translation({box.x0, box.y0});
        return Made{{livePath(live)}, live};
    }
};

// A straight line of two anchors. Shift snaps it to 45 degrees, Alt draws it from
// its middle. It has no fill, and a stroke even when the current style has none.
class LineTool final : public ShapeTool
{
protected:
    std::optional<Made> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        if (mods.shift)
            end = shape::constrainLine(start, end);
        if (distance(start, end) < minDist)
            return std::nullopt;
        if (mods.alt)
            return Made{{shape::linePath(start * 2.0 - end, end)}, std::nullopt};
        return Made{{shape::linePath(start, end)}, std::nullopt};
    }
    ShapeStyle styleFor(const ShapeStyle& current) const override { return shape::lineStyle(current); }
};

// A regular polygon, dragged from its center: the first corner follows the
// pointer, Shift keeps the polygon upright.
class PolygonTool final : public ShapeTool
{
protected:
    std::optional<Made> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        const double r = distance(start, end);
        if (r < minDist)
            return std::nullopt;
        const double angle = mods.shift ? -shape::kPi / 2 : std::atan2(end.y - start.y, end.x - start.x);
        LiveShape live;
        live.kind = LiveKind::Polygon;
        live.count = std::clamp(options_.polygonSides, kMinLiveCount, kMaxLiveCount);
        live.placement = shape::aroundCenter(start, r, angle);
        return Made{{livePath(live)}, live};
    }
};

// A star dragged from its center: the first tip follows the pointer, Shift keeps
// the star upright.
class StarTool final : public ShapeTool
{
protected:
    std::optional<Made> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        const double r = distance(start, end);
        if (r < minDist)
            return std::nullopt;
        const double angle = mods.shift ? -shape::kPi / 2 : std::atan2(end.y - start.y, end.x - start.x);
        LiveShape live;
        live.kind = LiveKind::Star;
        live.count = std::clamp(options_.starPoints, kMinLiveCount, kMaxLiveCount);
        live.innerPercent = std::clamp(options_.starInnerPercent, 1, 99);
        live.placement = shape::aroundCenter(start, r, angle);
        return Made{{livePath(live)}, live};
    }
};
