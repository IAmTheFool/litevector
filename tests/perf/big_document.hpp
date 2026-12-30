#pragma once
// The 10,000-object drawing that speed is measured on. Always the same: a
// 1920 x 1080 page covered by a 100 x 100 grid, in 10 layers of 100 groups of
// 10 shapes (rectangles, circles, curved blobs, stars, open dashed curves and
// gradients). `seeThrough` also fades every tenth group, which makes the canvas
// draw 100 layers.

#include <stdexcept>
#include <string>
#include <utility>
#include "core/document/drawing.hpp"
#include "io/svg_import/import.hpp"

namespace perftest
{
inline constexpr int kObjects = 10000;

inline std::string shapeSvg(int i)
{
    const int x = i % 100 * 19, y = i / 100 * 10; // whole numbers: the same text everywhere
    const std::string X = std::to_string(x), Y = std::to_string(y);
    const std::string fill = std::string(" fill='#") + "369c"[i % 4] + "8" + "c639"[i / 7 % 4] + "'";
    const std::string line = " stroke='#222' stroke-width='1'";
    switch (i % 10)
    {
    case 0: case 1: case 2: return "<rect x='" + X + "' y='" + Y + "' width='18' height='12'" + fill + line + "/>";
    case 3: case 4:
        return "<circle cx='" + std::to_string(x + 9) + "' cy='" + std::to_string(y + 6) + "' r='7'" + fill + line + "/>";
    case 5: case 6:
        return "<path d='M" + X + ' ' + Y + " c6 -5 12 5 18 0 c5 4 -5 8 0 12 c-6 5 -12 -5 -18 0 c-5 -4 5 -8 0 -12 z'" +
               fill + line + "/>";
    case 7: return "<path d='M" + X + ' ' + Y + " m9 0 l3 12 l-12 -8 h18 l-12 8 z'" + fill + line + "/>";
    case 8:
        return "<path d='M" + X + ' ' + Y + " q9 16 18 0' fill='none' stroke='#800' stroke-width='2'" +
               (i % 20 == 8 ? " stroke-dasharray='3 2'" : "") + "/>";
    default: return "<rect x='" + X + "' y='" + Y + "' width='18' height='12' fill='url(#g)'/>";
    }
}

inline std::string bigSvg(bool seeThrough = false)
{
    std::string out = "<svg xmlns='http://www.w3.org/2000/svg' xmlns:inkscape='http://www.inkscape.org/namespaces/inkscape'"
                      " width='1920' height='1080'><linearGradient id='g'><stop offset='0' stop-color='#fc0'/>"
                      "<stop offset='1' stop-color='#06c'/></linearGradient>";
    for (int layer = 0; layer < 10; ++layer)
    {
        out += "<g inkscape:groupmode='layer' inkscape:label='Layer " + std::to_string(layer + 1) + "'>";
        for (int group = 0; group < 100; ++group)
        {
            out += seeThrough && group % 10 == 0 ? "<g opacity='0.5'>" : "<g>";
            for (int k = 0; k < 10; ++k)
                out += shapeSvg((layer * 100 + group) * 10 + k);
            out += "</g>";
        }
        out += "</g>";
    }
    return out + "</svg>";
}

inline Drawing bigDrawing(bool seeThrough = false)
{
    auto parsed = svgimport::parse(bigSvg(seeThrough));
    if (!parsed)
        throw std::runtime_error("the big drawing did not parse");
    Drawing d;
    d.setDocument(std::move(parsed->document.layers), std::move(parsed->document.artboards));
    return d;
}
} // namespace perftest
