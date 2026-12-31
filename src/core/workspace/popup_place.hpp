#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>

// Where a popup menu goes and which of its rows show (the context menu and the
// tool flyouts; ui/context_menu.hpp).

struct PopupPoint
{
    float x = 0, y = 0;
};

// The top left corner for a popup w x h wanted at (x, y): moved left and up as
// far as it takes to stay inside the window, never past its top left.
inline PopupPoint placePopup(float x, float y, float w, float h, float windowW, float windowH)
{
    return {std::max(0.0f, std::min(x, windowW - w)), std::max(0.0f, std::min(y, windowH - h))};
}

// Which rows of a menu show: the items that are usable, and a separator only
// between two shown items (never first, last or doubled).
inline std::vector<bool> popupRows(const std::vector<bool>& separator, const std::vector<bool>& usable)
{
    std::vector<bool> shown(separator.size(), false);
    std::size_t pending = separator.size(); // a separator waiting for an item after it
    bool any = false;
    for (std::size_t i = 0; i < separator.size(); ++i)
    {
        if (separator[i])
        {
            if (any)
                pending = i;
        }
        else if (usable[i])
        {
            if (pending < separator.size())
                shown[pending] = true;
            pending = separator.size();
            shown[i] = any = true;
        }
    }
    return shown;
}
