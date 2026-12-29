#pragma once
// CSS colours as SVG writes them: #rgb(a), #rrggbb(aa), rgb(), rgba(), hsl(),
// hsla(), the named colours and "transparent".

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include "core/color/rgba.hpp"
#include "io/svg_import/values.hpp"

namespace svgimport
{
struct NamedColor
{
    std::string_view name;
    std::uint32_t rgb;
};

// Sorted by name.
inline constexpr std::array<NamedColor, 148> kNamedColors{{
    {"aliceblue", 0xf0f8ff}, {"antiquewhite", 0xfaebd7}, {"aqua", 0x00ffff}, {"aquamarine", 0x7fffd4},
    {"azure", 0xf0ffff}, {"beige", 0xf5f5dc}, {"bisque", 0xffe4c4}, {"black", 0x000000},
    {"blanchedalmond", 0xffebcd}, {"blue", 0x0000ff}, {"blueviolet", 0x8a2be2}, {"brown", 0xa52a2a},
    {"burlywood", 0xdeb887}, {"cadetblue", 0x5f9ea0}, {"chartreuse", 0x7fff00}, {"chocolate", 0xd2691e},
    {"coral", 0xff7f50}, {"cornflowerblue", 0x6495ed}, {"cornsilk", 0xfff8dc}, {"crimson", 0xdc143c},
    {"cyan", 0x00ffff}, {"darkblue", 0x00008b}, {"darkcyan", 0x008b8b}, {"darkgoldenrod", 0xb8860b},
    {"darkgray", 0xa9a9a9}, {"darkgreen", 0x006400}, {"darkgrey", 0xa9a9a9}, {"darkkhaki", 0xbdb76b},
    {"darkmagenta", 0x8b008b}, {"darkolivegreen", 0x556b2f}, {"darkorange", 0xff8c00}, {"darkorchid", 0x9932cc},
    {"darkred", 0x8b0000}, {"darksalmon", 0xe9967a}, {"darkseagreen", 0x8fbc8f}, {"darkslateblue", 0x483d8b},
    {"darkslategray", 0x2f4f4f}, {"darkslategrey", 0x2f4f4f}, {"darkturquoise", 0x00ced1}, {"darkviolet", 0x9400d3},
    {"deeppink", 0xff1493}, {"deepskyblue", 0x00bfff}, {"dimgray", 0x696969}, {"dimgrey", 0x696969},
    {"dodgerblue", 0x1e90ff}, {"firebrick", 0xb22222}, {"floralwhite", 0xfffaf0}, {"forestgreen", 0x228b22},
    {"fuchsia", 0xff00ff}, {"gainsboro", 0xdcdcdc}, {"ghostwhite", 0xf8f8ff}, {"gold", 0xffd700},
    {"goldenrod", 0xdaa520}, {"gray", 0x808080}, {"green", 0x008000}, {"greenyellow", 0xadff2f},
    {"grey", 0x808080}, {"honeydew", 0xf0fff0}, {"hotpink", 0xff69b4}, {"indianred", 0xcd5c5c},
    {"indigo", 0x4b0082}, {"ivory", 0xfffff0}, {"khaki", 0xf0e68c}, {"lavender", 0xe6e6fa},
    {"lavenderblush", 0xfff0f5}, {"lawngreen", 0x7cfc00}, {"lemonchiffon", 0xfffacd}, {"lightblue", 0xadd8e6},
    {"lightcoral", 0xf08080}, {"lightcyan", 0xe0ffff}, {"lightgoldenrodyellow", 0xfafad2}, {"lightgray", 0xd3d3d3},
    {"lightgreen", 0x90ee90}, {"lightgrey", 0xd3d3d3}, {"lightpink", 0xffb6c1}, {"lightsalmon", 0xffa07a},
    {"lightseagreen", 0x20b2aa}, {"lightskyblue", 0x87cefa}, {"lightslategray", 0x778899}, {"lightslategrey", 0x778899},
    {"lightsteelblue", 0xb0c4de}, {"lightyellow", 0xffffe0}, {"lime", 0x00ff00}, {"limegreen", 0x32cd32},
    {"linen", 0xfaf0e6}, {"magenta", 0xff00ff}, {"maroon", 0x800000}, {"mediumaquamarine", 0x66cdaa},
    {"mediumblue", 0x0000cd}, {"mediumorchid", 0xba55d3}, {"mediumpurple", 0x9370db}, {"mediumseagreen", 0x3cb371},
    {"mediumslateblue", 0x7b68ee}, {"mediumspringgreen", 0x00fa9a}, {"mediumturquoise", 0x48d1cc}, {"mediumvioletred", 0xc71585},
    {"midnightblue", 0x191970}, {"mintcream", 0xf5fffa}, {"mistyrose", 0xffe4e1}, {"moccasin", 0xffe4b5},
    {"navajowhite", 0xffdead}, {"navy", 0x000080}, {"oldlace", 0xfdf5e6}, {"olive", 0x808000},
    {"olivedrab", 0x6b8e23}, {"orange", 0xffa500}, {"orangered", 0xff4500}, {"orchid", 0xda70d6},
    {"palegoldenrod", 0xeee8aa}, {"palegreen", 0x98fb98}, {"paleturquoise", 0xafeeee}, {"palevioletred", 0xdb7093},
    {"papayawhip", 0xffefd5}, {"peachpuff", 0xffdab9}, {"peru", 0xcd853f}, {"pink", 0xffc0cb},
    {"plum", 0xdda0dd}, {"powderblue", 0xb0e0e6}, {"purple", 0x800080}, {"rebeccapurple", 0x663399},
    {"red", 0xff0000}, {"rosybrown", 0xbc8f8f}, {"royalblue", 0x4169e1}, {"saddlebrown", 0x8b4513},
    {"salmon", 0xfa8072}, {"sandybrown", 0xf4a460}, {"seagreen", 0x2e8b57}, {"seashell", 0xfff5ee},
    {"sienna", 0xa0522d}, {"silver", 0xc0c0c0}, {"skyblue", 0x87ceeb}, {"slateblue", 0x6a5acd},
    {"slategray", 0x708090}, {"slategrey", 0x708090}, {"snow", 0xfffafa}, {"springgreen", 0x00ff7f},
    {"steelblue", 0x4682b4}, {"tan", 0xd2b48c}, {"teal", 0x008080}, {"thistle", 0xd8bfd8},
    {"tomato", 0xff6347}, {"turquoise", 0x40e0d0}, {"violet", 0xee82ee}, {"wheat", 0xf5deb3},
    {"white", 0xffffff}, {"whitesmoke", 0xf5f5f5}, {"yellow", 0xffff00}, {"yellowgreen", 0x9acd32},
}};

inline std::string lowered(std::string_view s)
{
    std::string out(s);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return out;
}

inline std::uint8_t toByte(double v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0, 255.0))); }

