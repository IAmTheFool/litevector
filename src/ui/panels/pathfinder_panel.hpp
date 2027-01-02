#pragma once
#include <array>
#include <cstddef>
#include <utility>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/edit_commands.hpp"
#include "state/pathfinder_grid.hpp"
#include "ui/damage_poller.hpp"

// The Pathfinder operations and Outline Stroke.
class PathfinderPanel
{
public:
    PathfinderPanel(AppState& state, DamagePoller& damage) : state_(state)
    {
        panel_.isCanvas = true;
        panel_.style.width = Size::full();
        panel_.style.height = Size::pixel(pathfindergrid::kHeight);
        panel_.style.flexShrink = 0;
        panel_.style.backgroundColor = Color{45, 45, 48};
        panel_.style.cursor = Cursor::Pointer;
        panel_.onPaint = [this](CanvasContext& ctx) { paint(ctx); };
        panel_.canvasDamage = damage.watch(
            [this]
            {
                const std::pair<bool, bool> now = enabled();
                if (now == shown_)
                    return false;
                shown_ = now;
                return true;
            });
        panel_.onPointerDown = [this](PointerEvent& e) { press(e); };
    }
    PathfinderPanel(const PathfinderPanel&) = delete;
    PathfinderPanel& operator=(const PathfinderPanel&) = delete;

    View& view() { return panel_; }

private:
    // Whether the operations, and Outline Stroke, have something to work on.
    std::pair<bool, bool> enabled() const
    {
        return {editcmd::canMakeCompound(state_), editcmd::canOutlineStroke(state_)};
    }

    void press(PointerEvent& e)
    {
        e.stopPropagation();
        if (e.button != MouseButton::Left || state_.overlays().dialogOpen())
            return;
        const auto at = pathfindergrid::hit(e.x, e.y);
        if (!at)
            return;
        const auto [operations, outline] = enabled();
        constexpr std::array<BooleanOp, 4> kOps{BooleanOp::Unite, BooleanOp::Subtract, BooleanOp::Intersect,
                                                BooleanOp::Exclude};
        if (*at == pathfindergrid::kOutline)
        {
            if (outline)
                editcmd::outlineStroke(state_);
        }
        else if (operations)
        {
            if (*at < pathfindergrid::kOperations && e.mods.alt)
                editcmd::compoundShape(state_, kOps[static_cast<std::size_t>(*at)]);
            else if (*at < pathfindergrid::kOperations)
                editcmd::combine(state_, kOps[static_cast<std::size_t>(*at)]);
            else // the buttons are in the order of the enum
                editcmd::pathfind(state_, static_cast<PathfinderOp>(*at - pathfindergrid::kOperations));
        }
    }

    void paint(CanvasContext& ctx)
    {
        using namespace pathfindergrid;
        const auto [operations, outline] = enabled();
        const Color text{225, 225, 228}, grey{95, 95, 100};
        ctx.setFont("", 13);
        ctx.setTextAlign(TextAlign::Start);
        ctx.setTextBaseline(TextBaseline::Middle);
        constexpr std::array<const char*, 4> kNames{"Unite", "Subtract", "Intersect", "Exclude"};
        ctx.setFont("", 11);
        ctx.setTextAlign(TextAlign::Center);
        for (int i = 0; i < kOperations; ++i)
        {
            icon(ctx, i, cellX(i) + kCell / 2 - 12, kHeader + 3, operations ? text : grey);
            ctx.setFillColor(operations ? text : grey);
            ctx.fillText(kNames[static_cast<std::size_t>(i)], cellX(i) + kCell / 2, kHeader + 36);
        }
        constexpr std::array<const char*, kPathfinds> kMore{"Divide", "Trim",    "Merge",
                                                            "Crop",   "Outline", "Minus Back"};
        ctx.setFont("", 12);
        for (int i = 0; i < kPathfinds; ++i)
        {
            const int column = i % 3, row = i / 3;
            const float x = kLeft + static_cast<float>(column) * kWide;
            const float y = kRowsTop + static_cast<float>(row) * kRowHeight;
            ctx.setStrokeColor(operations ? Color{110, 110, 115} : grey);
            ctx.setLineWidth(1.0f);
            ctx.strokeRect(x + 2, y + 1, kWide - 4, kRowHeight - 2);
            ctx.setFillColor(operations ? text : grey);
            ctx.fillText(kMore[static_cast<std::size_t>(i)], x + kWide / 2, y + kRowHeight / 2);
        }
        ctx.setStrokeColor(outline ? Color{110, 110, 115} : grey);
        ctx.setLineWidth(1.0f);
        ctx.strokeRect(kLeft + 2, kOutlineTop, kCell * kOperations - 4, kOutlineHeight);
        ctx.setFont("", 12);
        ctx.setFillColor(outline ? text : grey);
        ctx.fillText("Outline Stroke", kLeft + kCell * kOperations / 2, kOutlineTop + kOutlineHeight / 2);
    }

    // Two overlapping squares, 24 units across, with the result filled.
    static void icon(CanvasContext& ctx, int op, float x, float y, Color color)
    {
        constexpr float kSide = 16, kShift = 8;
        const auto fill = [&](float left, float top, float width, float height)
        { ctx.fillRect(x + left, y + top, width, height); };
        ctx.setFillColor(color);
        // The parts of each square outside the other, and the part they share.
        const bool first = op != 2, second = op == 0 || op == 3, both = op == 0 || op == 2;
        if (first)
        {
            fill(0, 0, kSide, kShift);
            fill(0, kShift, kShift, kShift);
        }
        if (second)
        {
            fill(kSide, kShift, kShift, kShift);
            fill(kShift, kSide, kSide, kShift);
        }
        if (both)
            fill(kShift, kShift, kShift, kShift);
        ctx.setStrokeColor(color);
        ctx.setLineWidth(1.0f);
        ctx.strokeRect(x, y, kSide, kSide);
        ctx.strokeRect(x + kShift, y + kShift, kSide, kSide);
    }

    AppState& state_;
    View panel_;
    std::pair<bool, bool> shown_{true, true};
};
