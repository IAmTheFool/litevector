#pragma once
#include <algorithm>
#include <optional>
#include <string>
#include "liteui.hpp"
#include "state/transform_commands.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/button.hpp"
#include "ui/widgets/number_field.hpp"

// The Transform panel: X, Y, width, height and angle of the selection, and
// the nine points (the grid) that X, Y, the stretch and the turn are measured at.
// Each is a number box (ui/widgets/number_field.hpp): Enter or leaving applies (one undo
// step), Esc drops what was typed, a drag across a box is one step. The angle turns the selection by that many degrees,
// clockwise, and reads 0 again afterwards. "Link" keeps width and height in
// proportion. See core/ops/transform_ops.hpp for what each field does.
// Pinned in memory: the callbacks capture `this`.
class TransformPanel
{
public:
    TransformPanel(AppState& state, DamagePoller& damage) : state_(state), damage_(damage)
    {
        panel_.style.direction = FlexDirection::Column;
        panel_.style.width = Size::full();
        panel_.style.padding = EdgeInsets{8, 8, 8, 8};
        panel_.style.gap = 6;
        panel_.style.backgroundColor = Color{52, 52, 56};

        View top = row();
        top.addChild(makeGrid(damage));
        View xy;
        xy.style.direction = FlexDirection::Column;
        xy.style.gap = 4;
        xy.addChild(makeField("X", xform::Field::X));
        xy.addChild(makeField("Y", xform::Field::Y));
        top.addChild(std::move(xy));
        panel_.addChild(std::move(top));

        View size = row();
        size.addChild(makeField("W", xform::Field::Width));
        size.addChild(makeField("H", xform::Field::Height));
        size.addChild(makeLink());
        panel_.addChild(std::move(size));

        View angle = row();
        angle.addChild(makeField("\xE2\x88\xA0", xform::Field::Angle)); // the angle sign
        panel_.addChild(std::move(angle));
    }
    TransformPanel(const TransformPanel&) = delete;
    TransformPanel& operator=(const TransformPanel&) = delete;

    View& view() { return panel_; }

    // Three rows and their spacing: the tallest is the reference grid.
    static constexpr float kHeight = 8 + 58 + 6 + 26 + 6 + 22 + 8;

private:
    static constexpr float kCell = 14, kGap = 4, kGrid = 3 * kCell + 4 * kGap; // the grid is kGrid square

    static View row()
    {
        View r;
        r.style.direction = FlexDirection::Row;
        r.style.alignItems = Align::Center;
        r.style.gap = 6;
        return r;
    }

    // The nine reference points: click one to measure there.
    View makeGrid(DamagePoller& damage)
    {
        View grid;
        grid.isCanvas = true;
        grid.style.width = Size::pixel(kGrid);
        grid.style.height = Size::pixel(kGrid);
        grid.style.flexShrink = 0;
        grid.style.cursor = Cursor::Pointer;
        grid.onPaint = [this](CanvasContext& ctx)
        {
            ctx.setFillColor(Color{40, 40, 44});
            ctx.fillRect(0, 0, kGrid, kGrid);
            for (int i = 0; i < 9; ++i)
            {
                const float column = static_cast<float>(i % 3), line = static_cast<float>(i - i % 3) / 3.0f;
                ctx.setFillColor(static_cast<int>(state_.transformRef) == i ? Color{40, 140, 255} : Color{120, 120, 126});
                ctx.fillRect(kGap + column * (kCell + kGap), kGap + line * (kCell + kGap), kCell, kCell);
            }
        };
        grid.canvasDamage = damage.watch(
            [this]
            {
                if (gridShown_ == state_.transformRevision)
                    return false;
                gridShown_ = state_.transformRevision;
                return true;
            });
        grid.onPointerDown = [this](PointerEvent& e)
        {
            e.stopPropagation();
            if (e.button != MouseButton::Left || state_.overlays().dialogOpen())
                return;
            const int col = std::clamp(static_cast<int>(e.x / (kGrid / 3)), 0, 2);
            const int line = std::clamp(static_cast<int>(e.y / (kGrid / 3)), 0, 2);
            xformcmd::setRef(state_, static_cast<xform::Ref>(line * 3 + col));
        };
        return grid;
    }

    // "X" and a number box.
    View makeField(const std::string& label, xform::Field which)
    {
        View r = row();
        r.style.gap = 4;
        Text t;
        t.label = label;
        t.fontSize = 13;
        t.color = Color{170, 170, 175};
        View name;
        name.style.width = Size::pixel(14);
        name.style.flexShrink = 0;
        name.addChild(t);
        r.addChild(std::move(name));

        const bool angle = which == xform::Field::Angle;
        r.addChild(makeNumberField(
            damage_, 58, ring_,
            // Sizes too small to use are refused by the command, not clamped here.
            {.min = -1e7, .max = 1e7, .step = 1, .unit = angle ? "" : "px", .hideUnit = true},
            {.get = [this, which] { return value(which); },
             .set =
                 [this, which](double v)
             {
                 if (!drag_)
                 {
                     xformcmd::apply(state_, which, v);
                     return;
                 }
                 if (which == xform::Field::Angle)
                     turned_ = v;
                 xformcmd::dragTo(state_, *drag_, which, v);
             },
             .begin = [this] { drag_ = xformcmd::beginDrag(state_); },
             .end =
                 [this]
             {
                 xformcmd::endDrag(state_, drag_ ? &*drag_ : nullptr);
                 drag_.reset();
                 turned_ = 0;
             },
             .release = [this] { state_.releaseFocus(); },
             .enabled = [this] { return xformcmd::frame(state_).has_value(); },
             .units = [this] { return state_.units; }}));
        return r;
    }

    double value(xform::Field which) const
    {
        if (which == xform::Field::Angle)
            return turned_; // "turn by": 0 except while being scrubbed
        const auto f = xformcmd::frame(state_);
        if (!f)
            return 0;
        return which == xform::Field::X       ? f->x
               : which == xform::Field::Y     ? f->y
               : which == xform::Field::Width ? f->width
                                              : f->height;
    }

    View makeLink()
    {
        View b = makeButton("Link", Color{70, 70, 75}, Color{90, 90, 96}, [this] { xformcmd::toggleLinked(state_); });
        b.style.padding = EdgeInsets{5, 6, 5, 6};
        b.style.backgroundColor = [this] { return state_.transformLinked ? Color{0, 110, 200} : Color{70, 70, 75}; };
        return b;
    }

    AppState& state_;
    DamagePoller& damage_;
    NumberRing ring_ = makeNumberRing();
    std::optional<xformcmd::Drag> drag_;
    double turned_ = 0;
    unsigned gridShown_ = ~0u;
    View panel_;
};
