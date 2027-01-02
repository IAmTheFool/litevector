#pragma once
#include <algorithm>
#include <optional>

// Where the buttons of the Pathfinder panel are, so that painting, pressing and
// the tests agree.
namespace pathfindergrid
{
inline constexpr float kWidth = 220, kHeight = 128, kHeader = 6;
inline constexpr float kLeft = 6, kCell = 52, kCellHeight = 44;
// Divide to Minus Back: two rows of three buttons under the four icons.
inline constexpr float kRowsTop = kHeader + kCellHeight + 4, kRowHeight = 22, kWide = kCell * 4 / 3;
inline constexpr float kOutlineTop = kRowsTop + 2 * kRowHeight + 4, kOutlineHeight = 22;
inline constexpr int kOperations = 4; // Unite, Subtract, Intersect, Exclude
inline constexpr int kPathfinds = 6;  // buttons 4 to 9, in the order of PathfinderOp
inline constexpr int kOutline = kOperations + kPathfinds; // Outline Stroke, at the bottom

inline float cellX(int i) { return kLeft + static_cast<float>(i) * kCell; }

// The button at a point of the panel.
inline std::optional<int> hit(float x, float y)
{
    if (x < kLeft || x >= kLeft + kCell * kOperations)
        return std::nullopt;
    if (y >= kHeader && y < kHeader + kCellHeight)
        return static_cast<int>((x - kLeft) / kCell);
    if (y >= kRowsTop && y < kRowsTop + 2 * kRowHeight)
        return kOperations + 3 * static_cast<int>((y - kRowsTop) / kRowHeight) +
               std::min(static_cast<int>((x - kLeft) / kWide), 2);
    if (y >= kOutlineTop && y < kOutlineTop + kOutlineHeight)
        return kOutline;
    return std::nullopt;
}
} // namespace pathfindergrid
