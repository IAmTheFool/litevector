#pragma once
// The panels of the dock, one table row each (like the tool table). A new panel
// is a new PanelId, a row here, and its view in ui/root_view.hpp.

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

enum class PanelId
{
    Transform,
    Swatches,
    Pathfinder,
    Layers,
    Align,
};

struct PanelInfo
{
    PanelId id;
    const char* key;   // the stable name, as saved in the preferences
    const char* title; // on its tab and in the Window menu
    bool fills;        // takes the height the panels around it leave free
};

inline constexpr std::array<PanelInfo, 5> kPanelInfos{{
    {PanelId::Transform, "transform", "Transform", false},
    {PanelId::Swatches, "swatches", "Swatches", false},
    {PanelId::Pathfinder, "pathfinder", "Pathfinder", false},
    {PanelId::Layers, "layers", "Layers", true},
    {PanelId::Align, "align", "Align", false},
}};
inline constexpr std::size_t kPanelCount = kPanelInfos.size();

constexpr const PanelInfo& panelInfo(PanelId id) { return kPanelInfos[static_cast<std::size_t>(id)]; }

inline std::optional<PanelId> panelFromKey(std::string_view key)
{
    for (const PanelInfo& info : kPanelInfos)
        if (key == info.key)
            return info.id;
    return std::nullopt;
}
