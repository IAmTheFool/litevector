#pragma once
#include <optional>
#include <utility>
#include <vector>
#include "core/document/shape_transform.hpp"
#include "state/document_session.hpp"
#include "state/group_opacity.hpp"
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
inline void beginGesture(DocumentSession& doc)
{
    std::vector<NodeId> ids = doc.selection.shapeIds(doc.drawing.document());
    const auto groups = selectedGroups(doc);
    ids.insert(ids.end(), groups.begin(), groups.end());
    doc.drawing.beginEdit(ids);
}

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
            fitGradients(next); // a gradient just made takes its place on each shape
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
    apply(doc, tools,
          [&](ShapeStyle& s)
          {
              auto& paint = t == ColorTarget::Fill ? s.fill : s.stroke;
              if (color)
                  paint = Paint{*color};
              else
                  paint.reset();
          });
    if (color && !doc.drawing.editOpen())
        tools.recentColors.use(*color);
}

inline void setStrokeWidth(DocumentSession& doc, ToolState& tools, float w)
{
    apply(doc, tools, [w](ShapeStyle& s) { s.strokeWidth = clampStrokeWidth(w); });
}
inline void setOpacity(DocumentSession& doc, ToolState& tools, float o)
{
    if (const auto groups = selectedGroups(doc); !groups.empty())
        doc.drawing.setGroupOpacity(groups, clampOpacity(o)); // new shapes keep their own
    else
        apply(doc, tools, [o](ShapeStyle& s) { s.opacity = clampOpacity(o); });
}
// Like Opacity: with only groups selected each blends as one picture.
inline void setBlend(DocumentSession& doc, ToolState& tools, BlendMode b)
{
    if (const auto groups = selectedGroups(doc); !groups.empty())
        doc.drawing.setGroupBlend(groups, b);
    else
        apply(doc, tools, [b](ShapeStyle& s) { s.blend = b; });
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
// The target's paint in a style.
inline std::optional<Paint>& paintOf(ShapeStyle& s, ColorTarget t) { return t == ColorTarget::Fill ? s.fill : s.stroke; }

// Changes the target's gradient, where there is one, with `change(Gradient&)`.
template <class Change>
void changeGradient(DocumentSession& doc, ToolState& tools, Change change)
{
    const ColorTarget t = tools.target;
    apply(doc, tools,
          [t, &change](ShapeStyle& s)
          {
              if (auto& paint = paintOf(s, t))
                  if (Gradient* g = paint->gradient())
                      change(*g);
          });
}

// Changes the color the picker shows with `change(Rgba8&)`: the solid color, or
// the chosen stop. A shape with "none" stays without.
template <class Change>
void changeColor(DocumentSession& doc, ToolState& tools, Change change)
{
    const ColorTarget t = tools.target;
    const std::size_t stop = tools.gradientStop;
    apply(doc, tools,
          [t, stop, &change](ShapeStyle& s)
          {
              auto& paint = paintOf(s, t);
              if (!paint)
                  return;
              if (Gradient* g = paint->gradient())
                  change(g->stops[std::min(stop, g->stops.size() - 1)].color);
              else
                  change(*paint->solid());
          });
}

// A color from the picker: into the chosen stop of a gradient, else as
// setTargetColor.
inline void setPickedColor(DocumentSession& doc, ToolState& tools, Rgba8 color)
{
    if (tools.targetPaint() && tools.targetPaint()->gradient())
        changeColor(doc, tools, [color](Rgba8& c) { c = color; });
    else
        setTargetColor(doc, tools, color);
}

// The alpha of the target color only: each shape keeps its own red, green and
// blue, and one with no such color stays without.
inline void setTargetAlpha(DocumentSession& doc, ToolState& tools, uint8_t alpha)
{
    changeColor(doc, tools, [alpha](Rgba8& c) { c.a = alpha; });
}

// Solid (no kind) or a gradient of a kind, for the target paint. A gradient made
// from a color runs from it to white (to black from white); between the kinds the
// stops are kept and the place is taken again; back to solid keeps the first stop.
inline void setPaintKind(DocumentSession& doc, ToolState& tools, std::optional<GradientKind> kind)
{
    const ColorTarget t = tools.target;
    tools.gradientStop = 0;
    apply(doc, tools,
          [t, kind](ShapeStyle& s)
          {
              auto& paint = paintOf(s, t);
              const Gradient* old = paint ? paint->gradient() : nullptr;
              if (!kind)
              {
                  if (old)
                      paint = Paint{old->stops.front().color};
                  return;
              }
              if (old && old->kind == *kind)
                  return;
              Gradient g;
              g.kind = *kind;
              if (old)
                  g.stops = old->stops;
              else if (paint)
              {
                  const Rgba8 from = *paint->solid();
                  const bool white = from.r == 255 && from.g == 255 && from.b == 255;
                  g.stops = {{0.0f, from}, {1.0f, white ? Rgba8{0, 0, 0, 255} : Rgba8{255, 255, 255, 255}}};
              }
              paint = Paint{std::move(g)};
          });
}

// Puts a whole paint (a swatch) on the target square. A shape that already has
// it keeps where its gradient is.
inline void setTargetPaint(DocumentSession& doc, ToolState& tools, const Paint& paint)
{
    if (const Rgba8* c = paint.solid())
    {
        setTargetColor(doc, tools, *c);
        return;
    }
    const ColorTarget t = tools.target;
    const Paint wanted = asSwatch(paint);
    tools.gradientStop = 0;
    apply(doc, tools,
          [t, &wanted](ShapeStyle& s)
          {
              auto& now = paintOf(s, t);
              if (!now || !(asSwatch(*now) == wanted))
                  now = wanted;
          });
}

// A look picked from a shape (the Eyedropper): all of it, or with `frontOnly` the
// paint of the front square, which may be "none". A shape that already looks like
// that is left as it is, the places of its gradients too.
inline void adoptStyle(DocumentSession& doc, ToolState& tools, ShapeStyle picked, bool frontOnly)
{
    unplaceGradients(picked);
    if (frontOnly)
    {
        if (const auto& paint = paintOf(picked, tools.target))
            setTargetPaint(doc, tools, *paint);
        else
            setTargetColor(doc, tools, std::nullopt);
        return;
    }
    tools.gradientStop = 0;
    apply(doc, tools,
          [&picked](ShapeStyle& s)
          {
              ShapeStyle now = s;
              unplaceGradients(now);
              if (!(now == picked))
                  s = picked;
          });
    rememberTargetColor(tools);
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
            unplaceGradients(tools.style); // a new shape gets the look, at its own place
            return;
        }
}
} // namespace styleedit
