#pragma once
#include <set>
#include <string>
#include <string_view>
#include <vector>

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

// The title with another extension, or "untitled" with it when the title is not
// a file name.
inline std::string exportName(const std::string& title, std::string_view extension)
{
    const std::size_t dot = title.rfind('.');
    return (dot == std::string::npos || dot == 0 ? std::string("untitled") : title.substr(0, dot)) + std::string(extension);
}

// The name to suggest for a PNG: "logo.svg" or "logo.litevector" -> "logo.png".
inline std::string pngName(const std::string& title) { return exportName(title, ".png"); }
inline std::string pdfName(const std::string& title) { return exportName(title, ".pdf"); }

// The files of "all artboards": "a/icons.png" and the names "Big", "Small" give
// "a/icons-Big.png" and "a/icons-Small.png". Characters no file name can hold
// become "_", and names that would be the same file get a number.
inline std::vector<std::string> artboardPaths(const std::string& path, const std::vector<std::string>& names)
{
    const std::size_t slash = path.find_last_of("/\\"), dot = path.rfind('.');
    const bool hasExt = dot != std::string::npos && (slash == std::string::npos || dot > slash + 1);
    const std::string stem = hasExt ? path.substr(0, dot) : path;
    const std::string ext = hasExt ? path.substr(dot) : std::string(".png");
    const auto lower = [](std::string s)
    {
        for (char& c : s)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a'); // Windows file names ignore case
        return s;
    };
    std::vector<std::string> out;
    std::set<std::string> taken;
    for (const std::string& name : names)
    {
        std::string safe = name.substr(0, 100);
        while (safe.size() < name.size() && !safe.empty() && (static_cast<unsigned char>(name[safe.size()]) & 0xC0) == 0x80)
            safe.pop_back(); // not inside a UTF-8 character
        for (char& c : safe)
            if (static_cast<unsigned char>(c) < 0x20 || std::string_view("/\\:*?\"<>|").find(c) != std::string_view::npos)
                c = '_';
        std::string file = stem + "-" + safe + ext;
        for (int n = 2; !taken.insert(lower(file)).second; ++n)
            file = stem + "-" + safe + " " + std::to_string(n) + ext;
        out.push_back(std::move(file));
    }
    return out;
}
