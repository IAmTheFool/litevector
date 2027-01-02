#pragma once
#include <array>
#include <optional>
#include <vector>
#include "core/color/recent_colors.hpp"
#include "core/ops/align_ops.hpp"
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

    // The tool a slot of the strip shows: the active one if it is in the group,
    // else the group's last used, else its first.
    ToolId shownTool(ToolGroup group) const
    {
        if (toolGroup(activeTool) == group)
            return activeTool;
        if (const auto& last = lastUsed[static_cast<std::size_t>(group)])
            return *last;
        return groupTools(group).front();
    }
    void rememberTool(ToolId id) { lastUsed[static_cast<std::size_t>(toolGroup(id))] = id; }
    std::array<std::optional<ToolId>, kToolGroupCount> lastUsed{};
    std::size_t gradientStop = 0;                  // the stop the color picker changes
    ToolOptions options;                           // sides, points, corner radius: see core/tools/option_defs.hpp
    ToolSet tools;
    const GlyphOutliner* fonts = nullptr; // set by App; null: no text
    FontSpec font;                        // the font new text gets
    RecentColors recentColors; // colors applied, newest first
    Clipboard clipboard;
    std::vector<WidthProfile> savedProfiles; // kept in the preferences
    AlignSettings align; // what Align and Distribute work against (state/align_commands.hpp)

    // What the style was last copied from (see styleedit::syncFromSelection): the
    // selection's and the drawing's revisions.
    unsigned syncedSelection = ~0u, syncedDrawing = ~0u;
    unsigned optionsSyncedSelection = ~0u, optionsSyncedDrawing = ~0u; // the same for the tool options

    Tool& currentTool() { return tools.get(activeTool); }

    // What the target square holds, or nothing when it is "none".
    const std::optional<Paint>& targetPaint() const { return target == ColorTarget::Fill ? style.fill : style.stroke; }

    // The color the picker shows: the target's color, or that of the chosen stop
    // of its gradient. Nothing when it is "none".
    std::optional<Rgba8> targetColor() const
    {
        const std::optional<Paint>& p = targetPaint();
        if (!p)
            return std::nullopt;
        if (const Gradient* g = p->gradient())
            return g->stops[std::min(gradientStop, g->stops.size() - 1)].color;
        return *p->solid();
    }
};
