#pragma once
#include <optional>

// Where the buttons of the Pathfinder panel are, so that painting, pressing and
// the tests agree.
namespace pathfindergrid
{
inline constexpr float kWidth = 220, kHeight = 96, kHeader = 22;
inline constexpr float kLeft = 6, kCell = 52, kCellHeight = 44;
inline constexpr float kOutlineTop = kHeader + kCellHeight + 4, kOutlineHeight = 22;
inline constexpr int kOperations = 4; // Unite, Subtract, Intersect, Exclude
inline constexpr int kOutline = 4;    // the button below them

inline float cellX(int i) { return kLeft + static_cast<float>(i) * kCell; }

// The button at a point of the panel.
inline std::optional<int> hit(float x, float y)
{
    if (x < kLeft || x >= kLeft + kCell * kOperations)
        return std::nullopt;
    if (y >= kHeader && y < kHeader + kCellHeight)
        return static_cast<int>((x - kLeft) / kCell);
    if (y >= kOutlineTop && y < kOutlineTop + kOutlineHeight)
        return kOutline;
    return std::nullopt;
}
} // namespace pathfindergrid
