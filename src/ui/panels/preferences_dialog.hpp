#pragma once
// The modal dialog of Edit > Preferences (Overlay::Preferences): the unit
// lengths are shown in, the arrow-key distance, the grid spacing and whether
// scaling also scales strokes. Changes apply at once (and are saved between
// runs); Close or Esc closes.
//
// Pinned in memory: the callbacks capture `this`.

#include <functional>
#include <string>
#include <utility>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/button.hpp"
#include "ui/widgets/number_field.hpp"
#include "ui/widgets/toggle_button.hpp"

class PreferencesDialog
{
public:
    PreferencesDialog(AppState& state, DamagePoller& damage) : state_(state)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 180;
        overlay_.style.display = [this] { return state_.overlays().isOpen(Overlay::Preferences) ? Display::Flex : Display::None; };
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); }; // modal
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 14;
        panel.style.width = Size::pixel(460);
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;
        panel.addChild(makeText("Preferences", 18, Color{240, 240, 242}));

        View unitRow = makeRow();
        unitRow.addChild(makeLabel("Units"));
        for (std::size_t i = 0; i < units::kUnits.size(); ++i)
        {
            const auto unit = static_cast<LengthUnit>(i);
            unitRow.addChild(makeToggleButton(
                units::name(unit), [this, unit] { return state_.units == unit; }, [this, unit] { state_.setUnits(unit); }));
        }
        panel.addChild(std::move(unitRow));

        panel.addChild(makeLengthRow(
            damage, "Arrow keys move", {UiState::kMinNudge, UiState::kMaxNudge, 1, "px"}, [this] { return state_.nudgeDistance; },
            [this](double v) { state_.nudgeDistance = v; }));
        panel.addChild(makeLengthRow(
            damage, "Grid spacing", {UiState::kMinGridSpacing, UiState::kMaxGridSpacing, 1, "px"}, [this] { return state_.gridSpacing; },
            [this](double v) { state_.setGridSpacing(v); }));

        View strokes = makeRow();
        strokes.addChild(makeToggleButton(
            "Scale strokes with objects", [this] { return state_.scaleStrokes; },
            [this] { state_.scaleStrokes = !state_.scaleStrokes; }));
        panel.addChild(std::move(strokes));

        View bounds = makeRow();
        bounds.addChild(makeToggleButton(
            "Use preview bounds", [this] { return state_.previewBounds; },
            [this]
            {
                state_.previewBounds = !state_.previewBounds;
                ++state_.transformRevision; // the fields show other numbers now
            }));
        panel.addChild(std::move(bounds));

        View buttons = makeRow();
        buttons.addChild(makeButton("Close", Color{0, 110, 200}, Color{20, 130, 225}, [this]
                                    {
                                        state_.releaseFocus(); // a box still being typed in applies first
                                        state_.closeOverlay(Overlay::Preferences);
                                    }));
        panel.addChild(std::move(buttons));
        overlay_.addChild(std::move(panel));
    }
    PreferencesDialog(const PreferencesDialog&) = delete;
    PreferencesDialog& operator=(const PreferencesDialog&) = delete;

    View& view() { return overlay_; }

private:
    static View makeRow()
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.alignItems = Align::Center;
        row.style.gap = 8;
        return row;
    }
    static Text makeText(const std::string& s, float size, Color color)
    {
        Text t;
        t.label = s;
        t.fontSize = size;
        t.color = color;
        return t;
    }
    static View makeLabel(const std::string& s)
    {
        View box;
        box.style.width = Size::pixel(116);
        box.style.flexShrink = 0;
        box.addChild(makeText(s, 14, Color{200, 200, 205}));
        return box;
    }
    View makeLengthRow(DamagePoller& damage, const std::string& label, NumberSpec spec, std::function<double()> get,
                       std::function<void(double)> set)
    {
        View row = makeRow();
        row.addChild(makeLabel(label));
        row.addChild(makeNumberField(damage, 90, ring_, std::move(spec),
                                     {.get = std::move(get),
                                      .set = std::move(set),
                                      .release = [this] { state_.releaseFocus(); },
                                      .shown = [this] { return state_.overlays().isOpen(Overlay::Preferences); },
                                      // repaint each time the dialog comes back
                                      .stale =
                                          [this, seen = 0u]() mutable
                                      {
                                          const unsigned now = state_.overlays().openings(Overlay::Preferences);
                                          return std::exchange(seen, now) != now;
                                      },
                                      .units = [this] { return state_.units; }}));
        return row;
    }

    AppState& state_;
    NumberRing ring_ = makeNumberRing();
    View overlay_;
};
