#pragma once
#include <memory>
#include <vector>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/panels/align_panel.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/appearance_bar.hpp"
#include "ui/panels/canvas_panel.hpp"
#include "ui/panels/color_popup.hpp"
#include "ui/panels/confirm_dialog.hpp"
#include "ui/panels/dock_view.hpp"
#include "ui/panels/import_report_dialog.hpp"
#include "ui/panels/font_picker.hpp"
#include "ui/panels/new_document_dialog.hpp"
#include "ui/panels/path_dialog.hpp"
#include "ui/panels/transform_dialog.hpp"
#include "ui/panels/png_dialog.hpp"
#include "ui/panels/preferences_dialog.hpp"
#include "ui/panels/shortcuts_dialog.hpp"
#include "ui/panels/recovery_dialog.hpp"
#include "ui/panels/pathfinder_panel.hpp"
#include "ui/panels/info_bar.hpp"
#include "ui/panels/layers_panel.hpp"
#include "ui/panels/layer_options_dialog.hpp"
#include "ui/panels/rename_dialog.hpp"
#include "ui/panels/tool_options_bar.hpp"
#include "ui/panels/transform_panel.hpp"
#include "ui/panels/stroke_bar.hpp"
#include "ui/panels/stroke_style_bar.hpp"
#include "ui/panels/swatches_panel.hpp"
#include "ui/panels/tool_strip.hpp"
#include "ui/app_menus.hpp"
#include "ui/popup_menus.hpp"
#include "ui/tool_cursors.hpp"
#include "ui/widgets/menu_model.hpp"
#include "ui/widgets/menubar.hpp"
#include "ui/widgets/topbar.hpp"

// Top-level layout and wiring only. Pinned in memory (no copy/move).
class RootView
{
public:
    RootView(AppState& state, DamagePoller& damage, Autosave& autosave)
        : menus_(makeAppMenus(state))
        , popups_(state, menus_)
        , appearance_(state, damage), strokeBar_(state, damage), styleBar_(state, damage), optionsBar_(state, damage), info_(state), toolStrip_(state, popups_), canvas_(state, damage), colorPopup_(state, damage), newDialog_(state, damage), confirm_(state), transform_(state, damage), layers_(state, damage), swatches_(state, damage), pathfinder_(state, damage), align_(state, damage), dock_(state, damage, {&transform_.view(), &swatches_.view(), &pathfinder_.view(), &layers_.view(), &align_.view()}), rename_(state, damage), layerOptions_(state, damage), pathDialog_(state, damage), transformDialog_(state, damage), fontPicker_(state, damage), importReport_(state), pngDialog_(state, damage), recovery_(state, autosave), preferences_(state, damage), shortcuts_(state)
    {
        root_.style.direction = FlexDirection::Column;
        root_.style.width = Size::full();
        root_.style.height = Size::full();
        // The top bar (title, menu headers, window buttons), then the four toolbars.
        // Pressing the empty drag area closes an open menu.
        root_.addChild(makeTopBar("LiteVector", makeMenuHeaders(menus_, popups_.menuState()), [st = popups_.menuState()] { st->close(); }));
        root_.addChild(appearance_.view());
        root_.addChild(strokeBar_.view());
        root_.addChild(styleBar_.view());
        root_.addChild(optionsBar_.view());

        canvas_.setContextMenu([this](float x, float y) { popups_.openContext(x, y); });
        root_.onLayout = [this](float, float, float w, float h) { popups_.setWindowSize(w, h); };

        // Under the bars: the tool strip on the left, the canvas, then the dock's column.
        // The panels themselves are placed by the dock (ui/panels/dock_view.hpp).
        body_.style.direction = FlexDirection::Row;
        body_.style.width = Size::full();
        body_.style.flexGrow = 1;
        body_.addChild(toolStrip_.view());
        body_.addChild(canvas_.view());
        body_.addChild(dock_.view());
        root_.addChild(body_);

        // The status bar sits at the very bottom, under the body.
        root_.addChild(info_.view());

        // The menu backdrop (zIndex 90) and dropdowns (100), above the content.
        addMenuOverlay(root_, popups_.all(), popups_.menuState(), kTopBarHeight);

        // Last child, and zIndex 100: paints and hit-tests above everything.
        root_.addChild(colorPopup_.view());
        root_.addChild(fontPicker_.view()); // zIndex 120
        root_.addChild(newDialog_.view()); // zIndex 150
        root_.addChild(rename_.view());    // zIndex 170
        root_.addChild(layerOptions_.view()); // zIndex 170
        root_.addChild(pathDialog_.view()); // zIndex 180
        root_.addChild(transformDialog_.view()); // zIndex 180
        root_.addChild(pngDialog_.view());
        root_.addChild(preferences_.view());
        root_.addChild(shortcuts_.view());
        root_.addChild(importReport_.view());
        root_.addChild(recovery_.view()); // zIndex 190
        root_.addChild(confirm_.view()); // above the popup (zIndex 200)
    }
    RootView(const RootView&) = delete;
    RootView& operator=(const RootView&) = delete;

    View& view() { return root_; }
    const std::vector<Menu>& menus() const { return menus_; }
    std::shared_ptr<MenuState> menuState() const { return popups_.menuState(); }
    void setCursors(const ToolCursors& cursors) { canvas_.setCursors(cursors); }

private:
    std::vector<Menu> menus_;
    PopupMenus popups_; // before the strip, which opens them
    AppearanceBar appearance_;
    StrokeBar strokeBar_;
    StrokeStyleBar styleBar_;
    ToolOptionsBar optionsBar_;
    InfoBar info_;
    ToolStrip toolStrip_;
    CanvasPanel canvas_;
    ColorPopup colorPopup_;
    NewDocumentDialog newDialog_;
    ConfirmDialog confirm_;
    TransformPanel transform_;
    LayersPanel layers_;
    SwatchesPanel swatches_;
    PathfinderPanel pathfinder_;
    AlignPanel align_;
    DockView dock_; // after the panels: its constructor copies their views
    RenameDialog rename_;
    LayerOptionsDialog layerOptions_;
    PathDialog pathDialog_;
    TransformDialog transformDialog_;
    FontPicker fontPicker_;
    ImportReportDialog importReport_;
    PngDialog pngDialog_;
    RecoveryDialog recovery_;
    PreferencesDialog preferences_;
    ShortcutsDialog shortcuts_;
    View body_;
    View root_;
};
