// The keyboard while a text is typed on the canvas: every key that edits it, and
// every typed character, goes to the text before any shortcut. Ctrl shortcuts
// that are not about the text (save, undo, zoom) still work.
#pragma once
#include <memory>
#include <string>
#include "liteui.hpp"
#include "state/shortcut_editing.hpp"
#include "state/text_commands.hpp"
#include "ui/key_names.hpp"
#include "ui/widgets/menu_model.hpp"

namespace text_input_detail
{
inline void appendUtf8(std::string& out, uint32_t cp)
{
    const auto put = [&out](uint32_t byte) { out += static_cast<char>(byte); };
    if (cp < 0x80)
        put(cp);
    else if (cp < 0x800)
        put(0xC0 | (cp >> 6)), put(0x80 | (cp & 0x3F));
    else if (cp < 0x10000)
        put(0xE0 | (cp >> 12)), put(0x80 | ((cp >> 6) & 0x3F)), put(0x80 | (cp & 0x3F));
    else
        put(0xF0 | (cp >> 18)), put(0x80 | ((cp >> 12) & 0x3F)), put(0x80 | ((cp >> 6) & 0x3F)), put(0x80 | (cp & 0x3F));
}

inline bool key(AppState& s, const KeyEvent& e)
{
    const bool ctrl = e.mods.ctrl, shift = e.mods.shift;
    if (e.mods.alt || e.mods.super) // AltGr types characters; they arrive as text
        return false;
    const auto send = [&](TextKey k)
    {
        textcmd::key(s, k, shift, ctrl);
        return true;
    };
    switch (e.key)
    {
    case Key::Left: return send(TextKey::Left);
    case Key::Right: return send(TextKey::Right);
    case Key::Up: return send(TextKey::Up);
    case Key::Down: return send(TextKey::Down);
    case Key::Home: return send(TextKey::Home);
    case Key::End: return send(TextKey::End);
    case Key::Backspace: return send(TextKey::Backspace);
    case Key::Delete: return send(TextKey::Delete);
    case Key::Enter: return send(TextKey::Enter);
    case Key::Escape:
        s.finishTool();
        return true;
    default:
        break;
    }
    if (!ctrl)
        return true; // a character: it must not be a shortcut too
    if (e.key == Key::A)
        return send(TextKey::SelectAll);
    if (e.key == Key::C || e.key == Key::X)
    {
        const std::string selected = textcmd::tool(s).selectedText();
        if (!selected.empty())
        {
            liteui_clipboard::setTextWithFallback(selected);
            if (e.key == Key::X)
                textcmd::type(s, "");
        }
        return true;
    }
    if (e.key == Key::V)
    {
        textcmd::type(s, liteui_clipboard::toLF(liteui_clipboard::getTextWithFallback()));
        return true;
    }
    return false;
}
} // namespace text_input_detail

// A key pressed while the shortcuts dialog waits for one. True: it was used.
inline bool recordKey(AppState& s, const KeyEvent& e)
{
    if (!shortcutcmd::recording(s))
        return false;
    if (e.key == Key::Escape)
        shortcutcmd::cancel(s);
    else if (e.key == Key::Backspace)
        shortcutcmd::record(s, Chord{});
    else if (const std::string name = keynames::name(e.key); !name.empty() && !e.mods.super)
        shortcutcmd::record(s, Chord{.ctrl = e.mods.ctrl, .alt = e.mods.alt, .shift = e.mods.shift, .key = name});
    return true; // Ctrl alone, Enter, ... : keep waiting
}

inline void installTextInput(LiteUI& ui, AppState& state, std::shared_ptr<MenuState> menu)
{
    const auto active = [&state, menu] { return menu->open < 0 && !state.overlays().any() && textcmd::editing(state); };
    ui.setKeyGrab([&state, active](const KeyEvent& e)
                  { return recordKey(state, e) || (active() && text_input_detail::key(state, e)); },
                  [&state, active](uint32_t cp)
                  {
                      if (shortcutcmd::recording(state))
                          return true; // the key itself was recorded
                      if (!active())
                          return false;
                      if (cp >= 0x20 && cp != 0x7f) // Enter, Tab and Delete are keys
                      {
                          std::string typed;
                          text_input_detail::appendUtf8(typed, cp);
                          textcmd::type(state, typed);
                      }
                      return true;
                  });
}
