#pragma once
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/autosave.hpp"
#include "ui/widgets/button.hpp"

// Asked at start when a crash left unsaved work: Recover opens it, Discard
// throws it away, Later (also Esc) keeps it for the next start.
class RecoveryDialog
{
public:
    RecoveryDialog(AppState& state, Autosave& autosave)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 190;
        overlay_.style.display = [&state] { return state.overlays().isOpen(Overlay::Recovery) ? Display::Flex : Display::None; };
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 14;
        panel.style.width = Size::pixel(380);
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;
        panel.style.borderWidth = 1.0f;
        panel.style.borderColor = Color{100, 100, 105, 255};

        Text heading;
        heading.label = std::string("Recover unsaved work?");
        heading.fontSize = 18;
        heading.color = Color{240, 240, 242};
        panel.addChild(heading);

        Text message;
        message.label = std::function<std::string()>(
            [&autosave] { return autosave.leftBehindName() + " was not saved."; });
        message.fontSize = 14;
        message.color = Color{200, 200, 205};
        panel.addChild(message);

        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 10;
        const Color blue{0, 110, 200}, blueHover{20, 130, 225};
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};
        row.addChild(makeButton("Recover", blue, blueHover, [&state, &autosave]
        {
            autosave.recover(state);
            state.closeOverlay(Overlay::Recovery);
        }));
        row.addChild(makeButton("Discard", grey, greyHover, [&state, &autosave]
        {
            autosave.discardLeftBehind();
            if (!autosave.hasLeftBehind())
                state.closeOverlay(Overlay::Recovery);
        }));
        row.addChild(makeButton("Later", grey, greyHover, [&state] { state.closeOverlay(Overlay::Recovery); }));
        panel.addChild(std::move(row));
        overlay_.addChild(std::move(panel));
    }
    RecoveryDialog(const RecoveryDialog&) = delete;
    RecoveryDialog& operator=(const RecoveryDialog&) = delete;

    View& view() { return overlay_; }

private:
    View overlay_;
};
