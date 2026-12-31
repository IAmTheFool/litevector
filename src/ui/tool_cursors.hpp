#pragma once
#include <array>
#include <cstddef>
#include <utility>
#include "liteui.hpp"
#include "core/tools/cursor_image.hpp"

// The cursor the canvas shows for every tool: the system's where it has a
// fitting one, else the picture from core/tools/cursor_art.hpp.

using ToolCursors = std::array<Cursor, kToolCount>;

inline ToolCursors addToolCursors(LiteUI& ui)
{
    ToolCursors out{};
    for (ToolId id : kAllTools)
    {
        Cursor& cursor = out[static_cast<std::size_t>(id)];
        switch (cursorArt(id).kind)
        {
        case CursorKind::Arrow: cursor = Cursor::Default; break;
        case CursorKind::Text: cursor = Cursor::Text; break;
        case CursorKind::Hand: cursor = Cursor::Grab; break;
        case CursorKind::HollowArrow:
        case CursorKind::Cross:
        case CursorKind::Tip:
            cursor = ui.addCursor(
                [id](float scale)
                {
                    CursorPixels pixels = cursorPixels(id, static_cast<double>(scale));
                    return CursorImage{pixels.size, pixels.size, pixels.hotX, pixels.hotY, std::move(pixels.rgba)};
                });
            break;
        }
    }
    return out;
}
