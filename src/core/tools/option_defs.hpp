#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include "core/tools/tool.hpp"
#include "core/tools/tool_options.hpp"

// The options each tool has, as a table: the options bar is built from it, and
// setOption() keeps a value inside the limits. To add an option: add the field to
// ToolOptions and one row here.
struct OptionDef
{
    ToolId tool;
    const char* label;
    const char* unit; // shown after the value ("" for none)
    double min, max;
    double (*get)(const ToolOptions&);
    void (*set)(ToolOptions&, double); // `v` is already within [min, max], whole unless a length
    bool length = false;               // a length in document units, shown in the preferred unit
};

inline constexpr std::array<OptionDef, 17> kOptionDefs{{
    {ToolId::MagicWand, "Tolerance", "%", 0, 100, [](const ToolOptions& o) { return static_cast<double>(o.wandTolerance); },
     [](ToolOptions& o, double v) { o.wandTolerance = static_cast<int>(v); }},
    {ToolId::Eraser, "Size", " px", 1, 200, [](const ToolOptions& o) { return static_cast<double>(o.eraserSize); },
     [](ToolOptions& o, double v) { o.eraserSize = static_cast<int>(v); }, true},
    {ToolId::BlobBrush, "Size", " px", 1, 200, [](const ToolOptions& o) { return static_cast<double>(o.blobSize); },
     [](ToolOptions& o, double v) { o.blobSize = static_cast<int>(v); }, true},
    {ToolId::Pencil, "Smoothness", " px", 1, 20, [](const ToolOptions& o) { return static_cast<double>(o.pencilSmoothness); },
     [](ToolOptions& o, double v) { o.pencilSmoothness = static_cast<int>(v); }},
    {ToolId::Pencil, "Pen pressure", "%", 0, 100, [](const ToolOptions& o) { return static_cast<double>(o.pencilPressure); },
     [](ToolOptions& o, double v) { o.pencilPressure = static_cast<int>(v); }},
    {ToolId::Rect, "Corner radius", " px", 0, 200, [](const ToolOptions& o) { return o.shownCorner().radius; },
     [](ToolOptions& o, double v) { o.editCorners([v](shape::Corner& c) { c.radius = v; }); }, true},
    {ToolId::Ellipse, "Pie start (°)", "", 0, 360, [](const ToolOptions& o) { return static_cast<double>(o.pieStart); },
     [](ToolOptions& o, double v) { o.pieStart = static_cast<int>(v); }},
    {ToolId::Ellipse, "Pie end (°)", "", 0, 360, [](const ToolOptions& o) { return static_cast<double>(o.pieEnd); },
     [](ToolOptions& o, double v) { o.pieEnd = static_cast<int>(v); }},
    {ToolId::Spiral, "Segments", "", 2, 100, [](const ToolOptions& o) { return static_cast<double>(o.spiralSegments); },
     [](ToolOptions& o, double v) { o.spiralSegments = static_cast<int>(v); }},
    {ToolId::Spiral, "Decay", "%", 50, 99, [](const ToolOptions& o) { return static_cast<double>(o.spiralDecay); },
     [](ToolOptions& o, double v) { o.spiralDecay = static_cast<int>(v); }},
    {ToolId::RectGrid, "Rows", "", 1, 50, [](const ToolOptions& o) { return static_cast<double>(o.gridRows); },
     [](ToolOptions& o, double v) { o.gridRows = static_cast<int>(v); }},
    {ToolId::RectGrid, "Columns", "", 1, 50, [](const ToolOptions& o) { return static_cast<double>(o.gridColumns); },
     [](ToolOptions& o, double v) { o.gridColumns = static_cast<int>(v); }},
    {ToolId::PolarGrid, "Rings", "", 1, 50, [](const ToolOptions& o) { return static_cast<double>(o.polarRings); },
     [](ToolOptions& o, double v) { o.polarRings = static_cast<int>(v); }},
    {ToolId::PolarGrid, "Sectors", "", 0, 72, [](const ToolOptions& o) { return static_cast<double>(o.polarSectors); },
     [](ToolOptions& o, double v) { o.polarSectors = static_cast<int>(v); }},
    {ToolId::Polygon, "Sides", "", 3, 24, [](const ToolOptions& o) { return static_cast<double>(o.polygonSides); },
     [](ToolOptions& o, double v) { o.polygonSides = static_cast<int>(v); }},
    {ToolId::Star, "Points", "", 3, 24, [](const ToolOptions& o) { return static_cast<double>(o.starPoints); },
     [](ToolOptions& o, double v) { o.starPoints = static_cast<int>(v); }},
    {ToolId::Star, "Inner radius", "%", 5, 95, [](const ToolOptions& o) { return static_cast<double>(o.starInnerPercent); },
     [](ToolOptions& o, double v) { o.starInnerPercent = static_cast<int>(v); }},
}};

// Whether the tool has any option.
inline bool hasOptions(ToolId tool)
{
    return std::any_of(kOptionDefs.begin(), kOptionDefs.end(), [tool](const OptionDef& d) { return d.tool == tool; });
}

// Sets an option within its limits: to the nearest whole number, except a length,
// which keeps what was typed ("5mm" is not a whole number of px).
inline void setOption(ToolOptions& o, const OptionDef& def, double value)
{
    def.set(o, std::clamp(def.length ? value : std::round(value), def.min, def.max));
}

// Where the option's value sits between its limits: 0 at the minimum, 1 at the
// maximum (for a slider).
inline double optionFraction(const ToolOptions& o, const OptionDef& def)
{
    return (def.get(o) - def.min) / (def.max - def.min);
}
