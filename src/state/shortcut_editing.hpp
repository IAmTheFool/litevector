#pragma once
// The Keyboard Shortcuts dialog's part of the state: a row is picked, the next
// key pressed becomes its shortcut.
#include <string>
#include "state/app_state.hpp"

namespace shortcutcmd
{
inline void open(AppState& s)
{
    s.recordingCommand.clear();
    s.shortcutMessage.clear();
    s.openOverlay(Overlay::Shortcuts);
}

inline bool recording(const AppState& s) { return s.overlays().isOpen(Overlay::Shortcuts) && !s.recordingCommand.empty(); }

// The key for the picked command. An empty chord takes its key away.
inline void record(AppState& s, const Chord& chord)
{
    const std::string id = s.recordingCommand;
    s.recordingCommand.clear();
    s.shortcutMessage.clear();
    const std::string loser = s.keys.assign(id, chord);
    if (const commands::Command* c = commands::find(loser))
        s.shortcutMessage = chord.text() + " was taken from " + c->title;
}

inline void cancel(AppState& s) { s.recordingCommand.clear(); }
} // namespace shortcutcmd
