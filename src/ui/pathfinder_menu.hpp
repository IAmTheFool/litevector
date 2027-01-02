#pragma once
#include <functional>
#include "liteui.hpp"
#include "core/input/commands.hpp"
#include "state/app_state.hpp"
#include "state/edit_commands.hpp"

// The Pathfinder menu: the boolean operations, the others, and Outline Stroke.
namespace app_menus_detail
{
inline Menu makePathfinderMenu(AppState& state, const std::function<bool()>& noDialog)
{
    Menu pathfinder{"Pathfinder", {}};
    const struct
    {
        const char* name;
        BooleanOp op;
    } kCombines[] = {{"Unite", BooleanOp::Unite},
                     {"Subtract", BooleanOp::Subtract},
                     {"Intersect", BooleanOp::Intersect},
                     {"Exclude", BooleanOp::Exclude}};
    for (const auto& c : kCombines)
        pathfinder.items.emplace_back(c.name, "pathfinder." + commands::slug(c.name), [&state, op = c.op] { editcmd::combine(state, op); },
                                      [&state, noDialog] { return noDialog() && editcmd::canMakeCompound(state); });

    pathfinder.items.push_back(MenuItem::sep());
    const struct
    {
        const char* name;
        PathfinderOp op;
    } kPathfinds[] = {{"Divide", PathfinderOp::Divide}, {"Trim", PathfinderOp::Trim},
                      {"Merge", PathfinderOp::Merge},   {"Crop", PathfinderOp::Crop},
                      {"Outline", PathfinderOp::Outline}, {"Minus Back", PathfinderOp::MinusBack}};
    for (const auto& c : kPathfinds)
        pathfinder.items.emplace_back(c.name, "pathfinder." + commands::slug(c.name), [&state, op = c.op] { editcmd::pathfind(state, op); },
                                      [&state, noDialog] { return noDialog() && editcmd::canMakeCompound(state); });

    pathfinder.items.push_back(MenuItem::sep());
    // Makes a compound shape, or changes the operation of the selected one.
    for (const auto& c : kCombines)
        pathfinder.items.emplace_back(std::string("Compound ") + c.name, "pathfinder.compound_" + commands::slug(c.name),
                                      [&state, op = c.op] { editcmd::compoundShape(state, op); },
                                      [&state, noDialog] { return noDialog() && editcmd::canCompoundShape(state); });
    pathfinder.items.emplace_back("Release Compound Shape", "pathfinder.release_compound_shape",
                                  [&state] { editcmd::releaseCompoundShape(state); },
                                  [&state, noDialog] { return noDialog() && editcmd::canExpandCompoundShape(state); });
    pathfinder.items.emplace_back("Expand Compound Shape", "pathfinder.expand_compound_shape",
                                  [&state] { editcmd::expandCompoundShape(state); },
                                  [&state, noDialog] { return noDialog() && editcmd::canExpandCompoundShape(state); });

    pathfinder.items.push_back(MenuItem::sep());
    pathfinder.items.emplace_back("Outline Stroke", "pathfinder.outline_stroke", [&state] { editcmd::outlineStroke(state); },
                                  [&state, noDialog] { return noDialog() && editcmd::canOutlineStroke(state); });
    return pathfinder;
}
} // namespace app_menus_detail
