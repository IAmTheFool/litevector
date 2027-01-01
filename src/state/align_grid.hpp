#pragma once
#include <optional>

// Where the buttons of the Align panel are, so that painting, pressing and the
// tests agree. Top to bottom: Align To, the six alignments, the six
// distributions, and the two spacing buttons with Auto. The gap's number box is
// a view of its own under these.
namespace aligngrid
{
inline constexpr float kWidth = 220, kHeight = 160, kLeft = 6;
inline constexpr float kToTop = 6, kToHeight = 22, kToWidth = 68;
inline constexpr float kAlignLabel = 36, kAlignTop = 44;
inline constexpr float kDistributeLabel = 78, kDistributeTop = 86;
inline constexpr float kSpacingLabel = 120, kSpacingTop = 128;
inline constexpr float kCell = 34, kCellHeight = 26, kWide = 68;

// Button numbers, in order.
inline constexpr int kTo = 0;           // Selection, Artboard, Key Object
inline constexpr int kAlign = 3;        // six, in the order of Alignment
inline constexpr int kDistribute = 9;   // six, in the order of Alignment
inline constexpr int kSpaceAcross = 15; // distribute horizontal spacing
inline constexpr int kSpaceDown = 16;   // distribute vertical spacing
inline constexpr int kAuto = 17;
inline constexpr int kButtons = 18;

struct Box
{
    float x, y, width, height;
};

inline Box box(int button)
{
    const auto cell = [](int i, float top, float width, float height)
    { return Box{kLeft + static_cast<float>(i) * width, top, width, height}; };
    if (button < kAlign)
        return cell(button - kTo, kToTop, kToWidth, kToHeight);
    if (button < kDistribute)
        return cell(button - kAlign, kAlignTop, kCell, kCellHeight);
    if (button < kSpaceAcross)
        return cell(button - kDistribute, kDistributeTop, kCell, kCellHeight);
    return cell(button - kSpaceAcross, kSpacingTop, kWide, kCellHeight);
}

// The button at a point of the panel.
inline std::optional<int> hit(float x, float y)
{
    for (int i = 0; i < kButtons; ++i)
    {
        const Box b = box(i);
        if (x >= b.x && x < b.x + b.width && y >= b.y && y < b.y + b.height)
            return i;
    }
    return std::nullopt;
}
} // namespace aligngrid
