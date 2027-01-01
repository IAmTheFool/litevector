#pragma once
#include "core/input/commands.hpp"
#include "state/align_commands.hpp"
#include "ui/widgets/menu_model.hpp"

// The Align menu below its six alignments: the distributions and Align To.
namespace app_menus_detail
{
template <class NoDialog>
void addDistribute(Menu& menu, AppState& state, NoDialog noDialog)
{
    const auto add = [&menu](const char* name, auto run, auto enabled)
    { menu.items.emplace_back(name, "align." + commands::slug(name), std::move(run), std::move(enabled)); };

    menu.items.push_back(MenuItem::sep());
    const struct
    {
        const char* name;
        Alignment how;
    } kDistributes[] = {{"Distribute Left", Alignment::Left},     {"Distribute Horizontal Center", Alignment::HCenter},
                        {"Distribute Right", Alignment::Right},   {"Distribute Top", Alignment::Top},
                        {"Distribute Vertical Center", Alignment::VCenter}, {"Distribute Bottom", Alignment::Bottom}};
    for (const auto& item : kDistributes)
        add(item.name, [&state, how = item.how] { aligncmd::distribute(state, how); },
            [&state, noDialog] { return noDialog() && aligncmd::canDistribute(state); });
    const auto canSpace = [&state, noDialog] { return noDialog() && aligncmd::canDistributeSpacing(state); };
    add("Distribute Horizontal Spacing", [&state] { aligncmd::distributeSpacing(state, Axis::Horizontal); }, canSpace);
    add("Distribute Vertical Spacing", [&state] { aligncmd::distributeSpacing(state, Axis::Vertical); }, canSpace);

    menu.items.push_back(MenuItem::sep());
    const struct
    {
        const char* name;
        const char* id;
        AlignTo to;
    } kTargets[] = {{"Align to Selection", "align.to_selection", AlignTo::Selection},
                    {"Align to Artboard", "align.to_artboard", AlignTo::Artboard},
                    {"Align to Key Object", "align.to_key_object", AlignTo::Key}};
    for (const auto& t : kTargets)
        menu.items.emplace_back(t.name, t.id, [&state, to = t.to] { aligncmd::setAlignTo(state, to); }, noDialog,
                                [&state, to = t.to] { return state.align.to == to; });
}
} // namespace app_menus_detail
