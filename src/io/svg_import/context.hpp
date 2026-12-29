#pragma once
// What the walk over an SVG tree carries along: the file's ids and style rules,
// the viewport percentages refer to, the limits, the report, and the inherited
// style.

#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include "io/svg_import/style.hpp"

namespace svgimport
{
// A file over these is refused: a few lines of nested <use> can ask for billions.
inline constexpr std::size_t kMaxVisits = 200'000;
inline constexpr std::size_t kMaxAnchors = 2'000'000;

struct Context
{
    Report report;
    Stylesheet sheet;
    std::map<std::string, const XmlNode*, std::less<>> ids;
    double width = 300, height = 150; // the viewport, in user units
    std::size_t visits = 0, anchors = 0;
    bool tooBig = false;
    std::vector<const XmlNode*> useStack;
    std::string_view useWidth, useHeight; // of the <use> now pointing at a <symbol> or <svg>

    double diagonal() const { return std::sqrt((width * width + height * height) / 2.0); }
    const XmlNode* byId(std::string_view id) const
    {
        const auto it = ids.find(id);
        return it == ids.end() ? nullptr : it->second;
    }
    void collectIds(const XmlNode& n)
    {
        if (const std::string_view id = n.attr("id"); !id.empty())
            ids.emplace(std::string(id), &n); // the first one wins
        for (const XmlNode& c : n.children)
            collectIds(c);
    }
    void collectStyles(const XmlNode& n)
    {
        if (n.name == "style")
            sheet.add(n.text, report);
        for (const XmlNode& c : n.children)
            collectStyles(c);
    }
};

// "url(#id) fallback" -> "id"; empty when `value` is not a local reference.
inline std::string_view urlTarget(std::string_view value)
{
    value = trimmed(value);
    const std::size_t close = value.find(')');
    if (!value.starts_with("url(") || close == std::string_view::npos)
        return {};
    std::string_view inner = trimmed(value.substr(4, close - 4));
    if (inner.size() >= 2 && (inner.front() == '"' || inner.front() == '\''))
        inner = trimmed(inner.substr(1, inner.size() - 2));
    return inner.starts_with('#') ? inner.substr(1) : std::string_view{};
}

inline bool isPaintValue(std::string_view v)
{
    return v == "none" || v == "currentColor" || v.starts_with("url(") || parseColor(v).has_value();
}

// The properties a child takes over from its parent.
inline constexpr std::string_view kInherited[] = {
    "fill",           "stroke",         "color",           "fill-opacity",     "stroke-opacity",
    "stroke-width",   "stroke-linecap", "stroke-linejoin", "stroke-miterlimit", "stroke-dasharray",
    "stroke-dashoffset", "fill-rule",   "clip-rule",       "visibility",
};

inline Decls inherit(const Decls& parent, const Decls& own, Report& report)
{
    Decls out = parent;
    for (const std::string_view key : kInherited)
    {
        const auto it = own.find(key);
        if (it == own.end() || it->second == "inherit")
            continue;
        const std::string_view value = trimmed(it->second);
        if ((key == "fill" || key == "stroke" || key == "color") && !isPaintValue(value))
            report.add("unreadable color"); // an invalid value is as if not there
        else
            out[std::string(key)] = std::string(value);
    }
    return out;
}

// Everything about one element: its own declarations (geometry, effects) with
// the inherited properties as computed.
inline Decls computed(Decls own, const Decls& style)
{
    for (const std::string_view key : kInherited)
        if (const auto it = own.find(key); it != own.end())
            own.erase(it);
    for (const auto& [key, value] : style)
        own[key] = value;
    return own;
}

inline std::string_view prop(const Decls& d, std::string_view key, std::string_view otherwise = {})
{
    const auto it = d.find(key);
    return it == d.end() ? otherwise : std::string_view(it->second);
}

// An opacity: a number or a percentage, held to 0..1.
inline double opacityOf(std::string_view text)
{
    const auto v = length(text, 1.0);
    return v ? std::clamp(*v, 0.0, 1.0) : 1.0;
}
} // namespace svgimport
