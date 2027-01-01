#pragma once
#include <array>
#include <functional>
#include <memory>
#include <string>
#include "liteui.hpp"
#include "state/transform_dialog_commands.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/button.hpp"

// The modal dialog of the Transform menu (Overlay::TransformDialog, zIndex 180).
// Enter or OK transforms the selection, Copy transforms a copy, Esc or Cancel does
// neither. There is no live preview.
//
// Pinned in memory: the callbacks capture `this`.
class TransformDialog
{
public:
    TransformDialog(AppState& state, DamagePoller& damage) : state_(state)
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
        panel.style.gap = 10;
        panel.style.width = Size::pixel(340);
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;

        panel.addChild(makeText([this] { return std::string(xformcmd::title(state_.transformCommand)); }, 18, Color{240, 240, 242}));
        for (std::size_t i = 0; i < xformcmd::kFields; ++i)
            panel.addChild(makeRow(i));

        View mirrors = buttonRow();
        mirrors.style.display = [this] { return state_.transformCommand == xformcmd::Command::Each ? Display::Flex : Display::None; };
        mirrors.addChild(makeToggle("Reflect X", reflectX_));
        mirrors.addChild(makeToggle("Reflect Y", reflectY_));
        panel.addChild(std::move(mirrors));

        View buttons = buttonRow();
        buttons.addChild(makeButton("OK", Color{0, 110, 200}, Color{20, 130, 225}, [this] { confirm(false); }));
        buttons.addChild(makeButton("Copy", Color{70, 70, 75}, Color{90, 90, 96}, [this] { confirm(true); }));
        buttons.addChild(makeButton("Cancel", Color{70, 70, 75}, Color{90, 90, 96},
                                    [this] { state_.closeOverlay(Overlay::TransformDialog); }));
        panel.addChild(std::move(buttons));
        panel.addChild(makeOpeningProbe(damage));
        overlay_.addChild(std::move(panel));
    }
    TransformDialog(const TransformDialog&) = delete;
    TransformDialog& operator=(const TransformDialog&) = delete;

    View& view() { return overlay_; }

private:
    bool open() const { return state_.overlays().isOpen(Overlay::TransformDialog); }

    void confirm(bool copy)
    {
        std::array<std::string, xformcmd::kFields> typed;
        for (std::size_t i = 0; i < xformcmd::kFields; ++i)
            typed[i] = fields_[i]->text;
        if (xformcmd::confirm(state_, typed, copy, reflectX_, reflectY_))
            state_.releaseFocus(); // the fields are hidden now: keys must reach the shortcuts
    }

    static Text makeText(std::function<std::string()> label, float size, Color color)
    {
        Text t;
        t.label = std::move(label);
        t.fontSize = size;
        t.color = color;
        return t;
    }

    static View buttonRow()
    {
        View r;
        r.style.direction = FlexDirection::Row;
        r.style.gap = 10;
        return r;
    }

    // A label and its number; hidden when the command has no such field.
    View makeRow(std::size_t i)
    {
        View r = buttonRow();
        r.style.alignItems = Align::Center;
        r.style.display = [this, i] { return labels_[i].empty() ? Display::None : Display::Flex; };

        View name;
        name.style.width = Size::pixel(200);
        name.style.flexShrink = 0;
        name.addChild(makeText([this, i] { return labels_[i]; }, 13, Color{170, 170, 175}));
        r.addChild(std::move(name));

        TextInput field;
        field.style.width = Size::pixel(90);
        field.style.height = Size::pixel(26);
        field.style.backgroundColor = Color{30, 30, 32, 255};
        field.fontSize = 14;
        field.textColor = Color{235, 235, 235, 255};
        field.caretColor = Color{235, 235, 235, 255};
        field.borderColor = Color{100, 100, 105, 255};
        field.onSubmit = [this](const std::string&) { confirm(false); };
        fields_[i] = field.state;
        r.addChild(std::move(field));
        return r;
    }

    View makeToggle(const std::string& label, bool& on)
    {
        View b = makeButton(label, Color{70, 70, 75}, Color{90, 90, 96}, [&on] { on = !on; });
        b.style.backgroundColor = [&on] { return on ? Color{0, 110, 200} : Color{70, 70, 75}; };
        return b;
    }

    // A 1 x 1 canvas whose damage watch runs every frame: it fills the fields
    // each time the dialog opens (as in PathDialog).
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
                const unsigned openings = state_.overlays().openings(Overlay::TransformDialog);
                if (seenOpenings_ != openings)
                {
                    seenOpenings_ = openings;
                    xformcmd::Fields f = xformcmd::fields(state_);
                    for (std::size_t i = 0; i < xformcmd::kFields; ++i)
                    {
                        labels_[i] = f.label[i];
                        fields_[i]->text = f.text[i];
                        fields_[i]->cursor = f.text[i].size();
                        fields_[i]->dirty = true;
                    }
                    fields_[0]->requestFocus = open();
                    reflectX_ = state_.transformValues.each.reflectX;
                    reflectY_ = state_.transformValues.each.reflectY;
                }
                return false;
            });
        return probe;
    }

    AppState& state_;
    std::array<std::shared_ptr<TextInputState>, xformcmd::kFields> fields_;
    std::array<std::string, xformcmd::kFields> labels_;
    bool reflectX_ = false, reflectY_ = false;
    unsigned seenOpenings_ = ~0u;
    View overlay_;
};
