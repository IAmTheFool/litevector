#pragma once
#include <functional>
#include <string>
#include <utility>
#include "liteui.hpp"

// A small text button that shows whether it is "on". `selected` is polled every
// frame (it shows as the outline), so the state can change from anywhere (a
// shortcut, a selection change) without rebuilding anything.
inline View makeToggleButton(std::string label, std::function<bool()> selected, std::function<void()> onClick,
                             std::string tooltip = "")
{
    Text t;
    t.label = std::move(label);
    t.fontSize = 12;
    t.color = Color{225, 225, 230};
    View b;
    b.style.padding = EdgeInsets{4, 8, 4, 8};
    b.style.backgroundColor = Color{70, 70, 75, 255};
    b.style.hoverColor = Color{90, 90, 96, 255};
    b.style.borderRadius = 4.0f;
    b.style.borderWidth = [selected] { return selected() ? 2.0f : 1.0f; };
    b.style.borderColor = [selected] { return selected() ? Color{70, 150, 240, 255} : Color{90, 90, 95, 255}; };
    b.style.flexShrink = 0;
    b.style.cursor = Cursor::Pointer;
    b.tooltip = std::move(tooltip);
    b.onClick = [onClick = std::move(onClick)](PointerEvent&) { onClick(); };
    b.addChild(t);
    return b;
}
