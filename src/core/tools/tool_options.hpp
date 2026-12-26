#pragma once

// The settings of the shape tools, kept in ToolState and handed to a tool in the
// ToolContext. They apply to the shapes drawn from now on, not to ones already
// drawn. option_defs.hpp says which tool has which, and the limits.
struct ToolOptions
{
    int polygonSides = 6;      // Polygon tool: corners
    int starPoints = 5;        // Star tool: tips
    int starInnerPercent = 50; // Star tool: inner radius as a percentage of the outer
    double cornerRadius = 0;   // Rectangle tool: document units, 0 for square corners
    int pencilSmoothness = 4;  // Pencil tool: how far the curves may pass from the stroke, screen units

    friend constexpr bool operator==(const ToolOptions&, const ToolOptions&) = default;
};
