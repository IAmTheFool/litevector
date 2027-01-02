#pragma once
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/shape.hpp"
#include "core/document/stroke_geometry.hpp"
#include "core/geometry/boolean/boolean.hpp"
#include "core/geometry/stroke_pieces.hpp"

// The area a stroke paints, as closed paths: what Outline Stroke makes.
namespace stroke
{
// More dashes than this would stall the app for a result nobody can edit.
inline constexpr double kMaxDashes = 2000;

namespace detail
{
// A stretch of a path that is stroked without a break.
struct Run
{
    std::vector<Cubic> segments;
    bool closed = false;
};

// The segments of a path, without those that are a single point.
inline Run runOf(const Path& path)
{
    Run run{{}, path.closed};
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
        if (const Cubic c = path.segment(i); !isZero(pathsimplify::startDirection(c)))
            run.segments.push_back(c);
    return run;
}

inline bool addRun(std::vector<Path>& out, const Run& run, const ShapeStyle& style, double half)
{
    const std::vector<Cubic>& s = run.segments;
    if (s.empty())
        return true;
    for (const Cubic& c : s)
        if (!addSegment(out, c, half))
            return false;
    for (std::size_t i = 0; i + 1 < s.size() + (run.closed ? 1 : 0); ++i)
    {
        const Cubic &before = s[i], &after = s[(i + 1) % s.size()];
        addJoin(out, before.p3, pathsimplify::endDirection(before), pathsimplify::startDirection(after), half,
                style.join, style.miterLimit);
    }
    if (!run.closed)
    {
        addCap(out, s.front().p0, -pathsimplify::startDirection(s.front()), half, style.cap);
        addCap(out, s.back().p3, pathsimplify::endDirection(s.back()), half, style.cap);
    }
    return true;
}
} // namespace detail

// The outline of the stroke that `style` draws along `paths`: empty when it
// paints nothing. Nothing is returned when there are too many dashes or the
// pieces could not be united.
inline std::optional<std::vector<Path>> outline(const std::vector<Path>& paths, const ShapeStyle& style)
{
    const double half = static_cast<double>(style.strokeWidth) / 2;
    BooleanOperand pieces;
    const std::vector<float> pattern = dashPatternOf(style);
    for (const Path& path : paths)
    {
        if (pattern.empty())
        {
            if (!detail::addRun(pieces.paths, detail::runOf(path), style, half))
                return std::nullopt;
            continue;
        }
        const auto cut = dashing::cut(path, pattern, static_cast<double>(style.dashOffset), style.fitDashes, kMaxDashes);
        if (!cut)
            return std::nullopt;
        for (const Path& dash : *cut)
            if (!detail::addRun(pieces.paths, detail::runOf(dash), style, half))
                return std::nullopt;
    }
    return boolean::compute(pieces, {}, BooleanOp::Unite);
}

// The outline of a shape's stroke as it is drawn: aligned, dashed and with its arrowheads.
inline std::optional<std::vector<Path>> outline(const Shape& s)
{
    if (plainStroke(s))
        return outline(drawnPaths(s).inExpression(), s.style);
    BooleanOperand pieces;
    for (const StrokePart& part : strokeParts(s))
    {
        ShapeStyle pen = s.style;
        pen.align = StrokeAlign::Center;
        pen.strokeWidth = part.width;
        pen.join = part.join;
        if (part.dashes.empty()) // solid, or the paths are the dashes already
            pen.dash = 0.0f;
        auto area = outline(part.paths.get(), pen);
        if (!area)
            return std::nullopt;
        pieces.paths.insert(pieces.paths.end(), area->begin(), area->end());
    }
    const std::vector<Path> heads = arrows::heads(s);
    pieces.paths.insert(pieces.paths.end(), heads.begin(), heads.end());
    return boolean::compute(pieces, {}, BooleanOp::Unite);
}
} // namespace stroke
