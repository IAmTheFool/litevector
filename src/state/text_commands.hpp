// What the text bar, the keyboard and a double-click do, without UI.
#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "core/text/text_shape.hpp"
#include "core/tools/text_tool.hpp"
#include "state/app_state.hpp"

namespace textcmd
{
inline TextTool& tool(AppState& s) { return static_cast<TextTool&>(s.tools.get(ToolId::Text)); }

// Gives the state its fonts, and keeps frame text laid out after every change.
inline void useFonts(AppState& s, const GlyphOutliner& fonts)
{
    s.fonts = &fonts;
    s.drawing.setDerive(
        [&fonts](Document& doc)
        {
            for (const Shape* shape : allShapes(doc))
                if (isFrameText(*shape))
                    if (Shape* mine = findShape(doc, shape->id))
                        reflow(*mine, fonts);
        });
}

inline bool editing(AppState& s) { return tool(s).editing(); }

inline void type(AppState& s, std::string_view text)
{
    ToolContext ctx = s.toolContext();
    tool(s).type(ctx, text);
}

inline void key(AppState& s, TextKey k, bool shift, bool ctrl)
{
    ToolContext ctx = s.toolContext();
    tool(s).key(ctx, k, shift, ctrl);
}

// Once a frame: the session follows what others did to the document.
inline void sync(AppState& s)
{
    ToolContext ctx = s.toolContext();
    tool(s).sync(ctx);
}

// A double-click on a text with the Selection tool edits it. False when there
// is no editable text there (a text inside a group is entered first).
inline bool editAt(AppState& s, Point p)
{
    ToolContext ctx = s.toolContext();
    const auto id = ctx.hit(p);
    if (!id || ctx.unitOf(*id) != *id)
        return false;
    const Shape* shape = s.drawing.find(*id);
    if (!shape || !isText(*shape) || !ctx.fonts)
        return false;
    s.selectTool(ToolId::Text);
    ToolContext now = s.toolContext();
    tool(s).edit(now, *id, p);
    return true;
}

// The font the text bar shows: of the text being edited, else of the first
// selected text, else what new text gets.
inline FontSpec shownFont(AppState& s)
{
    if (tool(s).editing())
        return tool(s).font();
    for (NodeId id : s.selection.shapeIds(s.drawing.document()))
        if (const Shape* shape = s.drawing.find(id))
            if (const TextObject* text = textOf(*shape))
                return text->font;
    return s.font;
}

// Applies `change` to the font of new text and of every selected text (only the
// part that changes: each keeps the rest of its own font). One undo step.
template <class Change>
void changeFont(AppState& s, Change change)
{
    change(s.font);
    if (!s.fonts)
        return;
    ToolContext ctx = s.toolContext();
    if (tool(s).editing())
    {
        FontSpec font = tool(s).font();
        change(font);
        tool(s).setFont(ctx, font);
        return;
    }
    std::vector<Shape> changed;
    for (NodeId id : s.selection.shapeIds(s.drawing.document()))
    {
        const Shape* shape = s.drawing.find(id);
        const TextObject* old = shape ? textOf(*shape) : nullptr;
        if (!old || !isEditable(s.drawing.document(), id))
            continue;
        Shape next = *shape;
        TextObject text = *old;
        change(text.font);
        if (text.font != old->font && setText(next, *s.fonts, std::move(text)))
            changed.push_back(std::move(next));
    }
    if (changed.empty())
        return;
    if (s.drawing.editOpen()) // a slider drag: the gesture makes the one step
        for (const Shape& shape : changed)
            s.drawing.editShape(shape);
    else
        s.drawing.replaceShapes(changed);
}
} // namespace textcmd
