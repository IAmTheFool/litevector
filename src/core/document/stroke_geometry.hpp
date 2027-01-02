#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>
#include "core/document/arrow_geometry.hpp"
#include "core/document/shape.hpp"
#include "core/geometry/dashes.hpp"
#include "core/geometry/offset_paths.hpp"
#include "core/geometry/variable_stroke.hpp"

// What has to be stroked, centred, to draw a shape's stroke. The canvas, the
// SVG, PDF and PNG output, hit testing and Outline Stroke all ask here, so that
// alignment and fitted dashes are the same in each.

// Paths stroked with one width, join and dash array. Cap, miter limit and paint
// are the shape's.
struct StrokePart
{
    DrawnPaths paths;
    float width = 0;
    StrokeJoin join = StrokeJoin::Miter;
    std::vector<float> dashes; // empty: solid (also when the paths are the dashes)
    float dashOffset = 0;
};

inline constexpr double kMostFittedDashes = 1e5;

// Whether the stroke is simply the shape's drawn paths with its style.
inline bool plainStroke(const Shape& s)
{
    return s.style.align == StrokeAlign::Center && !(s.style.fitDashes && s.style.dash > 0.0f) && !hasArrowheads(s) &&
           s.style.widths.empty();
}

// How far the line of the stroke reaches from the path, miter tips apart.
inline double lineReach(const Shape& s)
{
    const auto width = static_cast<double>(s.style.strokeWidth);
    if (!s.style.widths.empty())
        return width / 2 * width::widest(s.style.widths);
    if (s.style.align == StrokeAlign::Outside)
        return width;
    if (s.style.align == StrokeAlign::Inside)
        for (const Path& p : s.subpaths)
            if (p.closed)
                return isFrameText(s) ? width / 2 : 0.0;
    return width / 2;
}

// The same with the arrowheads.
inline double strokeReach(const Shape& s)
{
    double reach = lineReach(s);
    if (hasArrowheads(s))
    {
        const float scale = std::max(s.style.startArrowScale, s.style.endArrowScale);
        reach = std::max(reach, arrows::kReach * static_cast<double>(s.style.strokeWidth * scale));
    }
    return reach;
}

namespace strokedetail
{
// The closed paths moved half a width to their side, grouped by the width each
// is stroked with. A path too narrow for that is moved as far as it can be and
// stroked thinner, so an inside stroke never leaves the shape.
inline std::vector<StrokePart> aligned(const std::vector<Path>& drawn, const ShapeStyle& st)
{
    const bool inside = st.align == StrokeAlign::Inside;
    // The corners of an inside stroke are the shape's own, whatever the join.
    const StrokeJoin join = inside ? StrokeJoin::Miter : st.join;
    struct Group
    {
        float width;
        StrokeJoin join;
        std::vector<Path> paths;
    };
    std::vector<Group> groups;
    const auto put = [&groups](Path path, float width, StrokeJoin j)
    {
        for (Group& g : groups)
            if (g.width == width && g.join == j)
            {
                g.paths.push_back(std::move(path));
                return;
            }
        groups.push_back({width, j, {std::move(path)}});
    };
    for (std::size_t i = 0; i < drawn.size(); ++i)
    {
        if (!drawn[i].closed || drawn[i].segmentCount() == 0)
        {
            put(drawn[i], st.strokeWidth, st.join);
            continue;
        }
        const double half = static_cast<double>(st.strokeWidth) / 2, sign = inside ? -1.0 : 1.0;
        auto moved = selops::detail::offsetOne(drawn, i, sign * half, st.join, st.miterLimit);
        double used = half;
        if (!moved)
        {
            double low = 0, high = half;
            for (int step = 0; step < 16; ++step)
            {
                const double mid = (low + high) / 2;
                (selops::detail::offsetOne(drawn, i, sign * mid, st.join, st.miterLimit) ? low : high) = mid;
            }
            used = low * 0.98; // short of the point where it folds flat
            if (used > 0)
                moved = selops::detail::offsetOne(drawn, i, sign * used, st.join, st.miterLimit);
        }
        if (moved)
            put(std::move(*moved), static_cast<float>(2 * used), join);
    }
    std::vector<StrokePart> out;
    for (Group& g : groups)
        out.push_back({DrawnPaths(std::move(g.paths)), g.width, g.join, {}, 0});
    return out;
}
} // namespace strokedetail

