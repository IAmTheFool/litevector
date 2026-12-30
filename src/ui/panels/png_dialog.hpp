#pragma once
// The modal dialog of File > Export PNG (Overlay::PngDialog): the scale, with
// the size it gives, and whether the page is left transparent. Export asks where
// to write; Cancel or Esc closes.

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include "liteui.hpp"
#include "state/png_export.hpp"
#include "ui/damage_poller.hpp"
#include "ui/png_writer.hpp"
#include "ui/widgets/button.hpp"
#include "ui/widgets/toggle_button.hpp"

// Pinned in memory (no copy/move).
class PngDialog
{
public:
    PngDialog(AppState& state, DamagePoller& damage) : state_(state)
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
        panel.style.width = Size::pixel(380);
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;
        panel.addChild(makeText([] { return std::string("Export PNG"); }, 18, Color{240, 240, 242}));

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

        View presets = makeRow();
        for (const char* preset : {"1x", "2x", "3x", "4x"})
            presets.addChild(makeToggleButton(
                preset, [this, preset] { return pngexport::parseScale(field_->text) == pngexport::parseScale(preset); },
                [this, preset] { setField(preset); }));
        presets.addChild(makeToggleButton(
            "Transparent", [this] { return state_.pngTransparent; },
            [this] { state_.pngTransparent = !state_.pngTransparent; }));
        View which = makeRow();
        which.addChild(makeToggleButton(
            "All artboards", [this] { return state_.pngAllArtboards; },
            [this] { state_.pngAllArtboards = !state_.pngAllArtboards; }));

        panel.addChild(std::move(field));
        panel.addChild(std::move(presets));
        panel.addChild(std::move(which));
        panel.addChild(makeText([this] { return pngexport::sizeText(state_.drawing.document(), field_->text, state_.activeArtboard(),
                                                                state_.pngAllArtboards); }, 13,
                                Color{170, 170, 175}));

        View buttons = makeRow();
        buttons.addChild(makeButton("Export...", Color{0, 110, 200}, Color{20, 130, 225}, [this] { confirm(); }));
        buttons.addChild(makeButton("Cancel", Color{70, 70, 75}, Color{90, 90, 96},
                                    [this] { state_.closeOverlay(Overlay::PngDialog); }));
        panel.addChild(std::move(buttons));
        panel.addChild(makeOpeningProbe(damage));
        overlay_.addChild(std::move(panel));
    }
    PngDialog(const PngDialog&) = delete;
    PngDialog& operator=(const PngDialog&) = delete;

    View& view() { return overlay_; }

private:
    bool open() const { return state_.overlays().isOpen(Overlay::PngDialog); }

    void setField(const std::string& text)
    {
        field_->text = text;
        field_->cursor = field_->text.size();
        field_->dirty = true;
    }

    // Does nothing while the scale is wrong: the line under the field says why.
    void confirm()
    {
        const std::optional<double> scale = pngexport::parseScale(field_->text);
        if (!scale || !pngexport::fits(state_.drawing.document(), *scale, state_.activeArtboard(),
                                       state_.pngAllArtboards))
            return;
        state_.pngScale = field_->text;
        state_.closeOverlay(Overlay::PngDialog);
        state_.releaseFocus(); // the field is hidden now: keys must reach the shortcuts
        const auto path =
            saveFilePicker("Export PNG", pngName(state_.title), {{"PNG image", "*.png"}}, "png");
        if (!path)
            return;
        const raster::Options options{*scale, state_.pngTransparent, state_.activeArtboard()};
        if (state_.pngAllArtboards)
            exportAllPngAsync(state_, *path, options, writePng);
        else
            exportPngAsync(state_, *path, options, writePng);
    }

    static View makeRow()
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 10;
        return row;
    }
    static Text makeText(std::function<std::string()> label, float size, Color color)
    {
        Text t;
        t.label = std::move(label);
        t.fontSize = size;
        t.color = color;
        return t;
    }

    // An invisible canvas that notices each opening and fills the field then.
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
                const unsigned openings = state_.overlays().openings(Overlay::PngDialog);
                if (seenOpenings_ != openings)
                {
                    seenOpenings_ = openings;
                    setField(state_.pngScale);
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
