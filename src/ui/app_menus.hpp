#pragma once
#include <vector>
#include "io/preferences_file.hpp"
#include "liteui.hpp"
#include "core/tools/tool_registry.hpp"
#include "state/app_state.hpp"
#include "state/edit_commands.hpp"
#include "state/guide_commands.hpp"
#include "state/path_commands.hpp"
#include "ui/file_commands.hpp"
#include "ui/widgets/menu_model.hpp"

// The menus of LiteVector: File, Edit, Object, Pathfinder, Align, View, Tool. Every command is
// here with its accelerator shown and bound (installMenuShortcuts, called from
// window_bindings.hpp).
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
// The key for a tool's letter (core knows the letter, liteui knows the key).
// Any upper-case letter works, so a new tool needs nothing here.
static_assert(static_cast<int>(Key::Z) - static_cast<int>(Key::A) == 25, "liteui's letter keys must run A to Z");

inline Key keyForLetter(char c)
{
    if (c < 'A' || c > 'Z')
        return Key::Unknown;
    return static_cast<Key>(static_cast<int>(Key::A) + (c - 'A'));
}
} // namespace app_menus_detail

// The item that chooses a tool (the Tool menu and the tool strip's flyouts):
// its name, its shortcut, and a check mark while it is the selected one.
inline MenuItem makeToolItem(AppState& state, ToolId id)
{
    KeyModifiers mods;
    mods.shift = kToolInfos[static_cast<std::size_t>(id)].shift;
    return MenuItem(toolName(id), app_menus_detail::keyForLetter(toolKey(id)), mods,
                    [&state, id] { state.selectTool(id); }, [&state] { return !state.overlays().any(); },
                    [&state, id] { return state.activeTool == id; });
}

