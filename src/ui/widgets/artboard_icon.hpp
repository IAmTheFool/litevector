#pragma once
// The Artboard tool's icon: crop marks. (The other icons are in tool_icons.hpp.)

#include "ui/widgets/tool_icons.hpp"

namespace tool_icons
{
inline void artboardIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    for (const float at : {0.3f, 0.7f}) // crop marks
    {
        line(c, w * at, h * 0.14f, w * at, h * 0.86f);
        line(c, w * 0.14f, h * at, w * 0.86f, h * at);
    }
}
} // namespace tool_icons
