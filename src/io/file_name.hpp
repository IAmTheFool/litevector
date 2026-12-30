#pragma once
#include <string>
#include <string_view>

// "C:\a\b\pic.litevector" or "/a/b/pic.litevector" -> "pic.litevector"
inline std::string baseName(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// "a.svg", "A.SVG": a file to import rather than open.
inline bool isSvgName(std::string_view path)
{
    constexpr std::string_view ext = ".svg";
    if (path.size() < ext.size())
        return false;
    for (std::size_t i = 0; i < ext.size(); ++i)
    {
        const char c = path[path.size() - ext.size() + i];
        if ((c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c) != ext[i])
            return false;
    }
    return true;
}

// The name to suggest when saving: "logo.svg" -> "logo.litevector".
inline std::string saveName(const std::string& title)
{
    if (isSvgName(title))
        return title.substr(0, title.size() - 4) + ".litevector";
    return "untitled.litevector";
}

// The name to suggest for a PNG: "logo.svg" or "logo.litevector" -> "logo.png".
inline std::string pngName(const std::string& title)
{
    const std::size_t dot = title.rfind('.');
    return (dot == std::string::npos || dot == 0 ? std::string("untitled") : title.substr(0, dot)) + ".png";
}
