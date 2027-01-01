#pragma once

// The settings of the tools that have any, kept in ToolState and handed to a tool in the
// ToolContext. They apply to the shapes drawn from now on, not to ones already
// drawn. option_defs.hpp says which tool has which, and the limits.
struct ToolOptions
{
    int polygonSides = 6;      // Polygon tool: corners
    int starPoints = 5;        // Star tool: tips
    int starInnerPercent = 50; // Star tool: inner radius as a percentage of the outer
    double cornerRadius = 0;   // Rectangle tool: document units, 0 for square corners
    int pencilSmoothness = 4;  // Pencil tool: how far the curves may pass from the stroke, screen units
    int wandTolerance = 12;    // Magic Wand: how far apart looks may be, percent
    bool wandFill = true;      // Magic Wand: what it compares (see stylematch)
    bool wandStroke = false;
    bool wandWidth = false;
    bool wandOpacity = false;
    bool wandBlend = false;

    friend constexpr bool operator==(const ToolOptions&, const ToolOptions&) = default;
};
