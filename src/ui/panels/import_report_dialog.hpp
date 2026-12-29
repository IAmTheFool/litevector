#pragma once
// What an import left out or approximated, one kind per line, as a modal dialog
// (Overlay::ImportReport). OK or Esc closes it; the drawing is already open.

#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/widgets/button.hpp"

// Pinned in memory (no copy/move).
class ImportReportDialog
{
public:
    explicit ImportReportDialog(AppState& state)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 190; // under "Save changes?"
        overlay_.style.display = [&state]
        { return state.overlays().isOpen(Overlay::ImportReport) ? Display::Flex : Display::None; };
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
        heading.label = std::string("Skipped or approximated");
        heading.fontSize = 18;
        heading.color = Color{240, 240, 242};
        panel.addChild(heading);

        Text list;
        list.label = std::function<std::string()>([&state] { return state.importReport; });
        list.fontSize = 14;
        list.color = Color{200, 200, 205};
        panel.addChild(list);

        View row;
        row.style.direction = FlexDirection::Row;
        row.addChild(makeButton("OK", Color{0, 110, 200}, Color{20, 130, 225},
                                [&state] { state.closeOverlay(Overlay::ImportReport); }));
        panel.addChild(std::move(row));
        overlay_.addChild(std::move(panel));
    }
    ImportReportDialog(const ImportReportDialog&) = delete;
    ImportReportDialog& operator=(const ImportReportDialog&) = delete;

    View& view() { return overlay_; }

private:
    View overlay_;
};
