#pragma once
#include <array>
#include <cstddef>
#include "liteui.hpp"
#include "state/align_commands.hpp"
#include "state/align_grid.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/number_field.hpp"

// The Align panel: what to align to (the selection, the artboard or the key
// object), six alignments, six distributions, and distribute spacing with a
// typed gap or Auto. The buttons are one canvas (state/align_grid.hpp says
// where); the gap is a number box under it.
// Pinned in memory: the callbacks capture `this`.
class AlignPanel
{
public:
    static constexpr float kFieldRow = 32;
    static constexpr float kHeight = aligngrid::kHeight + kFieldRow;

    AlignPanel(AppState& state, DamagePoller& damage) : state_(state)
    {
        panel_.style.direction = FlexDirection::Column;
        panel_.style.width = Size::full();
        panel_.style.height = Size::pixel(kHeight);
        panel_.style.flexShrink = 0;
        panel_.style.backgroundColor = Color{45, 45, 48};

        View buttons;
        buttons.isCanvas = true;
        buttons.style.width = Size::full();
        buttons.style.height = Size::pixel(aligngrid::kHeight);
        buttons.style.flexShrink = 0;
        buttons.style.cursor = Cursor::Pointer;
        buttons.onPaint = [this](CanvasContext& ctx) { paint(ctx); };
        buttons.canvasDamage = damage.watch(
            [this]
            {
                const Shown now = shown();
                if (now == shown_)
                    return false;
                shown_ = now;
                return true;
            });
        buttons.onPointerDown = [this](PointerEvent& e) { press(e); };
        panel_.addChild(std::move(buttons));
        panel_.addChild(makeGapRow(damage));
    }
    AlignPanel(const AlignPanel&) = delete;
    AlignPanel& operator=(const AlignPanel&) = delete;

    View& view() { return panel_; }

private:
    // Everything the buttons' look depends on.
    struct Shown
    {
        AlignTo to;
        bool autoSpacing, align, distribute, spacing;
        bool operator==(const Shown&) const = default;
    };
    Shown shown() const
    {
        return {state_.align.to, state_.align.autoSpacing, aligncmd::canAlign(state_), aligncmd::canDistribute(state_),
                aligncmd::canDistributeSpacing(state_)};
    }

