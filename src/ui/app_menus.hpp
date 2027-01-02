#pragma once
#include <vector>
#include "io/preferences_file.hpp"
#include "liteui.hpp"
#include "core/input/commands.hpp"
#include "core/tools/tool_registry.hpp"
#include "state/app_state.hpp"
#include "state/edit_commands.hpp"
#include "ui/align_menu.hpp"
#include "ui/select_menu.hpp"
#include "ui/transform_menu.hpp"
#include "state/guide_commands.hpp"
#include "state/path_commands.hpp"
#include "state/shortcut_editing.hpp"
#include "ui/file_commands.hpp"
#include "ui/widgets/menu_model.hpp"

// The menus of LiteVector: File, Edit, Select (select_menu.hpp), Object, Pathfinder, Align, View, Tool. Every command is
// here with its command name, whose key (core/input/commands.hpp) is shown, and
// bound by installShortcuts (window_bindings.hpp).
//
// An item's `enabled` decides both the grey look and whether its key works:
//   file commands   wait while a dialog is up (the New dialog, "Save changes?")
//   undo / redo     wait while a dialog is up, and when there is nothing to undo
//   tools, Delete   wait while any popup or dialog is up: the hex field types
//                   letters
//   object commands wait until they have something to work on (a selection)
// The state is captured by reference: AppState outlives the menus.

namespace app_menus_detail
{
// Shows the command's key, whatever it is at the moment.
inline void showKey(AppState& state, MenuItem& it)
{
    if (!it.command.empty())
        it.shortcut = [&state, id = it.command] { return state.keys.chordFor(id).text(); };
}
} // namespace app_menus_detail

// The item that chooses a tool (the Tool menu and the tool strip's flyouts):
// its name, its shortcut, and a check mark while it is the selected one.
inline MenuItem makeToolItem(AppState& state, ToolId id)
{
    MenuItem item(toolName(id), commands::toolCommand(id), [&state, id] { state.selectTool(id); },
                  [&state] { return !state.overlays().any(); }, [&state, id] { return state.activeTool == id; });
    app_menus_detail::showKey(state, item);
    return item;
}

