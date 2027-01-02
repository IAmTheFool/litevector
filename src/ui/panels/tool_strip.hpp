#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>
#include "liteui.hpp"
#include "core/tools/tool_registry.hpp"
#include "state/app_state.hpp"
#include "ui/popup_menus.hpp"
#include "ui/widgets/icon_button.hpp"
#include "ui/widgets/artboard_icon.hpp"
#include "ui/widgets/curvature_icon.hpp"
#include "ui/widgets/cut_icons.hpp"
#include "ui/widgets/tool_icons.hpp"
#include "ui/widgets/tool_icons_pick.hpp"
#include "ui/widgets/tool_icons_lines.hpp"
#include "ui/widgets/width_icon.hpp"

// The icon of every tool: one row per ToolId, in the same order.
struct ToolIconRow
{
    ToolId id;
    void (*paint)(CanvasContext&, float w, float h);
};

inline constexpr std::array<ToolIconRow, kToolCount> kToolIcons{{
    {ToolId::Select, tool_icons::selectIcon},
    {ToolId::DirectSelect, tool_icons::directIcon},
    {ToolId::GroupSelect, tool_icons::groupSelectIcon},
    {ToolId::Lasso, tool_icons::lassoIcon},
    {ToolId::MagicWand, tool_icons::magicWandIcon},
    {ToolId::Pen, tool_icons::penIcon},
    {ToolId::Pencil, tool_icons::pencilIcon},
    {ToolId::Rect, tool_icons::rectIcon},
    {ToolId::Ellipse, tool_icons::ellipseIcon},
    {ToolId::Line, tool_icons::lineIcon},
    {ToolId::Arc, tool_icons::arcIcon},
    {ToolId::Spiral, tool_icons::spiralIcon},
    {ToolId::RectGrid, tool_icons::rectGridIcon},
    {ToolId::PolarGrid, tool_icons::polarGridIcon},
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
    {ToolId::Curvature, tool_icons::curvatureIcon},
    {ToolId::Smooth, tool_icons::smoothIcon},
    {ToolId::Shaper, tool_icons::shaperIcon},
    {ToolId::Eraser, tool_icons::eraserIcon},
    {ToolId::PathEraser, tool_icons::pathEraserIcon},
    {ToolId::Knife, tool_icons::knifeIcon},
    {ToolId::BlobBrush, tool_icons::blobBrushIcon},
    {ToolId::LivePaint, tool_icons::livePaintIcon},
    {ToolId::Width, tool_icons::widthIcon},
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

// The strip left of the canvas: one slot per tool group, two to a row. A slot
// shows the group's tool used last (AppState::shownTool); choosing goes through
// selectTool(), which finishes whatever the old tool had half done. A slot with
// more than one tool has a corner mark, and holding it down or right-clicking it
// opens the group's flyout.
class ToolStrip
{
public:
    ToolStrip(AppState& state, PopupMenus& popups) : popups_(popups)
    {
        strip_.style.direction = FlexDirection::Column;
        strip_.style.alignItems = Align::Center;
        strip_.style.gap = 2;
        strip_.style.width = Size::pixel(kWidth);
        strip_.style.flexShrink = 0;
        strip_.style.padding = EdgeInsets{6, 6, 6, 6};
        strip_.style.backgroundColor = Color{45, 45, 48};
        for (std::size_t i = 0; i < kToolGroupCount; i += 2)
        {
            View row;
            row.style.direction = FlexDirection::Row;
            row.style.gap = 2;
            row.style.flexShrink = 0;
            row.style.width = Size::pixel(2 * kButton + 2);
            add(row, state, static_cast<ToolGroup>(i));
            if (i + 1 < kToolGroupCount)
                add(row, state, static_cast<ToolGroup>(i + 1));
            strip_.addChild(std::move(row));
        }
    }
    ToolStrip(const ToolStrip&) = delete;
    ToolStrip& operator=(const ToolStrip&) = delete;

    View& view() { return strip_; }

private:
    static constexpr float kWidth = 78; // two buttons, the gap and the padding
    static constexpr float kButton = 32;
    static constexpr int kHoldMs = 350;

    // The press in progress on one slot.
    struct Hold
    {
        int timer = -1;
        bool opened = false; // the flyout opened: the release must not choose
        float x = 0, y = 0;  // where the slot's flyout goes

        void stop()
        {
            if (timer >= 0 && LiteUI::current())
                LiteUI::current()->removeInterval(timer);
            timer = -1;
        }
    };

    // Every tool of the group has its own button; only the shown one takes room.
    void add(View& row, AppState& state, ToolGroup group)
    {
        const std::vector<ToolId> tools = groupTools(group);
        const bool more = tools.size() > 1;
        auto hold = std::make_shared<Hold>();
        for (ToolId id : tools)
        {
            auto paint = [icon = kToolIcons[static_cast<std::size_t>(id)].paint, more](CanvasContext& c, float w, float h)
            {
                icon(c, w, h);
                if (!more)
                    return;
                c.setFillColor(tool_icons::kInk);
                c.beginPath(); // the corner mark
                c.moveTo(w, h - 5);
                c.lineTo(w, h);
                c.lineTo(w - 5, h);
                c.closePath();
                c.fill();
            };
            View button = makeIconButton(
                kButton, paint, [&state, id] { return state.activeTool == id; }, [&state, hold, id]
                {
                    if (!hold->opened)
                        state.selectTool(id);
                },
                toolName(id));
            button.tooltipText = [&state, id]
            {
                const std::string key = state.keys.chordFor(commands::toolCommand(id)).text();
                return key.empty() ? std::string(toolName(id)) : std::string(toolName(id)) + " (" + key + ")";
            };
            button.style.display = std::function<Display()>(
                [&state, group, id] { return state.shownTool(group) == id ? Display::Flex : Display::None; });
            if (more)
                addFlyout(button, group, hold);
            row.addChild(std::move(button));
        }
    }

    void addFlyout(View& button, ToolGroup group, std::shared_ptr<Hold> hold)
    {
        button.onLayout = [hold](float x, float y, float w, float)
        {
            if (w > 0) // hidden buttons have no place
                hold->x = x + w + 4, hold->y = y;
        };
        button.onPointerDown = [this, group, hold](PointerEvent& e)
        {
            e.stopPropagation();
            hold->stop();
            hold->opened = false;
            if (e.button == MouseButton::Right)
            {
                popups_.openFlyout(group, hold->x, hold->y);
                return;
            }
            if (e.button != MouseButton::Left || !LiteUI::current())
                return;
            hold->timer = LiteUI::current()->addInterval(
                kHoldMs,
                [popups = &popups_, group, hold]
                {
                    // stop() destroys this lambda: nothing captured is used after it.
                    const std::shared_ptr<Hold> keep = hold;
                    PopupMenus* menus = popups;
                    const ToolGroup which = group;
                    keep->stop();
                    keep->opened = true;
                    menus->openFlyout(which, keep->x, keep->y);
                });
        };
        button.onPointerUp = [hold](PointerEvent&) { hold->stop(); };
        button.onPointerCancel = [hold](PointerEvent&) { hold->stop(); };
    }

    PopupMenus& popups_;
    View strip_;
};
