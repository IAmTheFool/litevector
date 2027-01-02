#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <utility>
#include <vector>
#include "core/ops/repeat_transform.hpp"
#include "core/document/drawing.hpp"
#include "core/document/edit_scope.hpp"
#include "core/document/hit_test.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/bounds.hpp"
#include "core/geometry/point.hpp"
#include "core/geometry/snap.hpp"
#include "core/text/glyph_outliner.hpp"
#include "core/tools/tool_options.hpp"

// The tools the toolbox offers. Add a new tool before `Count`; the table in
// core/tools/tool_registry.hpp (one row per tool, in this order) says the rest.
enum class ToolId
{
    Select,
    DirectSelect,
    GroupSelect,
    Lasso,
    MagicWand,
    Pen,
    Pencil,
    Rect,
    Ellipse,
    Line,
    Arc,
    Spiral,
    RectGrid,
    PolarGrid,
    Polygon,
    Star,
    Rotate,
    Scale,
    Reflect,
    Shear,
    Gradient,
    Eyedropper,
    AnchorPoint,
    Scissors,
    ShapeBuilder,
    Text,
    Artboard,
    Hand,
    Curvature,
    Smooth,
    Shaper,
    Eraser,
    PathEraser,
    Knife,
    BlobBrush,
    LivePaint,
    Width,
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

// The tools that show the anchors of the selected shapes, so that selected
// anchors are what Delete and Join work on.
constexpr bool toolShowsAnchors(ToolId id)
{
    return id == ToolId::DirectSelect || id == ToolId::AnchorPoint || id == ToolId::Scissors || id == ToolId::Lasso;
}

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
    EditScope& scope;        // where the user is working (isolation root, active layer)
    double pxScale;      // logical units per document unit (Viewport::pxScale())
    bool outlineView = false; // outline view is on: only path lines can be picked
    ToolOptions options;      // the settings of the shape tools (sides, points, corner radius)
    SnapSettings snap;        // what the pointer snaps to (core/geometry/snap.hpp)
    bool strokeTarget = false; // the Gradient tool works on the stroke, not the fill
    // The Eyedropper gives the look it picked here; state/ applies it. With
    // `frontOnly` only the paint of the front square is wanted.
    std::function<void(const ShapeStyle&, bool frontOnly)> adoptStyle = {};
    const GlyphOutliner* fonts = nullptr; // for the Text tool; null: no text
    FontSpec font = {};                   // the font new text gets
    bool scaleStrokes = false;            // scaling a shape scales its stroke too
    bool picksKeyObject = false;          // Align To is Key Object: a click picks the key
    std::optional<xform::Repeat>* lastTransform = nullptr; // what Transform Again repeats
    bool previewBounds = false; // boxes include strokes

    // What counts as being on a shape right now (see HitMode).
    HitMode hitMode() const { return outlineView ? HitMode::Outline : HitMode::Painted; }

    // A screen distance in document units.
    double docDistance(double screenUnits) const { return screenUnits / pxScale; }

    // The group being edited from inside, or 0 (EditScope::isolation).
    NodeId isolation() const { return scope.isolation(drawing.document()); }

    // Where a new shape goes, or 0 when that place is hidden or locked and nothing
    // may be put there (EditScope::insertParent). A tool that makes shapes checks it.
    NodeId insertParent() const { return scope.insertParent(drawing.document()); }

    // Whether the shape can be picked now: it can be edited and, inside an isolation
    // root, lies in it.
    bool pickable(NodeId shape) const { return isSelectable(drawing.document(), shape, isolation()); }

    // The topmost shape under the point that can be picked, within the hit tolerance.
    std::optional<NodeId> hit(Point p) const
    {
        return hitShape(drawing, p, docDistance(kHitTolerance), hitMode(), isolation());
    }

    // What a click on this shape selects (selectionUnit in the current scope).
    NodeId unitOf(NodeId shape) const { return selectionUnit(drawing.document(), shape, isolation()); }
};

// What a tool wants drawn on top of the picture, in document units. Pure data:
// ui/ paints it.
struct ToolOverlay
{
    std::optional<Shape> shape;      // a shape being made, painted like a real one
    std::optional<Bounds> artboard;  // the artboard being made, moved or resized
    std::optional<Bounds> marquee;   // a dashed selection rectangle
    std::vector<Point> lasso;        // a dashed selection loop
    std::vector<Point> anchors;      // small squares (a path under construction)
    std::vector<std::pair<Point, Point>> handles; // (anchor, handle tip): a line and a knob
    std::optional<Point> origin; // the point a Rotate/Scale/Reflect/Shear tool works around
    std::vector<Path> ghosts;        // outlines of the copies an Alt-drag will make
    std::vector<SnapMark> snapMarks; // temporary alignment lines: what the pointer snapped to
    std::optional<std::pair<Point, Point>> textCaret;     // the Text tool's caret
    std::vector<std::array<Point, 4>> textSelection;      // and its selected parts, as quads
    bool textInFrame = false; // the text being typed has a path, which stays shown
};

// A path under construction is drawn as an outline: no fill until it is a shape.
inline ShapeStyle previewStyleFor(const ShapeStyle& current)
{
    ShapeStyle s = current;
    s.fill.reset();
    if (!s.stroke)
        s.stroke = Paint{Rgba8{60, 160, 255, 255}};
    s.opacity = 1.0;
    return s;
}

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
