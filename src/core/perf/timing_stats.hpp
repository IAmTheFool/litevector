#pragma once
// Summing up measured times, for the benchmark and the paint log.

#include <algorithm>
#include <cstddef>
#include <vector>

namespace perf
{
struct Summary
{
    std::size_t count = 0;
    double median = 0, p95 = 0, max = 0;
};

inline Summary summarize(std::vector<double> times)
{
    if (times.empty())
        return {};
    std::sort(times.begin(), times.end());
    const std::size_t n = times.size();
    const double median = n % 2 != 0 ? times[n / 2] : (times[n / 2 - 1] + times[n / 2]) / 2;
    return {n, median, times[(n * 95 + 99) / 100 - 1], times.back()}; // p95: nearest rank
}
} // namespace perf
