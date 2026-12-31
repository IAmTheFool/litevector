#pragma once
// Where the dock's groups, tabs and buttons are, and where a dragged panel would
// land, so that the views, painting, pressing and the tests agree. All in logical
// units from the top left of the area between the bars and the status bar.

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string>
#include <vector>
#include "core/workspace/dock_layout.hpp"

namespace dock
{
inline constexpr float kWidth = 220, kHeader = 24, kMinFill = 110, kFloatFill = 300;
inline constexpr float kButton = 22, kChevronX = kWidth - 2 * kButton, kCloseX = kWidth - kButton;
inline constexpr float kEmptyDockZone = 40; // where to drop on an empty column

// The content height of each panel; the one that fills has none of its own.
using Heights = std::array<float, kPanelCount>;

struct Place
{
    std::size_t group = 0;
    bool floating = false, collapsed = false;
    PanelId shown{};
    float x = 0, y = 0;    // of the tab strip
    float contentHeight = 0; // 0 when collapsed
    float height() const { return kHeader + contentHeight; }
};

inline bool hasColumn(const DockLayout& layout)
{
    return std::ranges::any_of(layout.groups(), [&](const DockGroup& g) { return !g.floating && layout.shown(g); });
}
inline float columnWidth(const DockLayout& layout) { return hasColumn(layout) ? kWidth : 0.0f; }

// One Place per group that has a tab to show, in list order. The lowest open
// docked group showing a filling panel gets what the others leave.
inline std::vector<Place> place(const DockLayout& layout, const Heights& heights, float areaW, float areaH)
{
    std::vector<Place> out;
    std::optional<std::size_t> fill;
    float used = 0;
    for (std::size_t g = 0; g < layout.groups().size(); ++g)
    {
        const DockGroup& group = layout.groups()[g];
        const auto shown = layout.shown(group);
        if (!shown)
            continue;
        Place p{g, group.floating, group.collapsed, *shown};
        const bool fills = panelInfo(*shown).fills;
        if (!p.collapsed)
            p.contentHeight = fills ? kFloatFill : heights[static_cast<std::size_t>(*shown)];
        if (!p.floating)
        {
            if (fills && !p.collapsed)
            {
                if (fill)
                    used += out[*fill].contentHeight; // an upper one keeps the usual height
                fill = out.size();
                used += kHeader;
            }
            else
                used += p.height();
        }
        out.push_back(p);
    }
    if (fill)
        out[*fill].contentHeight = std::max(kMinFill, areaH - used);

    float y = 0;
    for (Place& p : out)
    {
        if (p.floating)
        {
            // Kept within reach, without changing where it is saved.
            const DockGroup& g = layout.groups()[p.group];
            p.x = std::clamp(static_cast<float>(g.x), 0.0f, std::max(0.0f, areaW - kWidth));
            p.y = std::clamp(static_cast<float>(g.y), 0.0f, std::max(0.0f, areaH - p.height()));
            continue;
        }
        p.x = areaW - kWidth;
        p.y = y;
        y += p.height();
    }
    return out;
}

struct Tab
{
    PanelId panel;
    float x = 0, width = 0;
};

// The tabs of a strip, narrowed to fit beside the two buttons.
inline std::vector<Tab> tabStrip(const std::vector<PanelId>& panels)
{
    std::vector<Tab> out;
    float total = 0;
    for (PanelId p : panels)
    {
        const float width = 18.0f + 6.5f * static_cast<float>(std::char_traits<char>::length(panelInfo(p).title));
        out.push_back({p, total, width});
        total += width;
    }
    if (total > kChevronX)
        for (Tab& t : out)
        {
            t.x *= kChevronX / total;
            t.width *= kChevronX / total;
        }
    return out;
}

struct HeaderHit
{
    enum class Part
    {
        Blank,
        Tab,
        Collapse,
        Close,
    } part = Part::Blank;
    PanelId panel{}; // of the tab
};

inline HeaderHit hitHeader(const std::vector<PanelId>& panels, float x)
{
    if (x >= kCloseX)
        return {HeaderHit::Part::Close};
    if (x >= kChevronX)
        return {HeaderHit::Part::Collapse};
    for (const Tab& t : tabStrip(panels))
        if (x >= t.x && x < t.x + t.width)
            return {HeaderHit::Part::Tab, t.panel};
    return {};
}

// A target, and the box that shows it while dragging (none for floating).
struct Drop
{
    DockTarget target;
    float x = 0, y = 0, width = 0, height = 0;
};

// What releasing `source` with the pointer at (px, py) does. `grabX`, `grabY` is
// the pointer's place in the dragged strip.
inline Drop dropAt(const DockLayout& layout, const Heights& heights, float areaW, float areaH, DockSource source,
                   float px, float py, float grabX, float grabY)
{
    const auto places = place(layout, heights, areaW, areaH);
    const std::size_t from = layout.groupOf(source.panel);
    const bool whole = source.wholeGroup || layout.groups()[from].panels.size() == 1;
    Drop floating{{DockTarget::Kind::Float, std::nullopt, static_cast<double>(px - grabX), static_cast<double>(py - grabY)}};

    const auto inside = [&](const Place& p, float height)
    { return px >= p.x && px < p.x + kWidth && py >= p.y && py < p.y + height; };

    // Onto a tab strip: the floating ones first, the topmost of them first.
    for (const bool floats : {true, false})
        for (auto it = places.rbegin(); it != places.rend(); ++it)
        {
            const bool own = it->group == from;
            if (it->floating != floats || (own && whole))
                continue;
            if (inside(*it, kHeader))
            {
                if (own) // back on its own strip: nothing happens
                    return {{DockTarget::Kind::Tab, source.panel}, it->x, it->y, kWidth, kHeader};
                return {{DockTarget::Kind::Tab, it->shown}, it->x, it->y, kWidth, kHeader};
            }
            if (floats && inside(*it, it->height()))
                return floating;
        }

    const float zone = hasColumn(layout) ? kWidth : kEmptyDockZone;
    if (px < areaW - zone)
        return floating;
    Drop drop{{DockTarget::Kind::Dock}, areaW - kWidth, 0, kWidth, 3};
    for (const Place& p : places)
    {
        if (p.floating)
            continue;
        if (py < p.y + p.height() / 2)
        {
            drop.target.anchor = p.shown;
            drop.y = p.y;
            return drop;
        }
        drop.y = p.y + p.height() - 3;
    }
    return drop;
}
} // namespace dock
