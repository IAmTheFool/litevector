#pragma once
#include <algorithm>
#include <array>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/shape.hpp"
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

// The length up to each of the equal steps in t.
inline std::array<double, 65> lengths(const Cubic& c)
{
    std::array<double, 65> out{};
    Point last = c.p0;
    for (std::size_t i = 1; i < out.size(); ++i)
    {
        const Point next = c.at(static_cast<double>(i) / 64.0);
        out[i] = out[i - 1] + distance(last, next);
        last = next;
    }
    return out;
}

inline double parameterAt(const std::array<double, 65>& table, double length)
{
    const auto it = std::lower_bound(table.begin(), table.end(), length);
    if (it == table.begin())
        return 0.0;
    if (it == table.end())
        return 1.0;
    const auto i = static_cast<double>(it - table.begin());
    const double before = *(it - 1);
    return (i - 1 + (length - before) / (*it - before)) / 64.0;
}

// The path cut into its dashes. The pattern starts where the path does.
inline std::optional<std::vector<Run>> dashes(const Run& whole, double dash, double gap)
{
    double total = 0;
    for (const Cubic& c : whole.segments)
        total += lengths(c).back();
    if (total / (dash + gap) > kMaxDashes)
        return std::nullopt;
    std::vector<Run> out;
    Run current;
    bool on = true;
    double left = dash; // of the dash or gap being walked
    for (const Cubic& c : whole.segments)
    {
        const std::array<double, 65> table = lengths(c);
        double at = 0;
        while (at < table.back())
        {
            const double step = std::min(left, table.back() - at);
            const double t0 = parameterAt(table, at), t1 = parameterAt(table, at + step);
            if (on && t1 - t0 > 1e-9)
                current.segments.push_back(bezier::piece(c, t0, t1));
            at += step;
            left -= step;
            if (left > 1e-9)
                break; // the dash goes on into the next segment
            if (on && !current.segments.empty())
                out.push_back(std::exchange(current, {}));
            on = !on;
            left = on ? dash : gap;
        }
    }
    if (!current.segments.empty())
        out.push_back(std::move(current));
    return out;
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
    for (const Path& path : paths)
    {
        const detail::Run whole = detail::runOf(path);
        if (style.dash <= 0.0f)
        {
            if (!detail::addRun(pieces.paths, whole, style, half))
                return std::nullopt;
            continue;
        }
        const auto runs = detail::dashes(whole, static_cast<double>(style.dash), static_cast<double>(dashGapOf(style)));
        if (!runs)
            return std::nullopt;
        for (const detail::Run& run : *runs)
            if (!detail::addRun(pieces.paths, run, style, half))
                return std::nullopt;
    }
    return boolean::compute(pieces, {}, BooleanOp::Unite);
}
} // namespace stroke
