#pragma once
#include <algorithm>
#include <unordered_set>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/document.hpp"

// The default page (US Letter at 96 dpi), in document units. Shapes are stored in
// document units, so a saved file is independent of zoom and display scale. The
// actual size belongs to each Drawing (width(), height()).
inline constexpr double kPageW = 816.0;
inline constexpr double kPageH = 1056.0;

// The page may be any whole number of document units from 1 to 16384:
// the longest side a PNG export takes, and within PDF's 14400 point page.
inline constexpr int kMinPageSize = 1;
inline constexpr int kMaxPageSize = 16384;

// The colour of the page.
inline constexpr Rgba8 kPageColor{255, 255, 255, 255};

// The picture as it was at one moment: the document and the revision it had. A plain
// value that owns everything it holds, so a worker thread can read it while the
// user keeps editing (see Drawing::snapshot).
struct DrawingSnapshot
{
    Document document;
    unsigned revision = 0;
};

// A new shape to put just above or below an existing one (Drawing::insertBeside).
struct Placed
{
    NodeId beside = 0;
    bool above = true;
    Shape shape;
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
inline std::vector<NodeId> arrangedOrder(std::vector<NodeId> order, const std::unordered_set<NodeId>& chosen, ZMove move)
{
    auto isChosen = [&](NodeId id) { return chosen.contains(id); };
    if (move == ZMove::ToFront)
        std::stable_partition(order.begin(), order.end(), [&](NodeId id) { return !isChosen(id); });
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
