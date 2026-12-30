#pragma once
// Collects what the canvas took to paint and how far apart the paints were, and
// gives a line of text for every batch (ui/paint_log.hpp writes them). A batch
// is 30 paints, or fewer when they are so slow that 5 seconds have gone.

#include <cstddef>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>
#include "core/perf/timing_stats.hpp"

namespace perf
{
class FrameTimes
{
public:
    explicit FrameTimes(std::size_t batch = 30) : batch_(batch) {}

    // `paint` is the time inside the canvas's paint, `frame` the time since the
    // paint before (nothing for the first), both in milliseconds. A line when
    // this paint completes a batch.
    std::optional<std::string> add(double paint, std::optional<double> frame)
    {
        paints_.push_back(paint);
        if (frame)
            frames_.push_back(*frame), elapsed_ += *frame;
        if (paints_.size() < batch_ && elapsed_ < kMaxBatchMs)
            return std::nullopt;
        const Summary p = summarize(paints_), f = summarize(frames_);
        char line[200];
        std::snprintf(line, sizeof line,
                      "paint median %.2f p95 %.2f max %.2f ms | frame median %.2f p95 %.2f ms (%zu paints)", p.median,
                      p.p95, p.max, f.median, f.p95, p.count);
        paints_.clear();
        frames_.clear();
        elapsed_ = 0;
        return std::string(line);
    }

private:
    static constexpr double kMaxBatchMs = 5000;
    double elapsed_ = 0;
    std::size_t batch_;
    std::vector<double> paints_, frames_;
};
} // namespace perf
