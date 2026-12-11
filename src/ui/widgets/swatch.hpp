#pragma once
#include <functional>
#include <optional>
#include "liteui.hpp"
#include "core/color/rgba.hpp"
#include "ui/color_convert.hpp"

// A palette square. `current` says which color is held by the target square (the
// outline marks the matching swatch, read live), `pick` is what a click does.
inline View makeSwatch(Rgba8 color, std::function<std::optional<Rgba8>()> current, std::function<void(Rgba8)> pick)
{
    View v;
    v.style.width = Size::pixel(24);
    v.style.height = Size::pixel(24);
    v.style.flexShrink = 0;
    v.style.backgroundColor = toColor(color);
    v.style.borderRadius = 5.0f;
    auto on = [current, color] { return current() == std::optional<Rgba8>(color); };
    v.style.borderWidth = [on] { return on() ? 3.0f : 1.0f; };
    v.style.borderColor = [on] { return on() ? Color{70, 150, 240, 255} : Color{110, 110, 115, 255}; };
    v.style.cursor = Cursor::Pointer;
    v.onClick = [pick, color](PointerEvent&) { pick(color); };
    return v;
}
