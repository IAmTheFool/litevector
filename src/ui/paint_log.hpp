#pragma once
// Measuring the canvas (docs/performance.md). Off unless the environment
// variable LITEVECTOR_PAINT_LOG names a file. While on, the canvas repaints
// every frame, so that there is something to time without touching the app, and
// a line is added to the file for every 30 paints (or 5 seconds).
// With LITEVECTOR_PAINT_PAN as well (a percentage of the fitted zoom, above 100)
// the view pans by itself instead, and only what a pan repaints is timed.

#include <charconv>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <string>
#include "core/perf/frame_times.hpp"

class PaintLog
{
public:
    using Clock = std::chrono::steady_clock;

    static bool enabled() { return !path().empty(); }

    // The zoom to pan at, in percent of the fitted zoom; 0: not timing a pan.
    static int panPercent()
    {
        static const int value = []
        {
            const std::string text = variable("LITEVECTOR_PAINT_PAN");
            int percent = 0;
            std::from_chars(text.data(), text.data() + text.size(), percent);
            return enabled() && percent > 100 ? percent : 0;
        }();
        return value;
    }

    // Call after each paint with the time taken just before it. A frame of a pan
    // paints several strips: they count as one paint.
    void painted(Clock::time_point from)
    {
        if (!began_)
            began_ = from;
        spent_ += Clock::now() - from;
    }

    // Call once per frame; `shapes` and `zoom` say what was painted.
    void endFrame(std::size_t shapes, double zoom)
    {
        if (!began_)
            return; // nothing was painted
        const Clock::time_point from = *began_;
        const Clock::duration spent = spent_;
        began_.reset();
        spent_ = {};
        using Ms = std::chrono::duration<double, std::milli>;
        const std::optional<double> frame = last_ ? std::optional<double>(Ms(from - *last_).count()) : std::nullopt;
        last_ = from;
        if (const auto line = times_.add(Ms(spent).count(), frame))
            std::ofstream(path(), std::ios::app)
                << shapes << " shapes, zoom " << static_cast<int>(zoom * 100 + 0.5) << (panPercent() ? "% | pan | " : "% | ") << *line << '\n';
    }

private:
    static std::string variable(const char* name)
    {
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996) // MSVC calls getenv deprecated
#endif
        // Safe: each is read once, and nothing in the app changes the environment.
        const char* v = std::getenv(name); // NOLINT(concurrency-mt-unsafe)
#ifdef _MSC_VER
#pragma warning(pop)
#endif
        return std::string(v ? v : "");
    }

    static const std::string& path()
    {
        static const std::string value = variable("LITEVECTOR_PAINT_LOG");
        return value;
    }

    perf::FrameTimes times_;
    std::optional<Clock::time_point> last_, began_;
    Clock::duration spent_{};
};
