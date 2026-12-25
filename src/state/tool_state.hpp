#pragma once
#include "core/color/recent_colors.hpp"
#include "core/ops/clipboard_ops.hpp"
#include "core/style/style_defaults.hpp"
#include "core/tools/option_defs.hpp"
#include "core/tools/tool_set.hpp"

// What the user draws with: the look new shapes get, which of its two colors the
// palette changes, the tools and which one is active, the colors used recently,
// and the clipboard.
struct ToolState
{
    ShapeStyle style;                              // new shapes get this; with a selection it shows the selection's
    ColorTarget target = ColorTarget::Fill;   // the front square of the fill/stroke widget
    ToolId activeTool = ToolId::Select;
    ToolOptions options;                           // sides, points, corner radius: see core/tools/option_defs.hpp
    ToolSet tools;
    RecentColors recentColors; // colors applied, newest first
    Clipboard clipboard;

    // What the style was last copied from (see styleedit::syncFromSelection): the
    // selection's and the drawing's revisions.
    unsigned syncedSelection = ~0u, syncedDrawing = ~0u;
    unsigned optionsSyncedSelection = ~0u, optionsSyncedDrawing = ~0u; // the same for the tool options

    Tool& currentTool() { return tools.get(activeTool); }

    // The color the target square holds, or nothing when it is "none".
    std::optional<Rgba8> targetColor() const { return target == ColorTarget::Fill ? style.fill : style.stroke; }
};
