#pragma once
#include <cstddef>
#include <string>
#include "core/document/node.hpp"

// Names typed by the user, and the little text editing a name field needs.
// Positions are byte offsets that never fall inside a UTF-8 character.

inline bool isUtf8Continuation(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

// The start of the character before `at`, or 0.
inline std::size_t prevChar(const std::string& s, std::size_t at)
{
    at = std::min(at, s.size());
    if (at == 0)
        return 0;
    do
        --at;
    while (at > 0 && isUtf8Continuation(s[at]));
    return at;
}

// The start of the character after `at`, or the end.
inline std::size_t nextChar(const std::string& s, std::size_t at)
{
    if (at >= s.size())
        return s.size();
    do
        ++at;
    while (at < s.size() && isUtf8Continuation(s[at]));
    return at;
}

// A name the document accepts: no control characters, at most kMaxNameBytes,
// and not cut inside a character.
inline std::string cleanName(const std::string& typed)
{
    std::string out;
    for (char c : typed)
        if (static_cast<unsigned char>(c) >= 0x20 && c != 0x7f)
            out += c;
    if (out.size() > kMaxNameBytes)
    {
        std::size_t end = kMaxNameBytes;
        while (end > 0 && isUtf8Continuation(out[end]))
            --end;
        out.resize(end);
    }
    return out;
}
