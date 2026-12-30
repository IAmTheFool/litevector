#pragma once
// What the Artboard tool's options bar, the Delete key and the rename dialog do.

#include <cstddef>
#include <string>
#include <utility>
#include <vector>
#include "state/app_state.hpp"

namespace artboardcmd
{
inline std::size_t count(const AppState& s) { return s.drawing.document().artboards.size(); }

// A new artboard of the active one's size, to the right of everything.
inline void add(AppState& s)
{
    std::vector<Artboard> list = s.drawing.document().artboards;
    if (list.size() >= kMaxArtboards)
        return;
    list.push_back(artboardBeside(s.drawing.document(), s.currentArtboard()));
    s.drawing.setArtboards(std::move(list));
    s.showArtboard(count(s) - 1);
}

inline bool canRemove(const AppState& s) { return count(s) > 1; }

// The artwork stays.
inline void remove(AppState& s)
{
    if (!canRemove(s))
        return;
    std::vector<Artboard> list = s.drawing.document().artboards;
    const std::size_t index = s.activeArtboard();
    list.erase(list.begin() + static_cast<std::ptrdiff_t>(index));
    s.drawing.setArtboards(std::move(list));
    s.scope.artboard = index > 0 ? index - 1 : 0;
}

// The next (+1) or previous (-1) artboard, round the list.
inline void step(AppState& s, int by)
{
    const std::size_t n = count(s);
    s.showArtboard((s.activeArtboard() + (by < 0 ? n - 1 : 1)) % n);
}

inline void rename(AppState& s, const std::string& name)
{
    if (!validArtboardName(name))
        return;
    std::vector<Artboard> list = s.drawing.document().artboards;
    list[s.activeArtboard()].name = name;
    s.drawing.setArtboards(std::move(list));
}

// "2 / 3".
inline std::string positionText(const AppState& s)
{
    return std::to_string(s.activeArtboard() + 1) + " / " + std::to_string(count(s));
}
} // namespace artboardcmd
