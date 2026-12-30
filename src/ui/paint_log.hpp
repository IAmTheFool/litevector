#pragma once
// Measuring the canvas (docs/performance.md). Off unless the environment
// variable LITEVECTOR_PAINT_LOG names a file. While on, the canvas repaints
// every frame, so that there is something to time without touching the app, and
// a line is added to the file for every 30 paints (or 5 seconds).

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

    // Call with the time taken just before painting; `shapes` and `zoom` say
    // what was painted.
    void painted(Clock::time_point from, std::size_t shapes, double zoom)
    {
        using Ms = std::chrono::duration<double, std::milli>;
        const std::optional<double> frame = last_ ? std::optional<double>(Ms(from - *last_).count()) : std::nullopt;
        last_ = from;
        if (const auto line = times_.add(Ms(Clock::now() - from).count(), frame))
            std::ofstream(path(), std::ios::app)
                << shapes << " shapes, zoom " << static_cast<int>(zoom * 100 + 0.5) << "% | " << *line << '\n';
    }

private:
    static const std::string& path()
    {
        static const std::string value = []
        {
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996) // MSVC calls getenv deprecated
#endif
            // Safe: read once, and nothing in the app changes the environment.
            const char* v = std::getenv("LITEVECTOR_PAINT_LOG"); // NOLINT(concurrency-mt-unsafe)
#ifdef _MSC_VER
#pragma warning(pop)
#endif
            return std::string(v ? v : "");
        }();
        return value;
    }

    perf::FrameTimes times_;
    std::optional<Clock::time_point> last_;
};
