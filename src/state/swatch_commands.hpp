#pragma once
#include <cstddef>
#include <optional>
#include "state/document_session.hpp"
#include "state/style_editing.hpp"
#include "state/tool_state.hpp"

// What the Swatches panel does. The list belongs to the document: changing it is
// one undo step and is saved with the file.
namespace swatchcmd
{
// The swatch that holds what the front square holds, if any.
inline std::optional<std::size_t> current(const DocumentSession& doc, const ToolState& tools)
{
    const auto& paint = tools.targetPaint();
    return paint ? swatchIndex(doc.drawing.document().swatches, *paint) : std::nullopt;
}

inline bool canAdd(const DocumentSession& doc, const ToolState& tools)
{
    return tools.targetPaint() && !current(doc, tools) && doc.drawing.document().swatches.size() < kMaxSwatches;
}

// Saves what the front square holds.
inline bool add(DocumentSession& doc, const ToolState& tools)
{
    const auto& paint = tools.targetPaint();
    if (!paint || !canAdd(doc, tools))
        return false;
    auto swatches = doc.drawing.document().swatches;
    swatches.push_back(asSwatch(*paint));
    return doc.drawing.setSwatches(swatches);
}

// Deletes the swatch the front square holds. Shapes keep their paint.
inline bool remove(DocumentSession& doc, const ToolState& tools)
{
    const auto at = current(doc, tools);
    if (!at)
        return false;
    auto swatches = doc.drawing.document().swatches;
    swatches.erase(swatches.begin() + static_cast<std::ptrdiff_t>(*at));
    return doc.drawing.setSwatches(swatches);
}

// Puts a swatch on the front square and the selection.
inline void use(DocumentSession& doc, ToolState& tools, std::size_t index)
{
    const auto& swatches = doc.drawing.document().swatches;
    if (index >= swatches.size())
        return;
    const Paint paint = swatches[index];
    styleedit::setTargetPaint(doc, tools, paint);
}
} // namespace swatchcmd
