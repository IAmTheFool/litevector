#pragma once
#include <vector>
#include "core/ops/live_option_ops.hpp"
#include "state/document_session.hpp"
#include "state/tool_state.hpp"

// Changing the tool options (the options bar) also changes the selected shapes that
// were drawn with them and still are what they were drawn as (LiveShape): a
// polygon's sides, a star's points, a rectangle's corners, a pie's angles. Like the style
// controls: a drag of a slider is ONE undo step (beginGesture ... endGesture), and
// a change outside a gesture is a step of its own.
namespace optionedit
{
inline void beginGesture(DocumentSession& doc) { doc.drawing.beginEdit(doc.selection.shapeIds(doc.drawing.document())); }

inline void endGesture(DocumentSession& doc) { doc.drawing.commitEdit(); }

// Gives the options to every selected shape of that tool's kind.
inline void apply(DocumentSession& doc, ToolState& tools, ToolId tool)
{
    std::vector<Shape> changed;
    for (NodeId id : doc.selection.shapeIds(doc.drawing.document()))
        if (const Shape* s = doc.drawing.find(id))
        {
            Shape next = *s;
            if (liveopt::write(next, tool, tools.options))
                changed.push_back(std::move(next));
        }
    if (changed.empty())
        return;
    if (doc.drawing.editOpen())
        for (const Shape& s : changed)
            doc.drawing.editShape(s);
    else
        doc.drawing.replaceShapes(changed);
}

// Sets the option (for the shapes drawn from now on) and gives it to every selected
// shape of that tool's kind.
inline void set(DocumentSession& doc, ToolState& tools, const OptionDef& def, double value)
{
    setOption(tools.options, def, value);
    apply(doc, tools, def.tool);
}

// The tool whose options the bar shows: the active tool's, or when it has none (the
// Selection tools) those of the first selected shape that has some.
inline ToolId barTool(const DocumentSession& doc, const ToolState& tools)
{
    if (hasOptions(tools.activeTool))
        return tools.activeTool;
    for (NodeId id : doc.selection.shapeIds(doc.drawing.document()))
        if (const Shape* s = doc.drawing.find(id))
            if (const auto tool = liveopt::toolOf(*s))
                return *tool;
    return tools.activeTool;
}

// When the selection or the drawing changes, the options show the first selected
// shape that has some (so the sliders match what is selected). Not during a drag.
inline void syncFromSelection(const DocumentSession& doc, ToolState& tools)
{
    if (doc.drawing.editOpen())
        return;
    if (tools.optionsSyncedSelection == doc.selection.revision() && tools.optionsSyncedDrawing == doc.drawing.revision())
        return;
    tools.optionsSyncedSelection = doc.selection.revision();
    tools.optionsSyncedDrawing = doc.drawing.revision();
    for (NodeId id : doc.selection.shapeIds(doc.drawing.document()))
        if (const Shape* s = doc.drawing.find(id); s && liveopt::read(tools.options, *s))
            return;
}
} // namespace optionedit
