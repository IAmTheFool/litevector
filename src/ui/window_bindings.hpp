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
#include "ui/key_names.hpp"

// The window's keys, from the key map (core/input/key_map.hpp). Called again when
// the map changes. Menu commands run their menu item, so a key and its entry
// cannot disagree. Escape, Enter, Backspace and the arrows are fixed.
inline void installShortcuts(LiteUI& ui, AppState& state, const std::vector<Menu>& menus, std::shared_ptr<MenuState> menuState)
{
    ui.clearShortcuts();

    // Escape cancels a drag of Layers rows first, else closes an open menu, then
    // the overlay on top, then leaves the group being edited from inside.
    ui.addShortcut(KeyModifiers{}, Key::Escape,
                   [&state, menuState]
                   {
                       if (state.cancelRowDrag())
                           return;
                       if (!menuState->dismiss() && !state.dismissTopOverlay())
                           isocmd::leave(state);
                       state.releaseFocus(); // a text field gives up the keyboard
                   });

    // Not while a popup or dialog is up, or a text field in a panel has the keyboard.
    auto free = [&ui, &state] { return !state.overlays().any() && !ui.textFieldFocused(); };
    auto on = [&ui, free](KeyModifiers m, Key k, std::function<void()> f)
    { ui.addShortcut(m, k, [free, f = std::move(f)] { if (free()) f(); }); };
    const auto bind = [&](const std::string& id, std::function<void()> f)
    {
        const Chord chord = state.keys.chordFor(id);
        const auto key = keynames::key(chord.key);
        if (!key)
            return;
        KeyModifiers mods;
        mods.ctrl = chord.ctrl;
        mods.alt = chord.alt;
        mods.shift = chord.shift;
        ui.addShortcut(mods, *key,
                       [free, plain = chord.plain(), f = std::move(f)]
                       {
                           // a key that types a character must not reach past a text field
                           if (!plain || free())
                               f();
                       });
    };

    for (const Menu& m : menus)
        for (const MenuItem& it : m.items)
            if (!it.command.empty() && it.action)
                bind(it.command,
                     [menuState, it]
                     {
                         if (!menu_detail::isEnabled(it))
                             return;
                         menuState->close();
                         it.action();
                     });

    // Commands that are in no menu.
    bind("style.stroke_narrower", [&state, free] { if (free()) styleedit::stepStrokeWidth(state, state, -1); });
    bind("style.stroke_wider", [&state, free] { if (free()) styleedit::stepStrokeWidth(state, state, +1); });
    bind("style.toggle_target",
         [&state, free] { if (free()) state.target = state.target == ColorTarget::Fill ? ColorTarget::Stroke : ColorTarget::Fill; });
    bind("style.swap", [&state, free] { if (free()) styleedit::swapFillAndStroke(state, state); });
    bind("style.none", [&state, free] { if (free()) styleedit::toggleTargetNone(state, state); });

    KeyModifiers none, shift;
    shift.shift = true;
    on(none, Key::Enter, [&state] { state.finishTool(); });
    on(none, Key::Backspace, [&state] { editcmd::deleteSelection(state); });

    // The arrow keys nudge the selection by the preferred distance, ten times that with Shift.
    const struct
    {
        Key key;
        float dx, dy;
    } kArrows[] = {{Key::Left, -1, 0}, {Key::Right, 1, 0}, {Key::Up, 0, -1}, {Key::Down, 0, 1}};
    for (const auto& a : kArrows)
    {
        on(none, a.key, [&state, a] { editcmd::nudgeSteps(state, a.dx, a.dy); });
        on(shift, a.key, [&state, a] { editcmd::nudgeSteps(state, a.dx * 10.0f, a.dy * 10.0f); });
    }

    // Redo has a second key, the one many programs use, unless something else took it.
    KeyModifiers ctrlShift;
    ctrlShift.ctrl = true;
    ctrlShift.shift = true;
    if (state.keys.commandFor(Chord{.ctrl = true, .shift = true, .key = "Z"}).empty())
        ui.addShortcut(ctrlShift, Key::Z,
                       [&state]
                       {
                           if (!state.overlays().dialogOpen())
                               state.redo();
                       });
}

// Window-level input that no single view owns: file drops anywhere in the
// window, the close request and the keyboard.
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

    installShortcuts(ui, state, menus, std::move(menuState));
}
