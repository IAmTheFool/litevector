#pragma once
#include "ui/widgets/tool_icons.hpp"

namespace tool_icons
{
inline void widthIcon(CanvasContext& c, float w, float h)
{
    begin(c, kInk, 1.6f);
    line(c, w * 0.08f, h * 0.50f, w * 0.92f, h * 0.50f); // the path
    line(c, w * 0.08f, h * 0.50f, w * 0.50f, h * 0.20f); // its swelling outline
    line(c, w * 0.50f, h * 0.20f, w * 0.92f, h * 0.50f);
    line(c, w * 0.08f, h * 0.50f, w * 0.50f, h * 0.80f);
    line(c, w * 0.50f, h * 0.80f, w * 0.92f, h * 0.50f);
    line(c, w * 0.50f, h * 0.20f, w * 0.50f, h * 0.80f); // the width point
}
} // namespace tool_icons
