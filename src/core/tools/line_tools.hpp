#pragma once
#include <cmath>
#include "core/tools/box_tools.hpp"

// The tools that share the Line tool's slot and look (no fill): arc, spiral and
// the two grids. What they draw is an ordinary path, not a live shape.
class LineLikeTool : public ShapeTool
{
protected:
    ShapeStyle styleFor(const ShapeStyle& current) const override { return shape::lineStyle(current); }
};

// A quarter ellipse from the press to the release. Shift makes it a quarter
// circle, Alt bulges it the other way.
class ArcTool final : public LineLikeTool
{
protected:
    std::optional<Made> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        if (mods.shift)
        {
            const Bounds box = shape::makeBox(start, end, true, false);
            end = {end.x < start.x ? box.x0 : box.x1, end.y < start.y ? box.y0 : box.y1};
        }
        if (distance(start, end) < minDist)
            return std::nullopt;
        return Made{{shape::arcPath(start, end, mods.alt)}, std::nullopt};
    }
};

// A spiral dragged from its center: the outer end follows the pointer, Shift turns
// it in 45 degree steps.
class SpiralTool final : public LineLikeTool
{
protected:
    std::optional<Made> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        if (mods.shift)
            end = shape::constrainLine(start, end);
        const double r = distance(start, end);
        if (r < minDist)
            return std::nullopt;
        return Made{{shape::spiralPath(start, r, std::atan2(end.y - start.y, end.x - start.x), options_.spiralSegments,
                                       options_.spiralDecay / 100.0)},
                    std::nullopt};
    }
};

// A grid filling the dragged box. Shift makes it square, Alt draws from the center.
class GridTool : public LineLikeTool
{
protected:
    std::optional<Made> make(Point start, Point end, const PointerMods& mods, double minDist) const override
    {
        const Bounds box = shape::makeBox(start, end, mods.shift, mods.alt);
        if (box.width() < minDist || box.height() < minDist)
            return std::nullopt;
        return Made{paths(box), std::nullopt};
    }
    virtual std::vector<Path> paths(const Bounds& box) const = 0;
};

class RectGridTool final : public GridTool
{
    std::vector<Path> paths(const Bounds& box) const override
    {
        return shape::rectGridPaths(box, options_.gridRows, options_.gridColumns);
    }
};

class PolarGridTool final : public GridTool
{
    std::vector<Path> paths(const Bounds& box) const override
    {
        return shape::polarGridPaths(box, options_.polarRings, options_.polarSectors);
    }
};