inline std::vector<Menu> makeAppMenus(AppState& state)
{
    KeyModifiers ctrl;
    ctrl.ctrl = true;
    KeyModifiers ctrlAlt;
    ctrlAlt.ctrl = true;
    ctrlAlt.alt = true;
    KeyModifiers ctrlShift;
    ctrlShift.ctrl = true;
    ctrlShift.shift = true;

    auto noDialog = [&state] { return !state.overlays().dialogOpen(); };
    auto noOverlay = [&state] { return !state.overlays().any(); };
    // The commands on the selection: they wait for one, and for the dialogs to go.
    auto onSelection = [&state, noDialog] { return noDialog() && editcmd::hasSelection(state); };
    auto zoomBy = [&state](double factor) { state.viewport.zoomAboutCenter(state.viewport.zoom() * factor); };

    Menu file{"File", {}};
    file.items.emplace_back("New...", Key::N, ctrl,
                            [&state]
                            {
                                state.closeOverlay(Overlay::ColorPicker);
                                newCommand(state);
                            },
                            noDialog);
    file.items.emplace_back("Open...", Key::O, ctrl,
                            [&state]
                            {
                                state.closeOverlay(Overlay::ColorPicker);
                                openCommand(state);
                            },
                            noDialog);
    file.items.emplace_back("Save", Key::S, ctrl, [&state] { saveCommand(state); }, noDialog);
    file.items.emplace_back("Save As...", Key::S, ctrlShift, [&state] { saveAsCommand(state); }, noDialog);
    file.items.push_back(MenuItem::sep());
    file.items.emplace_back("Export SVG...", Key::E, ctrlShift, [&state] { exportSvgCommand(state); }, noDialog);
    file.items.emplace_back("Export PNG...", Key::E, ctrlAlt,
                            [&state]
                            {
                                state.closeOverlay(Overlay::ColorPicker);
                                state.openOverlay(Overlay::PngDialog);
                            },
                            noDialog);
    file.items.emplace_back("Export PDF...", Key::Unknown, KeyModifiers{},
                            [&state] { exportPdfCommand(state, false); }, noDialog);
    file.items.emplace_back("Export PDF, All Artboards...", Key::Unknown, KeyModifiers{},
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
    file.items.emplace_back("Exit", Key::Unknown, KeyModifiers{},
                            []
                            {
                                // Goes through the close guard: asks "Save changes?" first.
                                if (LiteUI* ui = LiteUI::current())
                                    ui->requestClose();
                            });

    Menu edit{"Edit", {}};
    edit.items.emplace_back("Undo", Key::Z, ctrl, [&state] { state.undo(); },
                            [&state, noDialog] { return noDialog() && state.drawing.canUndo(); });
    edit.items.emplace_back("Redo", Key::Y, ctrl, [&state] { state.redo(); },
                            [&state, noDialog] { return noDialog() && state.drawing.canRedo(); });
    edit.items.push_back(MenuItem::sep());
    edit.items.emplace_back("Cut", Key::X, ctrl, [&state] { editcmd::cut(state); }, onSelection);
    edit.items.emplace_back("Copy", Key::C, ctrl, [&state] { editcmd::copy(state); }, onSelection);
    edit.items.emplace_back("Copy as Image", Key::Unknown, KeyModifiers{}, [&state] { sysclip::copyAsImage(state); }, onSelection);
    edit.items.emplace_back("Paste", Key::V, ctrl, [&state] { editcmd::paste(state); },
                            [&state, noDialog] { return noDialog() && editcmd::canPaste(state); });
    edit.items.emplace_back("Paste in Place", Key::V, ctrlShift, [&state] { editcmd::pasteInPlace(state); },
                            [&state, noDialog] { return noDialog() && editcmd::canPaste(state); });
    edit.items.emplace_back("Duplicate", Key::D, ctrl, [&state] { editcmd::duplicate(state); }, onSelection);
    edit.items.emplace_back("Delete", Key::Delete, KeyModifiers{}, [&state] { editcmd::deleteSelection(state); },
                            [&state, noOverlay] { return noOverlay() && editcmd::canDelete(state); });
    edit.items.push_back(MenuItem::sep());
    edit.items.emplace_back("Select All", Key::A, ctrl, [&state] { editcmd::selectAll(state); }, noDialog);
    edit.items.emplace_back("Deselect", Key::A, ctrlShift, [&state] { editcmd::deselect(state); }, onSelection);

    Menu object{"Object", {}};
    object.items.emplace_back("Group", Key::G, ctrl, [&state] { editcmd::group(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canGroup(state); });
    object.items.emplace_back("Ungroup", Key::G, ctrlShift, [&state] { editcmd::ungroup(state); }, onSelection);
    object.items.push_back(MenuItem::sep());
    object.items.emplace_back("Bring to Front", Key::RightBracket, ctrlShift,
                              [&state] { editcmd::arrange(state, ZMove::ToFront); }, onSelection);
    object.items.emplace_back("Bring Forward", Key::RightBracket, ctrl,
                              [&state] { editcmd::arrange(state, ZMove::Forward); }, onSelection);
    object.items.emplace_back("Send Backward", Key::LeftBracket, ctrl,
                              [&state] { editcmd::arrange(state, ZMove::Backward); }, onSelection);
    object.items.emplace_back("Send to Back", Key::LeftBracket, ctrlShift,
                              [&state] { editcmd::arrange(state, ZMove::ToBack); }, onSelection);
    object.items.push_back(MenuItem::sep());
    object.items.emplace_back("Flip Horizontal", Key::Unknown, KeyModifiers{}, [&state] { editcmd::flip(state, true); }, onSelection);
    object.items.emplace_back("Flip Vertical", Key::Unknown, KeyModifiers{}, [&state] { editcmd::flip(state, false); }, onSelection);
    object.items.emplace_back("Rotate 90° Clockwise", Key::Unknown, KeyModifiers{}, [&state] { editcmd::rotate90(state, true); }, onSelection);
    object.items.emplace_back("Rotate 90° Counterclockwise", Key::Unknown, KeyModifiers{},
                              [&state] { editcmd::rotate90(state, false); }, onSelection);
    object.items.push_back(MenuItem::sep());
    object.items.emplace_back("Make Clipping Mask", Key::N7, ctrl, [&state] { editcmd::makeClip(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canGroup(state); });
    object.items.emplace_back("Release Clipping Mask", Key::N7, ctrlAlt, [&state] { editcmd::releaseClip(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canReleaseClip(state); });
    object.items.push_back(MenuItem::sep());
    object.items.emplace_back("Make Compound Path", Key::N8, ctrl, [&state] { editcmd::makeCompound(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canMakeCompound(state); });
    object.items.emplace_back("Release Compound Path", Key::N8, ctrlAlt, [&state] { editcmd::releaseCompound(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canReleaseCompound(state); });
    object.items.push_back(MenuItem::sep());
    object.items.emplace_back("Create Outlines", Key::O, ctrlShift, [&state] { editcmd::createOutlines(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canCreateOutlines(state); });
    object.items.emplace_back("Join", Key::J, ctrl, [&state] { editcmd::join(state); }, onSelection);
    object.items.emplace_back("Simplify...", Key::Unknown, KeyModifiers{},
                              [&state] { pathcmd::open(state, pathcmd::Command::Simplify); }, onSelection);
    object.items.emplace_back("Offset Path...", Key::Unknown, KeyModifiers{},
                              [&state] { pathcmd::open(state, pathcmd::Command::Offset); }, onSelection);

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
        pathfinder.items.emplace_back(c.name, Key::Unknown, KeyModifiers{}, [&state, op = c.op] { editcmd::combine(state, op); },
                                      [&state, noDialog] { return noDialog() && editcmd::canMakeCompound(state); });

    pathfinder.items.push_back(MenuItem::sep());
    pathfinder.items.emplace_back("Outline Stroke", Key::Unknown, KeyModifiers{}, [&state] { editcmd::outlineStroke(state); },
                                  [&state, noDialog] { return noDialog() && editcmd::canOutlineStroke(state); });

    Menu align{"Align", {}};
    const struct
    {
        const char* name;
        Alignment how;
    } kAligns[] = {{"Left", Alignment::Left},     {"Horizontal Center", Alignment::HCenter}, {"Right", Alignment::Right},
                   {"Top", Alignment::Top},       {"Vertical Center", Alignment::VCenter},   {"Bottom", Alignment::Bottom}};
    for (const auto& a : kAligns)
        align.items.emplace_back(a.name, Key::Unknown, KeyModifiers{}, [&state, how = a.how] { editcmd::align(state, how); },
                                 onSelection);

    Menu view{"View", {}};
    view.items.emplace_back("Zoom In", Key::Equal, ctrl, [zoomBy] { zoomBy(kButtonZoomStep); });
    view.items.emplace_back("Zoom Out", Key::Minus, ctrl, [zoomBy] { zoomBy(1.0 / kButtonZoomStep); });
    view.items.emplace_back("Actual Size (100%)", Key::N1, ctrl, [&state] { state.viewport.zoomAboutCenter(1.0f); });
    view.items.emplace_back("Fit Artboard", Key::N0, ctrl,
                            [&state] { state.showArtboard(state.activeArtboard()); });
    view.items.emplace_back("Fit All Artboards", Key::N0, ctrlAlt, [&state] { state.fitAllArtboards(); });
    view.items.push_back(MenuItem::sep());
    view.items.emplace_back("Outline", Key::Y, ctrlShift, [&state] { state.outlineMode = !state.outlineMode; },
                            noDialog, [&state] { return state.outlineMode; });
    view.items.push_back(MenuItem::sep());
    view.items.emplace_back("Show Rulers", Key::R, ctrl, [&state] { guidecmd::toggleRulers(state); }, noDialog,
                            [&state] { return state.showRulers; });
    view.items.emplace_back("Show Grid", Key::Quote, ctrl, [&state] { guidecmd::toggleGrid(state); }, noDialog,
                            [&state] { return state.showGrid; });
    view.items.emplace_back("Show Guides", Key::Semicolon, ctrl, [&state] { guidecmd::toggleGuides(state); }, noDialog,
                            [&state] { return state.showGuides; });
    view.items.emplace_back("Snap to Guides and Points", Key::Semicolon, ctrlShift, [&state] { guidecmd::toggleSnap(state); }, noDialog,
                            [&state] { return state.snapEnabled; });
    view.items.emplace_back("Clear Guides", Key::Unknown, KeyModifiers{}, [&state] { guidecmd::clearAll(state); },
                            [&state, noDialog] { return noDialog() && !state.drawing.document().guides.empty(); });

    // The blend mode of the selection, or of the shapes drawn next.
    Menu blend{"Blend", {}};
    for (int i = 0; i < kBlendModeCount; ++i)
        blend.items.emplace_back(kBlendModes[i].label, Key::Unknown, KeyModifiers{},
                                 [&state, i] { styleedit::setBlend(state, state, static_cast<BlendMode>(i)); }, noOverlay,
                                 [&state, i] { return styleedit::shownBlend(state, state) == static_cast<BlendMode>(i); });

    // One item per tool, straight from the tool table.
    Menu tool{"Tool", {}};
    for (ToolId id : kAllTools)
        tool.items.push_back(makeToolItem(state, id));

    // One item per panel, straight from the panel table, checked while it is in front.
    Menu window{"Window", {}};
    for (const PanelInfo& info : kPanelInfos)
        window.items.emplace_back(info.title, Key::Unknown, KeyModifiers{},
                                  [&state, id = info.id]
                                  {
                                      state.releaseFocus(); // a number box must not stay focused while hidden
                                      state.dock.toggle(id);
                                      ++state.dockRevision;
                                  },
                                  noOverlay, [&state, id = info.id] { return state.dock.isFront(id); });
    window.items.push_back(MenuItem::sep());
    window.items.emplace_back("Reset Panel Layout", Key::Unknown, KeyModifiers{},
                              [&state]
                              {
                                  state.releaseFocus();
                                  state.dock = DockLayout();
                                  ++state.dockRevision;
                              },
                              noOverlay);

    return {std::move(file), std::move(edit), std::move(object), std::move(pathfinder), std::move(align),
            std::move(blend), std::move(view), std::move(tool),
            std::move(window)};
}