// The canvas and PDF viewers put two caps where a dash runs through the start of
// a closed path; the rasterizer and SVG join it. For those two, such a part is
// given as the dashes themselves, which look the same everywhere.
inline void joinStartDashes(StrokePart& part)
{
    double period = 0;
    for (const float v : part.dashes)
        period += static_cast<double>(v);
    if (!(period > 0))
        return;
    const auto on = [&part, period](double at)
    {
        double phase = std::fmod(static_cast<double>(part.dashOffset) + at, period);
        std::size_t i = 0;
        for (; i + 1 < part.dashes.size() && phase >= static_cast<double>(part.dashes[i]); ++i)
            phase -= static_cast<double>(part.dashes[i]);
        return i % 2 == 0;
    };
    bool through = false;
    for (const Path& path : part.paths)
    {
        double length = 0;
        for (std::size_t i = 0; i < path.segmentCount(); ++i)
            length += dashing::detail::lengths(path.segment(i)).back();
        through = through || (path.closed && on(0) && on(std::max(0.0, length - 1e-3)));
    }
    if (!through)
        return;
    std::vector<Path> cut;
    for (const Path& path : part.paths)
    {
        const auto dashes = dashing::cut(path, part.dashes, static_cast<double>(part.dashOffset), false, kMostFittedDashes);
        if (!dashes)
            return; // too many to cut: leave them to the renderer
        cut.insert(cut.end(), dashes->begin(), dashes->end());
    }
    part.paths = DrawnPaths(std::move(cut));
    part.dashes.clear();
}

// The areas that are filled with the stroke's paint, non-zero: a stroke whose
// width varies, and the arrowheads. Without `withDashes` as for strokeParts.
inline std::vector<Path> strokeFills(const Shape& s, bool withDashes = true)
{
    const ShapeStyle& st = s.style;
    std::vector<Path> heads = arrows::heads(s);
    if (st.widths.empty() || !(st.strokeWidth > 0.0f))
        return heads;
    DrawnPaths line = drawnPaths(s);
    if (hasArrowheads(s))
        line = DrawnPaths(arrows::build(line.get(), st).line);
    const stroke::VariablePen pen{static_cast<double>(st.strokeWidth) / 2,
                                  st.widths,
                                  st.cap,
                                  st.join,
                                  static_cast<double>(st.miterLimit),
                                  withDashes ? dashPatternOf(st) : std::vector<float>{},
                                  static_cast<double>(st.dashOffset)};
    std::vector<Path> out = stroke::variablePieces(line.get(), pen);
    out.insert(out.end(), heads.begin(), heads.end());
    return out;
}

// The parts of the stroke of `s`, which must outlive them. Without `withDashes`
// only where the line runs is asked for (hit testing).
inline std::vector<StrokePart> strokeParts(const Shape& s, bool withDashes = true)
{
    const ShapeStyle& st = s.style;
    std::vector<StrokePart> parts;
    if (!st.widths.empty())
        return parts; // all of it is area: strokeFills
    DrawnPaths line = drawnPaths(s);
    if (hasArrowheads(s)) // shortened to meet the heads (arrows::heads gives those)
        line = DrawnPaths(arrows::build(line.get(), st).line);
    if (st.align == StrokeAlign::Center)
        parts.push_back({std::move(line), st.strokeWidth, st.join, {}, 0});
    else
        parts = strokedetail::aligned(line.get(), st);
    const std::vector<float> pattern = withDashes ? dashPatternOf(st) : std::vector<float>{};
    if (pattern.empty())
        return parts;
    for (StrokePart& part : parts)
    {
        if (st.fitDashes)
        {
            std::vector<Path> cut;
            bool tooMany = false;
            for (const Path& path : part.paths)
                if (auto dashes = dashing::cut(path, pattern, 0, true, kMostFittedDashes))
                    cut.insert(cut.end(), dashes->begin(), dashes->end());
                else
                    tooMany = true; // too fine to see: solid
            if (!tooMany)
                part.paths = DrawnPaths(std::move(cut));
        }
        else
        {
            part.dashes = pattern;
            part.dashOffset = st.dashOffset;
        }
    }
    return parts;
}
