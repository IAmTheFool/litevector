#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/hit_test.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/bounds.hpp"
#include "core/geometry/point.hpp"

// The tools the toolbox offers. Add a new tool before `Count`; the table in
// core/tools/tool_registry.hpp (one row per tool, in this order) says the rest.
enum class ToolId
{
    Select,
    DirectSelect,
    Pen,
    Rect,
    Ellipse,
    Line,
    Polygon,
    Star,
    Hand,
    Count, // not a tool: how many there are
};

inline constexpr std::size_t kToolCount = static_cast<std::size_t>(ToolId::Count);

namespace tool_detail
{
constexpr std::array<ToolId, kToolCount> allTools()
{
    std::array<ToolId, kToolCount> all{};
    for (std::size_t i = 0; i < kToolCount; ++i)
        all[i] = static_cast<ToolId>(i);
    return all;
}
} // namespace tool_detail

// Every tool, in toolbox order (the order of the tool strip): the order of ToolId.
inline constexpr std::array<ToolId, kToolCount> kAllTools = tool_detail::allTools();

// Distances the tools measure on the SCREEN, so they feel the same at any zoom.
inline constexpr double kHitTolerance = 6.0;  // how near counts as "on" a line or a point
inline constexpr double kDragThreshold = 3.0; // a press that moves less is a click
inline constexpr double kShapeMinDrag = 3.0;  // a shape dragged smaller makes nothing

// Which button started the gesture. Mirrors the pointer buttons without using
// liteui types; ui/ converts.
enum class PointerButton
{
    None,
    Left,
    Middle,
    Right,
};

struct PointerMods
{
    bool shift = false, ctrl = false, alt = false;
};

// Everything a tool may want to know about one pointer event, with no liteui
// types in it.
struct PointerInfo
{
    PointerButton button = PointerButton::Left;
    float pressure = 0.5f; // 0..1; 0.5 for a mouse
    PointerMods mods;
    uint32_t pointerId = 1;
};

// What a tool may touch while it handles an event. Built by the caller for each
// event, so the values are current: `pxScale` changes with zoom.
struct ToolContext
{
    Drawing& drawing;
    Selection& selection;
    const ShapeStyle& style; // the look a new shape gets
    double pxScale;      // logical units per document unit (Viewport::pxScale())
    bool outlineView = false; // outline view is on: only path lines can be picked

    // What counts as being on a shape right now (see HitMode).
    HitMode hitMode() const { return outlineView ? HitMode::Outline : HitMode::Painted; }

    // A screen distance in document units.
    double docDistance(double screenUnits) const { return screenUnits / pxScale; }
};

// What a tool wants drawn on top of the picture, in document units. Pure data:
// ui/ paints it.
struct ToolOverlay
{
    std::optional<Shape> shape;      // a shape being made, painted like a real one
    std::optional<Bounds> marquee;   // a dashed selection rectangle
    std::vector<Point> anchors;      // small squares (a path under construction)
    std::vector<std::pair<Point, Point>> handles; // (anchor, handle tip): a line and a knob
};

// A tool turns pointer events into changes of the document, through the
// document's own operations (drawing.addShape(), drawing.beginEdit(), ...), never
// by editing its data directly. Positions are in document units.
//
// One gesture is: pointerDown, any number of pointerMove, then exactly one of
// pointerUp (the pointer was released) or cancel (the gesture was abandoned, for
// example the OS took the pointer). The caller only sends moves while a gesture is
// active, and routes the whole gesture to the tool that received pointerDown,
// even if the selected tool changes in the middle. Between gestures the caller
// sends hover().
class Tool
{
public:
    virtual ~Tool() = default;

    virtual void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo& info) = 0;
    virtual void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo& info) = 0;
    virtual void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) = 0;
    virtual void cancel(ToolContext& ctx) = 0;

    // The pointer moved with no button down.
    virtual void hover(ToolContext&, Point, const PointerInfo&) {}

    // Enter, or another tool being chosen: end whatever is half done (the Pen's
    // open path becomes a shape). Nothing for tools that finish with the pointer.
    virtual void finish(ToolContext&) {}

    // Whether a left-button drag with this tool moves the view instead of
    // reaching the tool (the Hand tool). The canvas does the panning; such a tool
    // never receives pointer events.
    virtual bool pansView() const { return false; }

    // What to draw on top of the picture for this tool. Nothing by default.
    virtual void overlay(ToolOverlay&) const {}

    // Changes whenever overlay() changes, so the canvas can repaint by comparing
    // it (with !=), like the revision counters.
    virtual unsigned previewRevision() const { return 0; }
};
