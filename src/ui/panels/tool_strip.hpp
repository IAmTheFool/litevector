#pragma once
#include <array>
#include <string>
#include "liteui.hpp"
#include "core/tools/tool_registry.hpp"
#include "state/app_state.hpp"
#include "ui/widgets/icon_button.hpp"
#include "ui/widgets/artboard_icon.hpp"
#include "ui/widgets/tool_icons.hpp"

// The icon of every tool: one row per ToolId, in the same order.
struct ToolIconRow
{
    ToolId id;
    void (*paint)(CanvasContext&, float w, float h);
};

inline constexpr std::array<ToolIconRow, kToolCount> kToolIcons{{
    {ToolId::Select, tool_icons::selectIcon},
    {ToolId::DirectSelect, tool_icons::directIcon},
    {ToolId::Pen, tool_icons::penIcon},
    {ToolId::Pencil, tool_icons::pencilIcon},
    {ToolId::Rect, tool_icons::rectIcon},
    {ToolId::Ellipse, tool_icons::ellipseIcon},
    {ToolId::Line, tool_icons::lineIcon},
    {ToolId::Polygon, tool_icons::polygonIcon},
    {ToolId::Star, tool_icons::starIcon},
    {ToolId::Rotate, tool_icons::rotateIcon},
    {ToolId::Scale, tool_icons::scaleIcon},
    {ToolId::Reflect, tool_icons::reflectIcon},
    {ToolId::Shear, tool_icons::shearIcon},
    {ToolId::Gradient, tool_icons::gradientIcon},
    {ToolId::Eyedropper, tool_icons::eyedropperIcon},
    {ToolId::AnchorPoint, tool_icons::anchorPointIcon},
    {ToolId::Scissors, tool_icons::scissorsIcon},
    {ToolId::ShapeBuilder, tool_icons::shapeBuilderIcon},
    {ToolId::Text, tool_icons::textIcon},
    {ToolId::Artboard, tool_icons::artboardIcon},
    {ToolId::Hand, tool_icons::handIcon},
}};

namespace tool_strip_detail
{
constexpr bool iconsComplete()
{
    for (std::size_t i = 0; i < kToolCount; ++i)
        if (static_cast<std::size_t>(kToolIcons[i].id) != i) // (a missing row has the wrong id for its place)
            return false;
    return true;
}
} // namespace tool_strip_detail
static_assert(tool_strip_detail::iconsComplete(),
              "kToolIcons needs exactly one icon row per ToolId, in the same order as the enum");

// The strip left of the canvas: one button per tool, two to a row. The selected tool is
// read live from AppState::activeTool; choosing goes through selectTool(), which
// finishes whatever the old tool had half done.
class ToolStrip
{
public:
    explicit ToolStrip(AppState& state)
    {
        strip_.style.direction = FlexDirection::Column;
        strip_.style.alignItems = Align::Center;
        strip_.style.gap = 2;
        strip_.style.width = Size::pixel(kWidth);
        strip_.style.flexShrink = 0;
        strip_.style.padding = EdgeInsets{6, 6, 6, 6};
        strip_.style.backgroundColor = Color{45, 45, 48};
        for (std::size_t i = 0; i < kToolCount; i += 2)
        {
            View row;
            row.style.direction = FlexDirection::Row;
            row.style.gap = 2;
            row.style.flexShrink = 0;
            add(row, state, kAllTools[i]);
            if (i + 1 < kToolCount)
                add(row, state, kAllTools[i + 1]);
            strip_.addChild(std::move(row));
        }
    }
    ToolStrip(const ToolStrip&) = delete;
    ToolStrip& operator=(const ToolStrip&) = delete;

    View& view() { return strip_; }

private:
    static constexpr float kWidth = 78; // two buttons, the gap and the padding
    static constexpr float kButton = 32;

    static void add(View& row, AppState& state, ToolId id)
    {
        row.addChild(makeIconButton(
            kButton, kToolIcons[static_cast<std::size_t>(id)].paint, [&state, id] { return state.activeTool == id; },
            [&state, id] { state.selectTool(id); }, std::string(toolName(id)) + " (" + toolKey(id) + ")"));
    }
    View strip_;
};
