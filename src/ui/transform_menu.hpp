#pragma once
#include "state/transform_dialog_commands.hpp"
#include "ui/widgets/menu_model.hpp"

// The Transform menu of the menu bar.
namespace app_menus_detail
{
template <class NoDialog>
Menu makeTransformMenu(AppState& state, NoDialog noDialog)
{
    Menu menu{"Transform", {}};
    const auto ready = [&state, noDialog] { return noDialog() && xformcmd::hasTarget(state); };
    menu.items.emplace_back("Transform Again", "transform.again", [&state] { xformcmd::again(state); }, ready);
    menu.items.push_back(MenuItem::sep());
    const auto add = [&](const char* label, const char* id, xformcmd::Command command)
    { menu.items.emplace_back(label, id, [&state, command] { xformcmd::open(state, command); }, ready); };
    add("Move...", "transform.move", xformcmd::Command::Move);
    add("Rotate...", "transform.rotate", xformcmd::Command::Rotate);
    add("Scale...", "transform.scale", xformcmd::Command::Scale);
    add("Reflect...", "transform.reflect", xformcmd::Command::Reflect);
    add("Shear...", "transform.shear", xformcmd::Command::Shear);
    menu.items.push_back(MenuItem::sep());
    add("Transform Each...", "transform.each", xformcmd::Command::Each);
    return menu;
}
} // namespace app_menus_detail
