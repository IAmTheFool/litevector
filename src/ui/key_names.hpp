#pragma once
// Between liteui's keys and the names a Chord uses (core/input/chord.hpp).
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include "liteui.hpp"
#include "core/input/chord.hpp"

namespace keynames
{
static_assert(static_cast<int>(Key::Z) - static_cast<int>(Key::A) == 25, "liteui's letter keys must run A to Z");
static_assert(static_cast<int>(Key::N9) - static_cast<int>(Key::N0) == 9, "liteui's digit keys must run 0 to 9");
static_assert(static_cast<int>(Key::F12) - static_cast<int>(Key::F1) == 11, "liteui's F keys must run F1 to F12");

inline constexpr std::pair<Key, std::string_view> kNamed[] = {
    {Key::Minus, "-"},   {Key::Equal, "="},     {Key::LeftBracket, "["}, {Key::RightBracket, "]"}, {Key::Backslash, "\\"},
    {Key::Semicolon, ";"}, {Key::Quote, "'"},   {Key::Comma, ","},       {Key::Period, "."},       {Key::Slash, "/"},
    {Key::Grave, "`"},   {Key::Tab, "Tab"},     {Key::Delete, "Del"},    {Key::Home, "Home"},      {Key::End, "End"},
    {Key::PageUp, "PgUp"}, {Key::PageDown, "PgDn"}};

// The name of a key that can be a shortcut, or "".
inline std::string name(Key k)
{
    const int v = static_cast<int>(k);
    if (k >= Key::A && k <= Key::Z)
        return std::string(1, static_cast<char>('A' + (v - static_cast<int>(Key::A))));
    if (k >= Key::N0 && k <= Key::N9)
        return std::string(1, static_cast<char>('0' + (v - static_cast<int>(Key::N0))));
    if (k >= Key::F1 && k <= Key::F12)
        return "F" + std::to_string(1 + v - static_cast<int>(Key::F1));
    for (const auto& [key, text] : kNamed)
        if (key == k)
            return std::string(text);
    return {};
}

inline std::optional<Key> key(std::string_view text)
{
    for (int v = static_cast<int>(Key::A); v <= static_cast<int>(Key::Grave); ++v)
        if (!text.empty() && name(static_cast<Key>(v)) == text)
            return static_cast<Key>(v);
    return std::nullopt;
}
} // namespace keynames
