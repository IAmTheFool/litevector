#pragma once
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/status_text.hpp"
#include "state/style_editing.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/widgets/fill_stroke_widget.hpp"
#include "ui/widgets/swatch.hpp"
#include "ui/widgets/toggle_button.hpp"

// First toolbar: the fill/stroke widget (click to pick a color), None and Swap, the
// palette, and on the right the notice line (open/save results) or the zoom.
// A swatch sets the color of whichever square is in front.
class AppearanceBar
{
public:
    AppearanceBar(AppState& state, DamagePoller& damage) : bar_(makeBar(52))
    {
        bar_.style.gap = 6;
        bar_.addChild(makeFillStrokeWidget(state, damage));
        bar_.addChild(makeToggleButton(
            "None", [&state] { return !state.targetColor().has_value(); },
            [&state] { styleedit::toggleTargetNone(state, state); }, "No fill / no stroke (/)"));
        bar_.addChild(makeToggleButton("Swap", [] { return false; }, [&state] { styleedit::swapFillAndStroke(state, state); },
                                       "Swap fill and stroke colors (Shift+X)"));
        View gap;
        gap.style.width = Size::pixel(8);
        gap.style.flexShrink = 0;
        bar_.addChild(std::move(gap));
        for (const Rgba8& c : kPalette)
            bar_.addChild(makeSwatch(
                c, [&state] { return state.targetColor(); },
                [&state](Rgba8 picked) { styleedit::setTargetColor(state, state, picked); }));
        View spacer;
        spacer.style.flexGrow = 1;
        bar_.addChild(std::move(spacer));
        // The readout doubles as the notice line (open/save results).
        Text status;
        status.label = std::function<std::string()>(
            [&state]
            {
                std::string n = state.notice.current();
                if (!n.empty())
                    return n;
                return zoomText(state.viewport);
            });
        status.fontSize = 14;
        status.color = Color{200, 200, 200};
        bar_.addChild(status);
    }
    AppearanceBar(const AppearanceBar&) = delete;
    AppearanceBar& operator=(const AppearanceBar&) = delete;

    View& view() { return bar_; }

private:
    View bar_;
};
