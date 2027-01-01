#pragma once
// The artboard "panel": the options bar's content while the Artboard tool is
// chosen. Which artboard is active, and what can be done with it.

#include <string>
#include "liteui.hpp"
#include "state/artboard_commands.hpp"
#include "ui/widgets/button.hpp"

inline View makeArtboardOptions(AppState& state)
{
    const Color off{62, 62, 68}, hover{85, 85, 92};
    View group;
    group.style.direction = FlexDirection::Row;
    group.style.alignItems = Align::Center;
    group.style.gap = 8;
    group.style.flexShrink = 0;
    group.style.display = [&state] { return state.activeTool == ToolId::Artboard ? Display::Flex : Display::None; };

    const auto button = [&](const std::string& label, auto action)
    {
        group.addChild(makeButton(label, off, hover, [&state, action](PointerEvent&)
                                  {
                                      if (!state.overlays().dialogOpen())
                                          action();
                                  }));
    };
    button("<", [&state] { artboardcmd::step(state, -1); });
    Text position;
    position.label = std::function<std::string()>([&state] { return artboardcmd::positionText(state); });
    position.fontSize = 13;
    position.color = Color{220, 220, 225};
    group.addChild(std::move(position));
    button(">", [&state] { artboardcmd::step(state, 1); });
    group.addChild(makeButton([&state] { return state.currentArtboard().name; }, off, hover,
                              [&state](PointerEvent&)
                              {
                                  if (state.overlays().dialogOpen())
                                      return;
                                  state.renameArtboard = true;
                                  state.namingSelection = false;
                                  state.openOverlay(Overlay::RenameDialog);
                              }));
    button("New", [&state] { artboardcmd::add(state); });
    button("Delete", [&state] { artboardcmd::remove(state); });
    button("Fit all", [&state] { state.fitAllArtboards(); });
    return group;
}