inline std::vector<Menu> makeAppMenus(AppState& state)
{
    auto noDialog = [&state] { return !state.overlays().dialogOpen(); };
    auto noOverlay = [&state] { return !state.overlays().any(); };
    // The commands on the selection: they wait for one, and for the dialogs to go.
    auto onSelection = [&state, noDialog] { return noDialog() && editcmd::hasSelection(state); };
    auto zoomBy = [&state](double factor) { state.viewport.zoomAboutCenter(state.viewport.zoom() * factor); };

    Menu file{"File", {}};
    file.items.emplace_back("New...", "file.new",
                            [&state]
                            {
                                state.closeOverlay(Overlay::ColorPicker);
                                newCommand(state);
                            },
                            noDialog);
    file.items.emplace_back("Open...", "file.open",
                            [&state]
                            {
                                state.closeOverlay(Overlay::ColorPicker);
                                openCommand(state);
                            },
                            noDialog);
    file.items.emplace_back("Save", "file.save", [&state] { saveCommand(state); }, noDialog);
    file.items.emplace_back("Save As...", "file.save_as", [&state] { saveAsCommand(state); }, noDialog);
    file.items.push_back(MenuItem::sep());
    file.items.emplace_back("Export SVG...", "file.export_svg", [&state] { exportSvgCommand(state); }, noDialog);
    file.items.emplace_back("Export PNG...", "file.export_png",
                            [&state]
                            {
                                state.closeOverlay(Overlay::ColorPicker);
                                state.openOverlay(Overlay::PngDialog);
                            },
                            noDialog);
    file.items.emplace_back("Export PDF...", "file.export_pdf",
                            [&state] { exportPdfCommand(state, false); }, noDialog);
    file.items.emplace_back("Export PDF, All Artboards...", "file.export_pdf_all",
                            [&state] { exportPdfCommand(state, true); },
                            [&state, noDialog] { return noDialog() && state.drawing.document().artboards.size() > 1; });
    // Recent files: one hidden row per slot, shown as the list fills.
    MenuItem line = MenuItem::sep();
    line.visible = [&state] { return !state.recentFiles.empty(); };
    file.items.push_back(std::move(line));
    for (std::size_t n = 0; n < Preferences::kMaxRecent; ++n)
    {
        MenuItem item;
        item.visible = [&state, n] { return n < state.recentFiles.size(); };
        item.text = [&state, n] { return n < state.recentFiles.size() ? baseName(state.recentFiles[n]) : std::string(); };
        item.enabled = noDialog;
        item.action = [&state, n]
        {
            if (n < state.recentFiles.size())
                state.guard([&state, path = state.recentFiles[n]] { openFileAsync(state, path); });
        };
        file.items.push_back(std::move(item));
    }

    file.items.push_back(MenuItem::sep());
    file.items.emplace_back("Exit", "file.exit",
                            []
                            {
                                // Goes through the close guard: asks "Save changes?" first.
                                if (LiteUI* ui = LiteUI::current())
                                    ui->requestClose();
                            });

    Menu edit{"Edit", {}};
    edit.items.emplace_back("Undo", "edit.undo", [&state] { state.undo(); },
                            [&state, noDialog] { return noDialog() && state.drawing.canUndo(); });
    edit.items.emplace_back("Redo", "edit.redo", [&state] { state.redo(); },
                            [&state, noDialog] { return noDialog() && state.drawing.canRedo(); });
    edit.items.push_back(MenuItem::sep());
    edit.items.emplace_back("Cut", "edit.cut", [&state] { editcmd::cut(state); }, onSelection);
    edit.items.emplace_back("Copy", "edit.copy", [&state] { editcmd::copy(state); }, onSelection);
    edit.items.emplace_back("Copy as Image", "edit.copy_as_image", [&state] { sysclip::copyAsImage(state); }, onSelection);
    edit.items.emplace_back("Paste", "edit.paste", [&state] { editcmd::paste(state); },
                            [&state, noDialog] { return noDialog() && editcmd::canPaste(state); });
    edit.items.emplace_back("Paste in Place", "edit.paste_in_place", [&state] { editcmd::pasteInPlace(state); },
                            [&state, noDialog] { return noDialog() && editcmd::canPaste(state); });
    const auto pasteItem = [&](const char* label, const char* id, void (*run)(AppState&))
    {
        edit.items.emplace_back(label, id, [&state, run] { run(state); },
                                [&state, noDialog] { return noDialog() && !state.clipboard.empty(); });
    };
    pasteItem("Paste in Front", "edit.paste_in_front", editcmd::pasteInFront);
    pasteItem("Paste in Back", "edit.paste_in_back", editcmd::pasteInBack);
    pasteItem("Paste on All Artboards", "edit.paste_on_all_artboards", editcmd::pasteOnAllArtboards);
    edit.items.emplace_back("Duplicate", "edit.duplicate", [&state] { editcmd::duplicate(state); }, onSelection);
    edit.items.emplace_back("Delete", "edit.delete", [&state] { editcmd::deleteSelection(state); },
                            [&state, noOverlay] { return noOverlay() && editcmd::canDelete(state); });
    edit.items.push_back(MenuItem::sep());
    edit.items.emplace_back("Preferences...", "edit.preferences",
                            [&state]
                            {
                                state.releaseFocus();
                                state.closeOverlay(Overlay::ColorPicker);
                                state.openOverlay(Overlay::Preferences);
                            },
                            noDialog);
    edit.items.emplace_back("Keyboard Shortcuts...", "edit.shortcuts",
                            [&state]
                            {
                                state.releaseFocus();
                                state.closeOverlay(Overlay::ColorPicker);
                                shortcutcmd::open(state);
                            },
                            noDialog);

    Menu object{"Object", {}};
    object.items.emplace_back("Group", "object.group", [&state] { editcmd::group(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canGroup(state); });
    object.items.emplace_back("Ungroup", "object.ungroup", [&state] { editcmd::ungroup(state); }, onSelection);
    object.items.push_back(MenuItem::sep());
    object.items.emplace_back("Bring to Front", "object.bring_to_front",
                              [&state] { editcmd::arrange(state, ZMove::ToFront); }, onSelection);
    object.items.emplace_back("Bring Forward", "object.bring_forward",
                              [&state] { editcmd::arrange(state, ZMove::Forward); }, onSelection);
    object.items.emplace_back("Send Backward", "object.send_backward",
                              [&state] { editcmd::arrange(state, ZMove::Backward); }, onSelection);
    object.items.emplace_back("Send to Back", "object.send_to_back",
                              [&state] { editcmd::arrange(state, ZMove::ToBack); }, onSelection);
    object.items.push_back(MenuItem::sep());
    object.items.emplace_back("Flip Horizontal", "object.flip_horizontal", [&state] { editcmd::flip(state, true); }, onSelection);
    object.items.emplace_back("Flip Vertical", "object.flip_vertical", [&state] { editcmd::flip(state, false); }, onSelection);
    object.items.emplace_back("Rotate 90° Clockwise", "object.rotate_cw", [&state] { editcmd::rotate90(state, true); }, onSelection);
    object.items.emplace_back("Rotate 90° Counterclockwise", "object.rotate_ccw",
                              [&state] { editcmd::rotate90(state, false); }, onSelection);
    object.items.push_back(MenuItem::sep());
    object.items.emplace_back("Make Clipping Mask", "object.make_clip", [&state] { editcmd::makeClip(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canGroup(state); });
    object.items.emplace_back("Release Clipping Mask", "object.release_clip", [&state] { editcmd::releaseClip(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canReleaseClip(state); });
    object.items.push_back(MenuItem::sep());
    object.items.emplace_back("Make Compound Path", "object.make_compound", [&state] { editcmd::makeCompound(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canMakeCompound(state); });
    object.items.emplace_back("Release Compound Path", "object.release_compound", [&state] { editcmd::releaseCompound(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canReleaseCompound(state); });
    object.items.push_back(MenuItem::sep());
    object.items.emplace_back("Create Outlines", "object.create_outlines", [&state] { editcmd::createOutlines(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canCreateOutlines(state); });
    object.items.emplace_back("Join", "object.join", [&state] { editcmd::join(state); }, onSelection);
    object.items.emplace_back("Simplify...", "object.simplify",
                              [&state] { pathcmd::open(state, pathcmd::Command::Simplify); }, onSelection);
    object.items.emplace_back("Offset Path...", "object.offset_path",
                              [&state] { pathcmd::open(state, pathcmd::Command::Offset); }, onSelection);
    object.items.emplace_back("Average Horizontally", "object.average_horizontal",
                              [&state] { selops::average(state.drawing, state.selection, selops::AverageAxis::Horizontal); }, onSelection);
    object.items.emplace_back("Average Vertically", "object.average_vertical",
                              [&state] { selops::average(state.drawing, state.selection, selops::AverageAxis::Vertical); }, onSelection);
    object.items.emplace_back("Average Both", "object.average_both",
                              [&state] { selops::average(state.drawing, state.selection, selops::AverageAxis::Both); }, onSelection);
    object.items.emplace_back("Divide Objects Below", "object.divide_below",
                              [&state] { selops::divideBelow(state.drawing, state.selection); }, onSelection);
    object.items.emplace_back("Split Into Grid...", "object.split_grid",
                              [&state] { pathcmd::open(state, pathcmd::Command::Grid); }, onSelection);
    object.items.emplace_back("Clean Up", "object.clean_up", [&state] { pathcmd::cleanUp(state); }, [noDialog] { return noDialog(); });

    Menu pathfinder{"Pathfinder", {}};
    const struct
    {
        const char* name;
        BooleanOp op;
    } kCombines[] = {{"Unite", BooleanOp::Unite},
                     {"Subtract", BooleanOp::Subtract},
                     {"Intersect", BooleanOp::Intersect},
                     {"Exclude", BooleanOp::Exclude}};
    for (const auto& c : kCombines)
        pathfinder.items.emplace_back(c.name, "pathfinder." + commands::slug(c.name), [&state, op = c.op] { editcmd::combine(state, op); },
                                      [&state, noDialog] { return noDialog() && editcmd::canMakeCompound(state); });

    pathfinder.items.push_back(MenuItem::sep());
    pathfinder.items.emplace_back("Outline Stroke", "pathfinder.outline_stroke", [&state] { editcmd::outlineStroke(state); },
                                  [&state, noDialog] { return noDialog() && editcmd::canOutlineStroke(state); });

    Menu align{"Align", {}};
    const struct
    {
        const char* name;
        Alignment how;
    } kAligns[] = {{"Left", Alignment::Left},     {"Horizontal Center", Alignment::HCenter}, {"Right", Alignment::Right},
                   {"Top", Alignment::Top},       {"Vertical Center", Alignment::VCenter},   {"Bottom", Alignment::Bottom}};
    for (const auto& a : kAligns)
        align.items.emplace_back(a.name, "align." + commands::slug(a.name), [&state, how = a.how] { editcmd::align(state, how); },
                                 [&state, noDialog] { return noDialog() && aligncmd::canAlign(state); });
    app_menus_detail::addDistribute(align, state, noDialog);

    Menu view{"View", {}};
    view.items.emplace_back("Zoom In", "view.zoom_in", [zoomBy] { zoomBy(kButtonZoomStep); });
    view.items.emplace_back("Zoom Out", "view.zoom_out", [zoomBy] { zoomBy(1.0 / kButtonZoomStep); });
    view.items.emplace_back("Actual Size (100%)", "view.actual_size", [&state] { state.viewport.zoomAboutCenter(1.0f); });
    view.items.emplace_back("Fit Artboard", "view.fit_artboard",
                            [&state] { state.showArtboard(state.activeArtboard()); });
    view.items.emplace_back("Fit All Artboards", "view.fit_all", [&state] { state.fitAllArtboards(); });
    view.items.push_back(MenuItem::sep());
    view.items.emplace_back("Outline", "view.outline", [&state] { state.outlineMode = !state.outlineMode; },
                            noDialog, [&state] { return state.outlineMode; });
    view.items.push_back(MenuItem::sep());
    view.items.emplace_back("Show Rulers", "view.rulers", [&state] { guidecmd::toggleRulers(state); }, noDialog,
                            [&state] { return state.showRulers; });
    view.items.emplace_back("Show Grid", "view.grid", [&state] { guidecmd::toggleGrid(state); }, noDialog,
                            [&state] { return state.showGrid; });
    view.items.emplace_back("Show Guides", "view.guides", [&state] { guidecmd::toggleGuides(state); }, noDialog,
                            [&state] { return state.showGuides; });
    view.items.emplace_back("Snap to Guides and Points", "view.snap", [&state] { guidecmd::toggleSnap(state); }, noDialog,
                            [&state] { return state.snapEnabled; });
    view.items.emplace_back("Clear Guides", "view.clear_guides", [&state] { guidecmd::clearAll(state); },
                            [&state, noDialog] { return noDialog() && !state.drawing.document().guides.empty(); });

    // The blend mode of the selection, or of the shapes drawn next.
    Menu blend{"Blend", {}};
    for (int i = 0; i < kBlendModeCount; ++i)
        blend.items.emplace_back(kBlendModes[i].label, "blend." + commands::slug(kBlendModes[i].label),
                                 [&state, i] { styleedit::setBlend(state, state, static_cast<BlendMode>(i)); }, noOverlay,
                                 [&state, i] { return styleedit::shownBlend(state, state) == static_cast<BlendMode>(i); });

    // One item per tool, straight from the tool table.
    Menu tool{"Tool", {}};
    for (ToolId id : kAllTools)
        tool.items.push_back(makeToolItem(state, id));

    // One item per panel, straight from the panel table, checked while it is in front.
    Menu window{"Window", {}};
    for (const PanelInfo& info : kPanelInfos)
        window.items.emplace_back(info.title, "window." + std::string(info.key),
                                  [&state, id = info.id]
                                  {
                                      state.releaseFocus(); // a number box must not stay focused while hidden
                                      state.dock.toggle(id);
                                      ++state.dockRevision;
                                  },
                                  noOverlay, [&state, id = info.id] { return state.dock.isFront(id); });
    window.items.push_back(MenuItem::sep());
    window.items.emplace_back("Reset Panel Layout", "window.reset_panels",
                              [&state]
                              {
                                  state.releaseFocus();
                                  state.dock = DockLayout();
                                  ++state.dockRevision;
                              },
                              noOverlay);

    std::vector<Menu> menus{std::move(file), std::move(edit), makeSelectMenu(state), std::move(object), app_menus_detail::makeTransformMenu(state, noDialog), std::move(pathfinder), std::move(align),
            std::move(blend), std::move(view), std::move(tool),
            std::move(window)};
    for (Menu& m : menus)
        for (MenuItem& it : m.items)
            app_menus_detail::showKey(state, it);
    return menus;
}