    View makeGapRow(DamagePoller& damage)
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.alignItems = Align::Center;
        row.style.padding = EdgeInsets{4, 6, 4, 6};
        row.style.gap = 6;
        Text t;
        t.label = "Gap";
        t.fontSize = 13;
        t.color = Color{170, 170, 175};
        View name;
        name.style.width = Size::pixel(28);
        name.style.flexShrink = 0;
        name.addChild(t);
        row.addChild(std::move(name));
        row.addChild(makeNumberField(damage, 72, ring_, {.min = -1e6, .max = 1e6, .step = 1, .unit = "px"},
                                     {.get = [this] { return state_.align.spacing; },
                                      .set = [this](double v) { aligncmd::setSpacing(state_, v); },
                                      .release = [this] { state_.releaseFocus(); },
                                      .units = [this] { return state_.units; }}));
        return row;
    }

    void press(PointerEvent& e)
    {
        using namespace aligngrid;
        e.stopPropagation();
        if (e.button != MouseButton::Left || state_.overlays().dialogOpen())
            return;
        const auto at = hit(e.x, e.y);
        if (!at)
            return;
        const int button = *at;
        if (button < kAlign)
            aligncmd::setAlignTo(state_, static_cast<AlignTo>(button - kTo));
        else if (button < kDistribute)
        {
            if (aligncmd::canAlign(state_))
                aligncmd::align(state_, static_cast<Alignment>(button - kAlign));
        }
        else if (button < kSpaceAcross)
        {
            if (aligncmd::canDistribute(state_))
                aligncmd::distribute(state_, static_cast<Alignment>(button - kDistribute));
        }
        else if (button == kAuto)
            aligncmd::toggleAutoSpacing(state_);
        else if (aligncmd::canDistributeSpacing(state_))
            aligncmd::distributeSpacing(state_, button == kSpaceAcross ? Axis::Horizontal : Axis::Vertical);
    }

    void paint(CanvasContext& ctx)
    {
        using namespace aligngrid;
        const Shown now = shown();
        const Color text{225, 225, 228}, grey{95, 95, 100}, dim{170, 170, 175};
        const Color on{0, 110, 200}, off{70, 70, 75};
        ctx.setTextBaseline(TextBaseline::Middle);
        ctx.setFont("", 11);
        ctx.setTextAlign(TextAlign::Start);
        ctx.setFillColor(dim);
        ctx.fillText("Align", kLeft, kAlignLabel);
        ctx.fillText("Distribute", kLeft, kDistributeLabel);
        ctx.fillText(now.to == AlignTo::Key && !now.align ? "Click a selected object to set the key" : "Distribute spacing",
                     kLeft, kSpacingLabel);

        ctx.setTextAlign(TextAlign::Center);
        constexpr std::array<const char*, 3> kTargets{"Selection", "Artboard", "Key Object"};
        for (int i = 0; i < 3; ++i)
        {
            const Box b = box(kTo + i);
            ctx.setFillColor(static_cast<int>(now.to) == i ? on : off);
            ctx.fillRect(b.x + 1, b.y, b.width - 2, b.height);
            ctx.setFillColor(text);
            ctx.fillText(kTargets[static_cast<std::size_t>(i)], b.x + b.width / 2, b.y + b.height / 2);
        }
        for (int i = 0; i < 6; ++i)
        {
            alignIcon(ctx, static_cast<Alignment>(i), box(kAlign + i), now.align ? text : grey);
            distributeIcon(ctx, static_cast<Alignment>(i), box(kDistribute + i), now.distribute ? text : grey);
        }
        constexpr std::array<const char*, 3> kSpacing{"Horizontal", "Vertical", "Auto"};
        for (int i = 0; i < 3; ++i)
        {
            const Box b = box(kSpaceAcross + i);
            const bool toggle = kSpaceAcross + i == kAuto;
            ctx.setFillColor(toggle && now.autoSpacing ? on : off);
            ctx.fillRect(b.x + 1, b.y, b.width - 2, b.height);
            ctx.setFillColor(toggle || now.spacing ? text : grey);
            ctx.fillText(kSpacing[static_cast<std::size_t>(i)], b.x + b.width / 2, b.y + b.height / 2);
        }
    }

    static bool sideways(Alignment how)
    {
        return how == Alignment::Left || how == Alignment::HCenter || how == Alignment::Right;
    }
    // 0, 0.5 or 1: the low side, the middle or the high side.
    static float place(Alignment how)
    {
        return static_cast<float>(static_cast<int>(how) % 3) / 2.0f;
    }

    // A 20 unit square in the middle of the cell, drawn with the two axes
    // swapped for the vertical ones: `rect` takes (across, down) for the
    // horizontal icon.
    static void bar(CanvasContext& ctx, const aligngrid::Box& cell, bool flat, float u, float v, float w, float h)
    {
        const float x = cell.x + cell.width / 2 - 10, y = cell.y + cell.height / 2 - 10;
        if (flat)
            ctx.fillRect(x + u, y + v, w, h);
        else
            ctx.fillRect(x + v, y + u, h, w);
    }

    // Two bars against a line.
    static void alignIcon(CanvasContext& ctx, Alignment how, const aligngrid::Box& cell, Color color)
    {
        const bool flat = sideways(how);
        const float at = place(how);
        ctx.setFillColor(color);
        bar(ctx, cell, flat, at * 19, 0, 1, 20);
        for (const auto& [top, length] : {std::pair{4.0f, 14.0f}, std::pair{12.0f, 9.0f}})
            bar(ctx, cell, flat, at * (20 - length), top, length, 4);
    }

    // Three bars, with a line at the side or centre that gets evenly spaced.
    static void distributeIcon(CanvasContext& ctx, Alignment how, const aligngrid::Box& cell, Color color)
    {
        const bool flat = sideways(how);
        const float at = place(how);
        ctx.setFillColor(color);
        for (int i = 0; i < 3; ++i)
        {
            const float start = static_cast<float>(i) * 8;
            bar(ctx, cell, flat, start + at * 3, 0, 1, 20);
            bar(ctx, cell, flat, start, 5, 4, 10);
        }
    }

    AppState& state_;
    NumberRing ring_ = makeNumberRing();
    View panel_;
    Shown shown_{AlignTo::Selection, true, true, true, true};
};
