#pragma once
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/status_text.hpp"
#include "ui/widgets/bar.hpp"

// The status bar at the bottom: the document line on the left (title, size, zoom,
// shape count and selection), the pointer position in document units, and a hint
// for the active tool on the right. All of it is read live from AppState, so
// nothing is rebuilt.
class InfoBar
{
public:
    explicit InfoBar(AppState& state) : bar_(makeBar(28))
    {
        bar_.addChild(makeText([&state] { return statusText(state); }));
        View spacer;
        spacer.style.flexGrow = 1;
        bar_.addChild(std::move(spacer));
        // A fixed-width box, so the text on its right does not jitter while the
        // numbers change length.
        View cursor;
        cursor.style.width = Size::pixel(120);
        cursor.style.flexShrink = 0;
        cursor.addChild(makeText([&state] { return cursorText(state); }));
        bar_.addChild(std::move(cursor));
        bar_.addChild(makeText([&state] { return hintFor(state.activeTool); }));
    }
    InfoBar(const InfoBar&) = delete;
    InfoBar& operator=(const InfoBar&) = delete;

    View& view() { return bar_; }

    // One line of help for each tool: the gestures that are not obvious.
    static std::string hintFor(ToolId id)
    {
        switch (id)
        {
        case ToolId::Select: return "drag: move   handles: scale   outside a corner: rotate   Shift/Alt: constrain";
        case ToolId::DirectSelect: return "click an anchor or segment, drag it or its handles   Alt+click: smooth / corner   drag a ring: round (Alt+click: type)";
        case ToolId::GroupSelect: return "click: one shape   click again: its group   Shift: add / remove   drag: move";
        case ToolId::Lasso: return "drag around anchors or across segments   Shift: add   Alt: take out";
        case ToolId::MagicWand: return "click: select all that look alike   Shift: add   Alt: take out";
        case ToolId::Artboard: return "drag: new artboard, or move one   handles: resize   Shift: square   Delete: remove";
        case ToolId::Pen: return "click: corner   drag: curve   click the first point to close   click a path's end: continue / join   Alt: break handles   selected path: add / delete anchors (Shift: draw)   Enter: finish";
        case ToolId::Curvature: return "click: smooth point   Alt+click: corner / toggle   drag a point: move it   click the first point to close   Enter: finish";
        case ToolId::Pencil: return "drag: draw freehand   end near the start to close   on a selected path: redraw, extend, connect (Shift: new)";
        case ToolId::Eraser: return "drag to rub out (selected shapes only, if any)";
        case ToolId::PathEraser: return "drag along an outline to remove that part";
        case ToolId::Knife: return "drag across closed shapes to cut them apart";
        case ToolId::BlobBrush: return "drag to paint with the stroke color; strokes of one color that touch merge";
        case ToolId::Smooth: return "drag along a selected path to smooth that part   Smoothness sets how much";
        case ToolId::Shaper: return "sketch a line, triangle, rectangle or ellipse";
        case ToolId::Rect:
        case ToolId::Ellipse: return "drag   Shift: square / circle   Alt: from the center";
        case ToolId::Line: return "drag   Shift: 45 degrees   Alt: from the middle";
        case ToolId::Arc: return "drag   Shift: square   Alt: bulge the other way";
        case ToolId::Spiral: return "drag from the center   Shift: 45 degree steps";
        case ToolId::RectGrid:
        case ToolId::PolarGrid: return "drag   Shift: square / circle   Alt: from the center";
        case ToolId::Text: return "click: text   drag: text box   click a path: fill it or type along it (Alt: along)   Esc: done";
        case ToolId::Polygon:
        case ToolId::Star: return "drag from the center   Shift: upright";
        case ToolId::Rotate: return "click: set the center   drag: rotate around it   Shift: 45 degree steps";
        case ToolId::Scale: return "click: set the origin   drag: scale from it   Shift: each way on its own";
        case ToolId::Reflect: return "click: set a point on the axis   drag: turn the mirror   Shift: 45 degree steps";
        case ToolId::Shear: return "click: set the origin   drag: slant sideways   Shift: slant up and down";
        case ToolId::Width: return "drag on a stroke: widen or narrow   knobs: width (Alt: one side)   point: slide (Alt-click: remove)";
        case ToolId::Gradient: return "drag: new line / move an end   Shift: 45 degrees";
        case ToolId::AnchorPoint: return "click a segment: add   click an anchor: delete   drag it: curve   Alt+click: smooth / corner";
        case ToolId::LivePaint: return "click a face: fill it   an edge: stroke it   Alt: remove the color";
        case ToolId::Eyedropper: return "click a shape: take its look   Shift: front color only";
        case ToolId::Scissors: return "click a path or an anchor to cut it there";
        case ToolId::ShapeBuilder: return "select shapes first   drag across areas: merge   Alt+drag: remove   click: take one out";
        case ToolId::Hand: return "drag to move the view";
        case ToolId::Count: break;
        }
        return "";
    }

private:
    static Text makeText(std::function<std::string()> label)
    {
        Text t;
        t.label = std::move(label);
        t.fontSize = 13;
        t.color = Color{200, 200, 200};
        return t;
    }
    View bar_;
};
