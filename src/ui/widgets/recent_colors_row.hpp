#pragma once
#include <functional>
#include "liteui.hpp"
#include "core/color/recent_colors.hpp"
#include "ui/color_convert.hpp"

// The "Recent" label and the row of the colors used lately, newest first. A slot is
// shown only while it holds a color; a click hands that color to `pick`. The colors
// are read live from `recent`, which must outlive the view.
inline View makeRecentColorsRow(const RecentColors& recent, std::function<void(const Rgba8&)> pick)
{
    View col;
    col.style.direction = FlexDirection::Column;
    col.style.gap = 4;
    Text label;
    label.label = std::string("Recent");
    label.fontSize = 12;
    label.color = Color{170, 170, 175};
    col.addChild(label);
    View row;
    row.style.direction = FlexDirection::Row;
    row.style.gap = 4;
    for (size_t i = 0; i < RecentColors::kMax; ++i)
    {
        View slot;
        slot.style.width = Size::pixel(16);
        slot.style.height = Size::pixel(16);
        slot.style.flexShrink = 0;
        slot.style.borderRadius = 4.0f;
        slot.style.borderWidth = 1.0f;
        slot.style.borderColor = Color{110, 110, 115, 255};
        slot.style.cursor = Cursor::Pointer;
        slot.style.display = [&recent, i] { return i < recent.colors().size() ? Display::Flex : Display::None; };
        slot.style.backgroundColor = [&recent, i]
        {
            const auto& r = recent.colors();
            return i < r.size() ? toColor(r[i]) : Color{0, 0, 0, 0};
        };
        slot.onClick = [&recent, pick, i]
        {
            const auto& r = recent.colors();
            if (i < r.size())
                pick(r[i]);
        };
        row.addChild(std::move(slot));
    }
    col.addChild(std::move(row));
    return col;
}
