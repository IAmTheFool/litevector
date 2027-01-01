#pragma once
#include <memory>
#include <string>
#include "liteui.hpp"
#include "state/layer_commands.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/button.hpp"
#include "ui/widgets/swatch.hpp"
#include "ui/widgets/toggle_button.hpp"

// The modal "Layer Options" dialog (Overlay::LayerOptions, zIndex 170) for the
// layer in state.optionsTarget: its name, selection color, Template, Print and Dim.
// The switches edit state.optionsDraft; Enter or OK applies it all as one undo
// step, Esc or Cancel does nothing.
//
// Pinned in memory: the callbacks capture `this`.
class LayerOptionsDialog
{
public:
    LayerOptionsDialog(AppState& state, DamagePoller& damage) : state_(state)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 170;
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

        Text heading;
        heading.label = std::string("Layer Options");
        heading.fontSize = 18;
        heading.color = Color{240, 240, 242};
        panel.addChild(heading);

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

        View colors = row(6);
        for (const Rgba8 color : kLayerColors)
            colors.addChild(makeSwatch(
                color, [this] { return std::optional<Rgba8>(state_.optionsDraft.color); },
                [this](Rgba8 picked) { state_.optionsDraft.color = picked; }));
        panel.addChild(std::move(colors));

        View switches = row(8);
        switches.addChild(toggle("Template", &Layer::isTemplate, "Locked, and left out of every export"));
        switches.addChild(toggle("Print", &Layer::printable, "Included in PDF export"));
        switches.addChild(toggle("Dim", &Layer::dim, "Faded on the canvas"));
        panel.addChild(std::move(switches));

        View buttons = row(10);
        buttons.addChild(makeButton("OK", Color{0, 110, 200}, Color{20, 130, 225}, [this] { confirm(); }));
        buttons.addChild(makeButton("Cancel", Color{70, 70, 75}, Color{90, 90, 96},
                                    [this] { state_.closeOverlay(Overlay::LayerOptions); }));
        panel.addChild(std::move(buttons));
        panel.addChild(makeOpeningProbe(damage));
        overlay_.addChild(std::move(panel));
    }
    LayerOptionsDialog(const LayerOptionsDialog&) = delete;
    LayerOptionsDialog& operator=(const LayerOptionsDialog&) = delete;

    View& view() { return overlay_; }

private:
    bool open() const { return state_.overlays().isOpen(Overlay::LayerOptions); }

    void confirm()
    {
        layercmd::confirmOptions(state_, field_->text);
        state_.releaseFocus(); // the field is hidden now: keys must reach the shortcuts
    }

    static View row(float gap)
    {
        View v;
        v.style.direction = FlexDirection::Row;
        v.style.gap = gap;
        return v;
    }

    View toggle(const char* label, bool Layer::* flag, const char* tip)
    {
        return makeToggleButton(
            label, [this, flag] { return state_.optionsDraft.*flag; },
            [this, flag] { state_.optionsDraft.*flag = !(state_.optionsDraft.*flag); }, tip);
    }

    // A 1 x 1 canvas whose damage watch runs every frame: it fills the name field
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
                const unsigned openings = state_.overlays().openings(Overlay::LayerOptions);
                if (seenOpenings_ != openings)
                {
                    seenOpenings_ = openings;
                    const Node* n = findNode(state_.drawing.document(), state_.optionsTarget);
                    field_->text = n ? n->info.name : std::string();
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
