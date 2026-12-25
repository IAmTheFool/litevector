#pragma once
#include <functional>
#include <memory>
#include <vector>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/edit_commands.hpp"
#include "state/file_jobs.hpp"
#include "state/isolation_commands.hpp"
#include "state/style_editing.hpp"
#include "ui/widgets/menu_model.hpp"
#include "ui/widgets/menubar.hpp"

// Window-level input that no single view owns: file drops anywhere in the
// window, the close request, Escape and the keyboard shortcuts. Most shortcuts
// (New / Open / Save, Undo / Redo, zoom, the tool letters) belong to the menu
// items and are bound from there, so a key and its menu entry cannot disagree.
inline void installWindowBindings(LiteUI& ui, AppState& state, const std::vector<Menu>& menus,
                                  std::shared_ptr<MenuState> menuState)
{
    // A drop on the toolbars: same result as on the canvas, no highlight.
    ui.setFileDropHandler([&state](DropEvent& e) { openDroppedGuarded(state, e.paths); });

    // Closing the window with unsaved work asks first. forceClose() is what
    // actually closes; the guard calls it at once when nothing is unsaved.
    ui.setOnCloseRequest(
        [&ui, &state]
        {
            state.guard([&ui] { ui.forceClose(); });
            if (state.askingToSave())
                ui.requestRepaint();
        });

    // The accelerators of the menu items.
    installMenuShortcuts(ui, menus, menuState);

    // Escape closes an open menu first, then the overlay on top, then leaves the
    // group being edited from inside.
    ui.addShortcut(KeyModifiers{}, Key::Escape,
                   [&state, menuState]
                   {
                       if (!menuState->dismiss() && !state.dismissTopOverlay())
                           isocmd::leave(state);
                       state.releaseFocus(); // a text field gives up the keyboard
                   });

    // Not in a menu, and not while a popup or dialog is up (its text fields take
    // these keys): the keys that work on the selection and on the style.
    auto free = [&state] { return !state.overlays().any(); };
    auto on = [&ui, free](KeyModifiers m, Key k, std::function<void()> f)
    { ui.addShortcut(m, k, [free, f = std::move(f)] { if (free()) f(); }); };
    KeyModifiers none, shift;
    shift.shift = true;

    on(none, Key::LeftBracket, [&state] { styleedit::stepStrokeWidth(state, state, -1); });
    on(none, Key::RightBracket, [&state] { styleedit::stepStrokeWidth(state, state, +1); });
    on(none, Key::Enter, [&state] { state.finishTool(); });
    on(none, Key::Backspace, [&state] { editcmd::deleteSelection(state); });
    on(none, Key::X, [&state] { state.target = state.target == ColorTarget::Fill ? ColorTarget::Stroke : ColorTarget::Fill; });
    on(shift, Key::X, [&state] { styleedit::swapFillAndStroke(state, state); });
    on(none, Key::Slash, [&state] { styleedit::toggleTargetNone(state, state); });

    // The arrow keys nudge the selection: 1 unit, 10 with Shift.
    const struct
    {
        Key key;
        float dx, dy;
    } kArrows[] = {{Key::Left, -1, 0}, {Key::Right, 1, 0}, {Key::Up, 0, -1}, {Key::Down, 0, 1}};
    for (const auto& a : kArrows)
    {
        on(none, a.key, [&state, a] { editcmd::nudge(state, a.dx, a.dy); });
        on(shift, a.key, [&state, a] { editcmd::nudge(state, a.dx * 10.0f, a.dy * 10.0f); });
    }

    // Redo has a second key, the one many programs use.
    KeyModifiers ctrlShift;
    ctrlShift.ctrl = true;
    ctrlShift.shift = true;
    ui.addShortcut(ctrlShift, Key::Z,
                   [&state]
                   {
                       if (!state.overlays().dialogOpen())
                           state.redo();
                   });
}
