#pragma once
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "liteui.hpp"

// The data behind a pull-down menu bar (File, Edit, ...). No views here: the
// views are in ui/widgets/menubar.hpp, the actual menus of LiteVector in
// ui/app_menus.hpp.

struct MenuItem
{
    std::string label;
    // The command's name (core/input/commands.hpp), "" for an item without one.
    // installShortcuts() (ui/window_bindings.hpp) binds its key.
    std::string command;
    std::function<std::string()> shortcut; // the key shown right-aligned; empty = none
    std::function<void()> action;
    std::function<bool()> enabled; // empty = always enabled. Also guards the shortcut.
    std::function<bool()> checked; // empty = never shows a check mark
    bool separator = false;
    std::function<std::string()> text; // a label that changes; empty = `label`
    std::function<bool()> visible;     // empty = always shown

    MenuItem() = default;
    MenuItem(std::string label_, std::string command_ = {}, std::function<void()> action_ = {},
             std::function<bool()> enabled_ = {}, std::function<bool()> checked_ = {})
        : label(std::move(label_))
        , command(std::move(command_))
        , action(std::move(action_))
        , enabled(std::move(enabled_))
        , checked(std::move(checked_))
    {
    }

    static MenuItem sep()
    {
        MenuItem m;
        m.separator = true;
        return m;
    }
};

struct Menu
{
    std::string title;
    std::vector<MenuItem> items;
};

// Shared by every handler (liteui copies Views, so the state lives in a
// shared_ptr that each lambda captures).
struct MenuState
{
    int open = -1;              // index of the open menu, -1 = none
    std::vector<float> x, y, h; // header boxes in window coordinates

    explicit MenuState(std::size_t menuCount) : x(menuCount, 0.f), y(menuCount, 0.f), h(menuCount, 0.f) {}

    void close() { open = -1; }

    // Closes the open menu. False when none was open (so Escape can fall
    // through to the popups and dialogs).
    bool dismiss()
    {
        if (open < 0)
            return false;
        open = -1;
        return true;
    }
};

namespace menu_detail
{
inline bool isEnabled(const MenuItem& it) { return !it.enabled || it.enabled(); }
} // namespace menu_detail
