#pragma once
#include <optional>
#include <utility>
#include <vector>
#include "state/document_session.hpp"
#include "state/tool_state.hpp"

// Changing the look: the fill/stroke widget, the palette, the color picker and
// the stroke controls all come here. A change goes to the style new shapes get
// AND, when something is selected, to every selected shape, as one undo step.
//
// A drag (a slider, the color picker's square) makes many changes that must be one
// step: beginGesture() opens the drawing's edit session on the selected shapes,
// each change replaces them live, endGesture() records the whole drag. A change
// made outside a gesture is its own step.
namespace styleedit
{
inline void beginGesture(DocumentSession& doc) { doc.drawing.beginEdit(doc.selection.shapeIds(doc.drawing.document())); }

inline void endGesture(DocumentSession& doc) { doc.drawing.commitEdit(); }

// Adds the color of the target square to the recent colors. The color picker calls
// it when a drag ends (a drag leaves one entry, not one per pixel); a change made
// outside a gesture does it by itself.
inline void rememberTargetColor(ToolState& tools)
{
    if (const auto c = tools.targetColor())
        tools.recentColors.use(*c);
}

// Applies `change(ShapeStyle&)` to the current style and to each selected shape.
template <class Change>
void apply(DocumentSession& doc, ToolState& tools, Change change)
{
    change(tools.style);
    if (doc.selection.empty())
        return;
    std::vector<Shape> changed;
    for (NodeId id : doc.selection.shapeIds(doc.drawing.document()))
        if (const Shape* s = doc.drawing.find(id))
        {
            Shape next = *s;
            change(next.style);
            changed.push_back(std::move(next));
        }
    if (doc.drawing.editOpen())
        for (const Shape& s : changed)
            doc.drawing.editShape(s);
    else
        doc.drawing.replaceShapes(changed);
}

// The color of the target square (fill or stroke); nothing means "none".
inline void setTargetColor(DocumentSession& doc, ToolState& tools, std::optional<Rgba8> color)
{
    const ColorTarget t = tools.target;
    apply(doc, tools, [&](ShapeStyle& s) { (t == ColorTarget::Fill ? s.fill : s.stroke) = color; });
    if (color && !doc.drawing.editOpen())
        tools.recentColors.use(*color);
}

inline void setStrokeWidth(DocumentSession& doc, ToolState& tools, float w)
{
    apply(doc, tools, [w](ShapeStyle& s) { s.strokeWidth = clampStrokeWidth(w); });
}
inline void setOpacity(DocumentSession& doc, ToolState& tools, float o)
{
    apply(doc, tools, [o](ShapeStyle& s) { s.opacity = clampOpacity(o); });
}
inline void setCap(DocumentSession& doc, ToolState& tools, StrokeCap c)
{
    apply(doc, tools, [c](ShapeStyle& s) { s.cap = c; });
}
inline void setJoin(DocumentSession& doc, ToolState& tools, StrokeJoin j)
{
    apply(doc, tools, [j](ShapeStyle& s) { s.join = j; });
}

inline void setMiterLimit(DocumentSession& doc, ToolState& tools, float m)
{
    apply(doc, tools, [m](ShapeStyle& s) { s.miterLimit = clampMiterLimit(m); });
}
inline void setDash(DocumentSession& doc, ToolState& tools, float d)
{
    apply(doc, tools, [d](ShapeStyle& s) { s.dash = clampDash(d); });
}
inline void setGap(DocumentSession& doc, ToolState& tools, float g)
{
    apply(doc, tools, [g](ShapeStyle& s) { s.gap = clampDash(g); });
}
// The alpha of the target color only: each shape keeps its own red, green and
// blue, and one with no such color stays without.
inline void setTargetAlpha(DocumentSession& doc, ToolState& tools, uint8_t alpha)
{
    const ColorTarget t = tools.target;
    apply(doc, tools,
          [t, alpha](ShapeStyle& s)
          {
              if (auto& c = t == ColorTarget::Fill ? s.fill : s.stroke)
                  c->a = alpha;
          });
}

// The [ and ] keys.
inline void stepStrokeWidth(DocumentSession& doc, ToolState& tools, int direction)
{
    setStrokeWidth(doc, tools, steppedStrokeWidth(tools.style.strokeWidth, direction));
}

// Swaps the fill and stroke colors (Shift+X).
inline void swapFillAndStroke(DocumentSession& doc, ToolState& tools)
{
    apply(doc, tools, [](ShapeStyle& s) { std::swap(s.fill, s.stroke); });
}

// The "none" button: clears the target square, or fills it with the first palette
// color when it already is none.
inline void toggleTargetNone(DocumentSession& doc, ToolState& tools)
{
    setTargetColor(doc, tools, tools.targetColor() ? std::nullopt : std::optional<Rgba8>(kPalette[0]));
}

// While something is selected the style shows the first selected shape's, so the
// widget and sliders always describe what is selected. Cheap: it only looks when
// the selection or the drawing changed, and never during a gesture (the shapes
// are being changed from the style then, not the other way round).
inline void syncFromSelection(const DocumentSession& doc, ToolState& tools)
{
    if (doc.drawing.editOpen())
        return;
    const unsigned selRev = doc.selection.revision(), drawRev = doc.drawing.revision();
    if (selRev == tools.syncedSelection && drawRev == tools.syncedDrawing)
        return;
    tools.syncedSelection = selRev;
    tools.syncedDrawing = drawRev;
    for (NodeId id : doc.selection.shapeIds(doc.drawing.document()))
        if (const Shape* s = doc.drawing.find(id))
        {
            tools.style = s->style;
            return;
        }
}
} // namespace styleedit
