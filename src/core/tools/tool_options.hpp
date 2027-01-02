#pragma once
#include "core/geometry/shape_extras.hpp"

// The settings of the tools that have any, kept in ToolState and handed to a tool in the
// ToolContext. They apply to the shapes drawn from now on, not to ones already
// drawn. option_defs.hpp says which tool has which, and the limits.
struct ToolOptions
{
    int polygonSides = 6;      // Polygon tool: corners
    int starPoints = 5;        // Star tool: tips
    int starInnerPercent = 50; // Star tool: inner radius as a percentage of the outer
    shape::Corners corners{};  // Rectangle tool: radii in document units, and types
    int corner = 0;            // which one the controls change: 0 all, 1 to 4 (shape::Corners order)
    int pieStart = 0;          // Ellipse tool: degrees, see shape::piePath
    int pieEnd = 360;
    int spiralSegments = 10;   // Spiral tool: quarter turns
    int spiralDecay = 80;      // Spiral tool: each quarter turn ends this percent as far out
    int gridRows = 4;          // Rectangular Grid tool: cells
    int gridColumns = 4;
    int polarRings = 4;        // Polar Grid tool
    int polarSectors = 8;
    int eraserSize = 20;       // Eraser: the nib's width, document units
    int blobSize = 20;         // Blob Brush: its width, document units
    int pencilSmoothness = 4;  // Pencil tool: how far the curves may pass from the stroke, screen units
    int pencilPressure = 100;  // Pencil tool: how much pen pressure changes the width, percent
    int wandTolerance = 12;    // Magic Wand: how far apart looks may be, percent
    bool wandFill = true;      // Magic Wand: what it compares (see stylematch)
    bool wandStroke = false;
    bool wandWidth = false;
    bool wandOpacity = false;
    bool wandBlend = false;

    // The corner the controls show.
    const shape::Corner& shownCorner() const { return corners[corner > 0 ? static_cast<std::size_t>(corner - 1) : 0]; }
    // Changes the chosen corner, or all four.
    template <class Change>
    void editCorners(Change change)
    {
        for (int i = 0; i < 4; ++i)
            if (corner == 0 || corner == i + 1)
                change(corners[static_cast<std::size_t>(i)]);
    }

    friend constexpr bool operator==(const ToolOptions&, const ToolOptions&) = default;
};
