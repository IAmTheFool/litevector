#pragma once
#include <memory>
#include <string>
#include "liteui.hpp"
#include "state/path_commands.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/button.hpp"

// The modal dialog of Object > Simplify and Offset Path (Overlay::PathDialog,
// zIndex 180): one number. Enter or OK runs the command, Esc or Cancel does not.
//
// Pinned in memory: the callbacks capture `this`.
class PathDialog
{
public:
    PathDialog(AppState& state, DamagePoller& damage) : state_(state)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 180;
        overlay_.style.display = [this] { return open() ? Display::Flex : Display::None; };
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); }; // modal
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 14;
        panel.style.width = Size::pixel(340);
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;

        panel.addChild(makeText([this] { return grid() ? "Split Into Grid" : simplify() ? "Simplify" : "Offset Path"; }, 18, Color{240, 240, 242}));
        panel.addChild(makeText(
            [this]
            {
                const std::string unit = units::name(state_.units);
                if (grid())
                    return "Rows, columns, gutter in " + unit;
                return simplify() ? "Tolerance in " + unit + ": higher, fewer anchors" : "Distance in " + unit + ": below 0 goes inwards";
            },
            13,
            Color{170, 170, 175}));

        TextInput field;
        field.style.width = Size::full();
        field.style.height = Size::pixel(28);
        field.style.backgroundColor = Color{30, 30, 32, 255};
        field.fontSize = 14;
        field.textColor = Color{235, 235, 235, 255};
        field.caretColor = Color{235, 235, 235, 255};
        field.borderColor = Color{100, 100, 105, 255};
        field.onSubmit = [this](const std::string&) { confirm(); };
        field_ = field.state;
        panel.addChild(std::move(field));

        View buttons;
        buttons.style.direction = FlexDirection::Row;
        buttons.style.gap = 10;
        buttons.addChild(makeButton("OK", Color{0, 110, 200}, Color{20, 130, 225}, [this] { confirm(); }));
        buttons.addChild(makeButton("Cancel", Color{70, 70, 75}, Color{90, 90, 96},
                                    [this] { state_.closeOverlay(Overlay::PathDialog); }));
        panel.addChild(std::move(buttons));
        panel.addChild(makeOpeningProbe(damage));
        overlay_.addChild(std::move(panel));
    }
    PathDialog(const PathDialog&) = delete;
    PathDialog& operator=(const PathDialog&) = delete;

    View& view() { return overlay_; }

private:
    bool open() const { return state_.overlays().isOpen(Overlay::PathDialog); }
    bool grid() const { return state_.pathCommand == pathcmd::Command::Grid; }
    bool simplify() const { return state_.pathCommand == pathcmd::Command::Simplify; }
    void confirm()
    {
        if (pathcmd::confirm(state_, field_->text))
            state_.releaseFocus(); // the field is hidden now: keys must reach the shortcuts
    }

    static Text makeText(std::function<std::string()> label, float size, Color color)
    {
        Text t;
        t.label = std::move(label);
        t.fontSize = size;
        t.color = color;
        return t;
    }

    // A 1 x 1 canvas whose damage watch runs every frame: it fills the field
    // each time the dialog opens (as in the Rename dialog).
    View makeOpeningProbe(DamagePoller& damage)
    {
        View probe;
        probe.isCanvas = true;
        probe.style.width = Size::pixel(1);
        probe.style.height = Size::pixel(1);
        probe.onPaint = [](CanvasContext&) {};
        probe.canvasDamage = damage.watch(
            [this]
            {
                const unsigned openings = state_.overlays().openings(Overlay::PathDialog);
                if (seenOpenings_ != openings)
                {
                    seenOpenings_ = openings;
                    field_->text = pathcmd::lastText(state_);
                    field_->cursor = field_->text.size();
                    field_->dirty = true;
                    field_->requestFocus = open();
                }
                return false;
            });
        return probe;
    }

    AppState& state_;
    std::shared_ptr<TextInputState> field_;
    unsigned seenOpenings_ = ~0u;
    View overlay_;
};
