#pragma once
#include <cmath>
#include <vector>

// A guide: a line across the whole canvas that shapes can be lined up with. It is
// part of the document (it is saved and undone with it) but is not drawn into
// exports. `vertical` guides stand at an x, horizontal ones at a y, both in document
// units.
struct Guide
{
    bool vertical = false;
    double pos = 0;
    friend constexpr bool operator==(const Guide&, const Guide&) = default;
};

inline constexpr std::size_t kMaxGuides = 1000;
inline constexpr double kMaxGuidePos = 1e7;

inline bool guideSane(const Guide& g) { return std::isfinite(g.pos) && std::fabs(g.pos) <= kMaxGuidePos; }
