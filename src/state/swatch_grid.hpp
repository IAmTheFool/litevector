#pragma once
#include <cstddef>
#include <optional>
#include "core/document/swatches.hpp"

// Where things are in the Swatches panel: a header with the "+" and "-" buttons
// at its right end, then the swatches in rows. In logical units from the panel's
// top left.
namespace swatchgrid
{
inline constexpr float kHeader = 26, kCell = 26, kSquare = 22, kLeft = 6, kButton = 22;
inline constexpr std::size_t kColumns = 8;
inline constexpr float kWidth = 220;
inline constexpr float kRemoveX = kWidth - kLeft - kButton, kAddX = kRemoveX - kButton - 4;

enum class Part
{
    None,
    Add,
    Remove,
    Swatch,
};
struct Hit
{
    Part part = Part::None;
    std::size_t index = 0; // of the swatch
};

inline float cellX(std::size_t i) { return kLeft + kCell * static_cast<float>(i % kColumns); }
inline float cellY(std::size_t i)
{
    const std::size_t row = i / kColumns;
    return kHeader + kCell * static_cast<float>(row);
}

// The panel's height: one row when empty (for the hint), then as many as are used.
inline float height(std::size_t count)
{
    const std::size_t rows = count == 0 ? 1 : (count + kColumns - 1) / kColumns;
    return kHeader + kCell * static_cast<float>(rows) + 4;
}

// What is at (x, y) with this many swatches.
inline Hit hit(float x, float y, std::size_t count)
{
    if (y >= 0 && y < kHeader)
    {
        if (x >= kAddX && x < kAddX + kButton)
            return {Part::Add, 0};
        if (x >= kRemoveX && x < kRemoveX + kButton)
            return {Part::Remove, 0};
        return {};
    }
    for (std::size_t i = 0; i < count; ++i)
        if (x >= cellX(i) && x < cellX(i) + kSquare && y >= cellY(i) && y < cellY(i) + kSquare)
            return {Part::Swatch, i};
    return {};
}
} // namespace swatchgrid
