#pragma once
#include <array>
#include <memory>
#include <string>
#include "liteui.hpp"
#include "state/transform_commands.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/button.hpp"

// Top of the right-hand column: X, Y, width, height and angle of the selection, and
// the nine points (the grid) that X, Y, the stretch and the turn are measured at.
// Type a number and press Enter to apply it (one undo step); Esc or a click elsewhere
// gives the old numbers back. The angle turns the selection by that many degrees,
// clockwise, and reads 0 again afterwards. "Link" keeps width and height in
// proportion. See core/ops/transform_ops.hpp for what each field does.
// Pinned in memory: the callbacks capture `this`.
class TransformPanel
{
public:
    TransformPanel(AppState& state, DamagePoller& damage) : state_(state)
    {
        panel_.style.direction = FlexDirection::Column;
        panel_.style.width = Size::full();
        panel_.style.padding = EdgeInsets{8, 8, 8, 8};
        panel_.style.gap = 6;
        panel_.style.backgroundColor = Color{52, 52, 56};

        Text title;
        title.label = std::string("Transform");
        title.fontSize = 14;
        title.color = Color{240, 240, 242};
        panel_.addChild(title);

        View top = row();
        top.addChild(makeGrid(damage));
        View xy;
        xy.style.direction = FlexDirection::Column;
        xy.style.gap = 4;
        xy.addChild(makeField("X", xform::Field::X, 0));
        xy.addChild(makeField("Y", xform::Field::Y, 1));
        top.addChild(std::move(xy));
        panel_.addChild(std::move(top));

        View size = row();
        size.addChild(makeField("W", xform::Field::Width, 2));
        size.addChild(makeField("H", xform::Field::Height, 3));
        size.addChild(makeLink());
        panel_.addChild(std::move(size));

        View angle = row();
        angle.addChild(makeField("\xE2\x88\xA0", xform::Field::Angle, 4)); // the angle sign
        panel_.addChild(std::move(angle));
        panel_.addChild(makeRefresher(damage));
    }
    TransformPanel(const TransformPanel&) = delete;
    TransformPanel& operator=(const TransformPanel&) = delete;

    View& view() { return panel_; }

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

    // "X" and a number box: Enter applies.
    View makeField(const std::string& label, xform::Field which, std::size_t slot)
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

        TextInput field;
        field.style.width = Size::pixel(58);
        field.style.height = Size::pixel(26);
        field.style.flexShrink = 0;
        field.style.backgroundColor = Color{30, 30, 32, 255};
        field.fontSize = 13;
        field.textColor = Color{235, 235, 235, 255};
        field.caretColor = Color{235, 235, 235, 255};
        field.borderColor = Color{100, 100, 105, 255};
        field.onSubmit = [this, which](const std::string& text)
        {
            xformcmd::applyText(state_, which, text);
            refresh(); // a number that did not apply gives the old one back
            state_.releaseFocus();
        };
        fields_[slot] = field.state;
        r.addChild(std::move(field));
        return r;
    }

    View makeLink()
    {
        View b = makeButton("Link", Color{70, 70, 75}, Color{90, 90, 96}, [this] { xformcmd::toggleLinked(state_); });
        b.style.padding = EdgeInsets{5, 6, 5, 6};
        b.style.backgroundColor = [this] { return state_.transformLinked ? Color{0, 110, 200} : Color{70, 70, 75}; };
        return b;
    }

    // Puts the selection's numbers in the boxes (empty without a selection).
    void refresh()
    {
        const auto f = xformcmd::frame(state_);
        const std::array<std::string, 5> text = {f ? xform::formatNumber(f->x) : "", f ? xform::formatNumber(f->y) : "",
                                                 f ? xform::formatNumber(f->width) : "",
                                                 f ? xform::formatNumber(f->height) : "", f ? "0" : ""};
        for (std::size_t i = 0; i < fields_.size(); ++i)
            if (fields_[i])
            {
                fields_[i]->text = text[i];
                fields_[i]->cursor = text[i].size();
                fields_[i]->dirty = true;
            }
    }

    // A 1 x 1 canvas whose damage watch runs every frame: the boxes follow the
    // selection, the drawing and the reference point.
    View makeRefresher(DamagePoller& damage)
    {
        View probe;
        probe.isCanvas = true;
        probe.style.width = Size::pixel(1);
        probe.style.height = Size::pixel(1);
        probe.onPaint = [](CanvasContext&) {};
        probe.canvasDamage = damage.watch(
            [this]
            {
                const auto now = std::make_tuple(state_.drawing.revision(), state_.selection.revision(), state_.transformRevision);
                if (now != seen_)
                {
                    seen_ = now;
                    refresh();
                }
                return false;
            });
        return probe;
    }

    AppState& state_;
    std::array<std::shared_ptr<TextInputState>, 5> fields_;
    std::tuple<unsigned, unsigned, unsigned> seen_{~0u, ~0u, ~0u};
    unsigned gridShown_ = ~0u;
    View panel_;
};
