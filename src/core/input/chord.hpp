// A keyboard shortcut as text: "Ctrl+Shift+S", "V", "Ctrl+]". Pure logic.
#pragma once
#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>

// The keys that can be a shortcut. Enter, Esc, Backspace, Space and the arrows
// are not here: they always mean what they do (finish, cancel, delete, pan, nudge).
inline constexpr std::array<std::string_view, 64> kShortcutKeys{
    "A",  "B",  "C",   "D",    "E",    "F",    "G",    "H",  "I",  "J",  "K",      "L",    "M",    "N",    "O",  "P",
    "Q",  "R",  "S",   "T",    "U",    "V",    "W",    "X",  "Y",  "Z",  "0",      "1",    "2",    "3",    "4",  "5",
    "6",  "7",  "8",   "9",    "F1",   "F2",   "F3",   "F4", "F5", "F6", "F7",     "F8",   "F9",   "F10",  "F11", "F12",
    "-",  "=",  "[",   "]",    "\\",   ";",    "'",    ",",  ".",  "/",  "`",      "Tab",  "Del",  "Home", "End", "PgUp"};

struct Chord
{
    bool ctrl = false, alt = false, shift = false;
    std::string key; // one of kShortcutKeys (or "PgDn"); empty: no shortcut

    bool empty() const { return key.empty(); }
    // No Ctrl or Alt: the key would otherwise type a character.
    bool plain() const { return !ctrl && !alt; }

    std::string text() const
    {
        if (empty())
            return {};
        return std::string(ctrl ? "Ctrl+" : "") + (alt ? "Alt+" : "") + (shift ? "Shift+" : "") + key;
    }

    static bool validKey(std::string_view k)
    {
        return k == "PgDn" || std::find(kShortcutKeys.begin(), kShortcutKeys.end(), k) != kShortcutKeys.end();
    }

    static std::optional<Chord> parse(std::string_view s)
    {
        Chord c;
        const auto take = [&s](std::string_view prefix)
        {
            if (!s.starts_with(prefix))
                return false;
            s.remove_prefix(prefix.size());
            return true;
        };
        c.ctrl = take("Ctrl+");
        c.alt = take("Alt+");
        c.shift = take("Shift+");
        if (!validKey(s))
            return std::nullopt;
        c.key = std::string(s);
        return c;
    }

    friend bool operator==(const Chord&, const Chord&) = default;
};