inline std::optional<Rgba8> hexColor(std::string_view s)
{
    if (s.size() != 3 && s.size() != 4 && s.size() != 6 && s.size() != 8)
        return std::nullopt;
    const bool shortForm = s.size() < 6;
    int v[4] = {0, 0, 0, 255};
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        const char c = s[i];
        const int d = c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1);
        if (d < 0)
            return std::nullopt;
        if (shortForm)
            v[i] = d * 17;
        else
            v[i / 2] = i % 2 == 0 ? d * 16 : v[i / 2] + d;
    }
    return Rgba8{toByte(v[0]), toByte(v[1]), toByte(v[2]), toByte(v[3])};
}

// The inside of rgb(...) or hsl(...): three values and maybe an alpha.
inline std::optional<Rgba8> functionColor(std::string_view inner, bool hsl)
{
    Scanner in{inner};
    double v[4] = {0, 0, 0, 1};
    bool percent[4] = {false, false, false, false};
    int n = 0;
    for (; n < 4; ++n)
    {
        in.skip();
        if (in.i < in.s.size() && in.s[in.i] == '/')
            ++in.i;
        if (!in.number(v[n]))
            break;
        if (in.i < in.s.size() && in.s[in.i] == '%')
            ++in.i, percent[n] = true;
    }
    if (n < 3 || !in.done())
        return std::nullopt;
    const std::uint8_t alpha = n == 4 ? toByte((percent[3] ? v[3] / 100.0 : v[3]) * 255.0) : 255;
    if (!hsl)
    {
        auto channel = [&](int i) { return toByte(percent[i] ? v[i] * 255.0 / 100.0 : v[i]); };
        return Rgba8{channel(0), channel(1), channel(2), alpha};
    }
    const double h = std::fmod(std::fmod(v[0], 360.0) + 360.0, 360.0);
    const double sat = std::clamp(v[1] / 100.0, 0.0, 1.0), light = std::clamp(v[2] / 100.0, 0.0, 1.0);
    const double a = sat * std::min(light, 1.0 - light);
    auto channel = [&](double offset)
    {
        const double k = std::fmod(offset + h / 30.0, 12.0);
        return toByte(255.0 * (light - a * std::max(-1.0, std::min({k - 3.0, 9.0 - k, 1.0}))));
    };
    return Rgba8{channel(0), channel(8), channel(4), alpha};
}

inline std::optional<Rgba8> parseColor(std::string_view text)
{
    const std::string s = lowered(trimmed(text));
    const std::string_view v = s;
    if (v.starts_with('#'))
        return hexColor(v.substr(1));
    const std::size_t open = v.find('(');
    if (open != std::string_view::npos && v.ends_with(')'))
    {
        const std::string_view fn = trimmed(v.substr(0, open)), inner = v.substr(open + 1, v.size() - open - 2);
        if (fn == "rgb" || fn == "rgba")
            return functionColor(inner, false);
        if (fn == "hsl" || fn == "hsla")
            return functionColor(inner, true);
        return std::nullopt;
    }
    if (v == "transparent")
        return Rgba8{0, 0, 0, 0};
    const auto it = std::lower_bound(kNamedColors.begin(), kNamedColors.end(), v,
                                     [](const NamedColor& c, std::string_view name) { return c.name < name; });
    if (it == kNamedColors.end() || it->name != v)
        return std::nullopt;
    return Rgba8{static_cast<std::uint8_t>(it->rgb >> 16), static_cast<std::uint8_t>(it->rgb >> 8),
                 static_cast<std::uint8_t>(it->rgb), 255};
}
} // namespace svgimport
