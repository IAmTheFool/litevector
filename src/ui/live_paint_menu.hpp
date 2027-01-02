#pragma once
#include <functional>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/edit_commands.hpp"

// The Live Paint items of the Object menu.
namespace app_menus_detail
{
inline void addLivePaintItems(Menu& object, AppState& state, const std::function<bool()>& noDialog)
{
    const auto onLive = [&state, noDialog] { return noDialog() && editcmd::hasLivePaint(state); };
    object.items.emplace_back("Make Live Paint", "object.make_live_paint", [&state] { editcmd::makeLivePaint(state); },
                              [&state, noDialog] { return noDialog() && editcmd::canMakeCompound(state); });
    object.items.emplace_back("Release Live Paint", "object.release_live_paint",
                              [&state] { editcmd::releaseLivePaint(state); }, onLive);
    object.items.emplace_back("Expand Live Paint", "object.expand_live_paint",
                              [&state] { editcmd::expandLivePaint(state); }, onLive);
    const struct
    {
        const char *name, *id;
        float gap;
    } kGaps[] = {{"Live Paint Gaps: None", "object.gap_none", 0.0f},
                 {"Live Paint Gaps: Small", "object.gap_small", 3.0f},
                 {"Live Paint Gaps: Medium", "object.gap_medium", 9.0f},
                 {"Live Paint Gaps: Large", "object.gap_large", 18.0f}};
    for (const auto& g : kGaps)
        object.items.emplace_back(g.name, g.id, [&state, gap = g.gap] { editcmd::setPaintGap(state, gap); }, onLive);
    object.items.push_back(MenuItem::sep());
}
} // namespace app_menus_detail
