#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/path.hpp"
#include "core/geometry/path_simplify.hpp"

// Cuts a path into its dashes, as paths. The rasterizer, Outline Stroke and
// dashes fitted to corners all use this one cutter.
namespace dashing
{
namespace detail
{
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

struct Segment
{
    Cubic c;
    std::array<double, 65> table{};
    double length = 0;
};

// Adds the piece of `s` from `from` to `to` (lengths along it) to the dash.
inline void extend(Path& dash, const Segment& s, double from, double to)
{
    Cubic part;
    if (s.c.isStraight()) // by length, and without handles
    {
        part.p0 = part.p1 = lerp(s.c.p0, s.c.p3, from / s.length);
        part.p2 = part.p3 = lerp(s.c.p0, s.c.p3, to / s.length);
    }
    else
        part = bezier::piece(s.c, parameterAt(s.table, from), parameterAt(s.table, to));
    if (dash.anchors.empty())
        dash.anchors.push_back(Anchor{part.p0, {}, {}, false});
    dash.anchors.back().out = part.p1 - part.p0;
    dash.anchors.push_back(Anchor{part.p3, part.p2 - part.p3, {}, false});
}

// Whether the path turns where `before` hands over to `after`.
inline bool turns(const Cubic& before, const Cubic& after)
{
    const Point a = pathsimplify::endDirection(before), b = pathsimplify::startDirection(after);
    return std::fabs(std::atan2(a.x * b.y - a.y * b.x, dot(a, b))) > 0.02;
}
} // namespace detail

// The dashes of `path`. `pattern` is dash, gap, dash, gap... (an even count) and
// the path starts `offset` into it. With `fit` the pattern is stretched between
// corners so that a dash is centred on every corner and path end. A dash that
// runs through the start of a closed path is one piece. Nothing is returned when
// there would be more than `most` dashes.
inline std::optional<std::vector<Path>> cut(const Path& path, const std::vector<float>& pattern, double offset,
                                            bool fit, double most)
{
    using detail::Segment;
    std::vector<Segment> segments;
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
        if (const Cubic c = path.segment(i); !isZero(pathsimplify::startDirection(c)))
        {
            Segment s{c, detail::lengths(c), 0};
            s.length = c.isStraight() ? distance(c.p0, c.p3) : s.table.back();
            if (c.isStraight())
                s.table.back() = s.length;
            segments.push_back(s);
        }
    double period = 0;
    for (const float v : pattern)
        period += static_cast<double>(v);
    if (segments.empty() || !(period > 0))
        return std::vector<Path>{};

    // Where each stretch begins: the whole path, or from corner to corner.
    std::vector<std::size_t> starts{0};
    if (fit)
    {
        if (path.closed)
            for (std::size_t i = 0; i < segments.size(); ++i)
                if (detail::turns(segments[(i + segments.size() - 1) % segments.size()].c, segments[i].c))
                {
                    std::rotate(segments.begin(), segments.begin() + static_cast<std::ptrdiff_t>(i), segments.end());
                    break;
                }
        for (std::size_t i = 1; i < segments.size(); ++i)
            if (detail::turns(segments[i - 1].c, segments[i].c))
                starts.push_back(i);
    }
    starts.push_back(segments.size());

    double total = 0;
    for (const Segment& s : segments)
        total += s.length;
    const double halves = static_cast<double>(pattern.size()) / 2;
    if ((total / period + static_cast<double>(starts.size())) * halves > most)
        return std::nullopt;

    std::vector<Path> out;
    Path current;
    bool fromStart = false; // the first dash begins where the path does
    bool atEnd = true;      // nothing has been walked yet
    for (std::size_t stretch = 0; stretch + 1 < starts.size(); ++stretch)
    {
        double scale = 1.0, phase = std::fmod(std::max(offset, 0.0), period);
        if (fit)
        {
            double length = 0;
            for (std::size_t i = starts[stretch]; i < starts[stretch + 1]; ++i)
                length += segments[i].length;
            scale = length / (std::max(1.0, std::round(length / period)) * period);
            phase = static_cast<double>(pattern.front()) / 2;
        }
        std::size_t index = 0;
        while (phase >= static_cast<double>(pattern[index]))
        {
            phase -= static_cast<double>(pattern[index]);
            index = (index + 1) % pattern.size();
        }
        double left = (static_cast<double>(pattern[index]) - phase) * scale; // of the dash or gap being walked
        if (index % 2 != 0 && !current.anchors.empty())
            out.push_back(std::exchange(current, {}));
        for (std::size_t i = starts[stretch]; i < starts[stretch + 1]; ++i)
        {
            const Segment& s = segments[i];
            double at = 0;
            while (s.length - at > 1e-9)
            {
                const double step = std::min(left, s.length - at);
                const bool on = index % 2 == 0;
                if (on && step > 1e-9)
                {
                    if (i == 0 && at == 0)
                        fromStart = true;
                    detail::extend(current, s, at, at + step);
                }
                at += step;
                left -= step;
                atEnd = on;
                if (left > 1e-9)
                    break; // it goes on into the next segment
                if (on && !current.anchors.empty())
                    out.push_back(std::exchange(current, {}));
                index = (index + 1) % pattern.size();
                left = static_cast<double>(pattern[index]) * scale;
            }
        }
    }
    const bool runsOn = !current.anchors.empty();
    if (runsOn)
        out.push_back(std::move(current));
    // On a closed path the last dash and the first are one.
    if (path.closed && fromStart && atEnd && runsOn)
    {
        Path& last = out.back();
        if (out.size() == 1) // never off: the whole path
        {
            last.anchors.front().in = last.anchors.back().in;
            last.anchors.pop_back();
            last.closed = true;
        }
        else
        {
            Path& first = out.front();
            last.anchors.back().out = first.anchors.front().out;
            last.anchors.insert(last.anchors.end(), first.anchors.begin() + 1, first.anchors.end());
            first = std::move(last);
            out.pop_back();
        }
    }
    return out;
}
} // namespace dashing
