#pragma once
#include <algorithm>
#include <unordered_set>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/page.hpp"

// The default page (US Letter at 96 dpi), in document units. Shapes are stored in
// document units, so a saved file is independent of zoom and display scale. The
// actual size belongs to each Drawing (width(), height()).
inline constexpr float kPageW = 816.0f;
inline constexpr float kPageH = 1056.0f;

// The page may be any whole number of document units from 1 to 8192.
inline constexpr int kMinPageSize = 1;
inline constexpr int kMaxPageSize = 8192;

// The colour of the page.
inline constexpr Rgba8 kPageColor{255, 255, 255, 255};

// The picture as it was at one moment: the page and the revision it had. A plain
// value that owns everything it holds, so a worker thread can read it while the
// user keeps editing (see Drawing::snapshot).
struct DrawingSnapshot
{
    Page page;
    unsigned revision = 0;
};

// How a shape moves in the drawing order (the Arrange commands).
enum class ZMove
{
    ToFront,
    Forward,
    Backward,
    ToBack,
};

// The drawing order after the chosen shapes move: all the way to an end, or past
// the nearest unchosen neighbour. Shapes keep their order among themselves. Pure,
// so Drawing::reorder only has to record the result.
inline std::vector<ShapeId> arrangedOrder(std::vector<ShapeId> order, const std::unordered_set<ShapeId>& chosen, ZMove move)
{
    auto isChosen = [&](ShapeId id) { return chosen.contains(id); };
    if (move == ZMove::ToFront)
        std::stable_partition(order.begin(), order.end(), [&](ShapeId id) { return !isChosen(id); });
    else if (move == ZMove::ToBack)
        std::stable_partition(order.begin(), order.end(), isChosen);
    else if (move == ZMove::Forward)
        for (std::size_t i = order.size(); i-- > 1;) // highest first, so a block moves as one
        {
            if (isChosen(order[i - 1]) && !isChosen(order[i]))
                std::swap(order[i - 1], order[i]);
        }
    else
        for (std::size_t i = 1; i < order.size(); ++i)
            if (isChosen(order[i]) && !isChosen(order[i - 1]))
                std::swap(order[i - 1], order[i]);
    return order;
}
