#pragma once
#include <memory>
#include <vector>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/appearance_bar.hpp"
#include "ui/panels/canvas_panel.hpp"
#include "ui/panels/color_popup.hpp"
#include "ui/panels/confirm_dialog.hpp"
#include "ui/panels/import_report_dialog.hpp"
#include "ui/panels/font_picker.hpp"
#include "ui/panels/new_document_dialog.hpp"
#include "ui/panels/path_dialog.hpp"
#include "ui/panels/png_dialog.hpp"
#include "ui/panels/recovery_dialog.hpp"
#include "ui/panels/pathfinder_panel.hpp"
#include "ui/panels/info_bar.hpp"
#include "ui/panels/layers_panel.hpp"
#include "ui/panels/rename_dialog.hpp"
#include "ui/panels/tool_options_bar.hpp"
#include "ui/panels/transform_panel.hpp"
#include "ui/panels/stroke_bar.hpp"
#include "ui/panels/stroke_style_bar.hpp"
#include "ui/panels/swatches_panel.hpp"
#include "ui/panels/tool_strip.hpp"
#include "ui/app_menus.hpp"
#include "ui/widgets/menu_model.hpp"
#include "ui/widgets/menubar.hpp"
#include "ui/widgets/topbar.hpp"

// Top-level layout and wiring only. Pinned in memory (no copy/move).
class RootView
{
public:
    RootView(AppState& state, DamagePoller& damage, Autosave& autosave)
        : menus_(makeAppMenus(state))
        , menuState_(std::make_shared<MenuState>(menus_.size()))
        , appearance_(state, damage), strokeBar_(state, damage), styleBar_(state, damage), optionsBar_(state, damage), info_(state), toolStrip_(state), canvas_(state, damage), colorPopup_(state, damage), newDialog_(state, damage), confirm_(state), transform_(state, damage), layers_(state, damage), swatches_(state, damage), pathfinder_(state, damage), rename_(state, damage), pathDialog_(state, damage), fontPicker_(state, damage), importReport_(state), pngDialog_(state, damage), recovery_(state, autosave)
    {
        root_.style.direction = FlexDirection::Column;
        root_.style.width = Size::full();
        root_.style.height = Size::full();
        // The top bar (title, menu headers, window buttons), then the four toolbars.
        // Pressing the empty drag area closes an open menu.
        root_.addChild(makeTopBar("LiteVector", makeMenuHeaders(menus_, menuState_), [st = menuState_] { st->close(); }));
        root_.addChild(appearance_.view());
        root_.addChild(strokeBar_.view());
        root_.addChild(styleBar_.view());
        root_.addChild(optionsBar_.view());

        // Under the bars: the tool strip on the left, the layers on the right, the canvas between.
        body_.style.direction = FlexDirection::Row;
        body_.style.width = Size::full();
        body_.style.flexGrow = 1;
        body_.addChild(toolStrip_.view());
        body_.addChild(canvas_.view());
        // The right-hand column: Transform, the swatches, Pathfinder, the layers.
        side_.style.direction = FlexDirection::Column;
        side_.style.width = Size::pixel(220);
        side_.style.flexShrink = 0;
        layers_.view().style.flexGrow = 1;
        side_.addChild(transform_.view());
        side_.addChild(swatches_.view());
        side_.addChild(pathfinder_.view());
        side_.addChild(layers_.view());
        body_.addChild(side_);
        root_.addChild(body_);

        // The status bar sits at the very bottom, under the body.
        root_.addChild(info_.view());

        // The menu backdrop (zIndex 90) and dropdowns (100), above the content.
        addMenuOverlay(root_, menus_, menuState_, kTopBarHeight);

        // Last child, and zIndex 100: paints and hit-tests above everything.
        root_.addChild(colorPopup_.view());
        root_.addChild(fontPicker_.view()); // zIndex 120
        root_.addChild(newDialog_.view()); // zIndex 150
        root_.addChild(rename_.view());    // zIndex 170
        root_.addChild(pathDialog_.view()); // zIndex 180
        root_.addChild(pngDialog_.view());
        root_.addChild(importReport_.view());
        root_.addChild(recovery_.view()); // zIndex 190
        root_.addChild(confirm_.view()); // above the popup (zIndex 200)
    }
    RootView(const RootView&) = delete;
    RootView& operator=(const RootView&) = delete;

    View& view() { return root_; }
    const std::vector<Menu>& menus() const { return menus_; }
    std::shared_ptr<MenuState> menuState() const { return menuState_; }

private:
    std::vector<Menu> menus_;
    std::shared_ptr<MenuState> menuState_;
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
    View side_;
    RenameDialog rename_;
    PathDialog pathDialog_;
    FontPicker fontPicker_;
    ImportReportDialog importReport_;
    PngDialog pngDialog_;
    RecoveryDialog recovery_;
    View body_;
    View root_;
};
