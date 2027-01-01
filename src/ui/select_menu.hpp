#pragma once
#include <cstddef>
#include <string>
#include <utility>
#include "state/edit_commands.hpp"
#include "state/select_commands.hpp"
#include "ui/widgets/menu_model.hpp"

// The Select menu. The saved selections are one hidden row per slot, shown as the
// list fills.
inline Menu makeSelectMenu(AppState& state)
{
    const auto noDialog = [&state] { return !state.overlays().dialogOpen(); };
    const auto onSelection = [&state, noDialog] { return noDialog() && editcmd::hasSelection(state); };

    Menu menu{"Select", {}};
    menu.items.emplace_back("All", "edit.select_all", [&state] { editcmd::selectAll(state); }, noDialog);
    menu.items.emplace_back("Deselect", "edit.deselect", [&state] { editcmd::deselect(state); }, onSelection);
    menu.items.emplace_back("Inverse", "select.inverse", [&state] { selectcmd::inverse(state); }, noDialog);
    menu.items.push_back(MenuItem::sep());
    const struct
    {
        const char* name;
        selops::SameBy by;
    } kSame[] = {{"Same Fill Color", selops::SameBy::Fill},         {"Same Stroke Color", selops::SameBy::Stroke},
                 {"Same Stroke Width", selops::SameBy::StrokeWidth}, {"Same Opacity", selops::SameBy::Opacity},
                 {"Same Blend Mode", selops::SameBy::Blend},         {"Same Type", selops::SameBy::Type}};
    for (const auto& same : kSame)
        menu.items.emplace_back(same.name, "select." + commands::slug(same.name),
                                [&state, by = same.by] { selectcmd::same(state, by); }, onSelection);
    menu.items.push_back(MenuItem::sep());
    menu.items.emplace_back("Save Selection...", "select.save_selection",
                            [&state]
                            {
                                state.namingSelection = true;
                                state.releaseFocus();
                                state.closeOverlay(Overlay::ColorPicker);
                                state.openOverlay(Overlay::RenameDialog);
                            },
                            [&state, noDialog] { return noDialog() && selectcmd::canSave(state); });
    menu.items.emplace_back("Delete Saved Selection", "select.delete_saved_selection",
                            [&state] { selectcmd::removeCurrent(state); },
                            [&state, noDialog] { return noDialog() && selectcmd::current(state).has_value(); });

    MenuItem line = MenuItem::sep();
    line.visible = [&state] { return !selectcmd::saved(state).empty(); };
    menu.items.push_back(std::move(line));
    for (std::size_t n = 0; n < kMaxSavedSelections; ++n)
    {
        MenuItem item;
        item.visible = [&state, n] { return n < selectcmd::saved(state).size(); };
        item.text = [&state, n]
        { return n < selectcmd::saved(state).size() ? selectcmd::saved(state)[n].name : std::string(); };
        item.checked = [&state, n] { return selectcmd::current(state) == n; };
        item.enabled = noDialog;
        item.action = [&state, n] { selectcmd::recall(state, n); };
        menu.items.push_back(std::move(item));
    }
    return menu;
}
