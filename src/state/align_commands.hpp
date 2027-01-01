#pragma once
#include "core/ops/align_ops.hpp"
#include "state/app_state.hpp"

// Align and Distribute as functions of the state, so the Align menu, the panel
// and the tests run the same code. `can...` say whether there is enough to work
// on; the menu and the panel grey their items with them.
namespace aligncmd
{
namespace detail
{
inline std::size_t things(const AppState& s) { return s.selection.units(s.drawing.document()).size(); }
inline bool missingKey(const AppState& s) { return s.align.to == AlignTo::Key && s.selection.key() == 0; }
inline std::optional<double> gap(const AppState& s)
{
    return s.align.autoSpacing ? std::nullopt : std::optional<double>(s.align.spacing);
}
} // namespace detail

inline bool canAlign(const AppState& s) { return !s.selection.empty() && !detail::missingKey(s); }
inline bool canDistribute(const AppState& s)
{
    return !detail::missingKey(s) && detail::things(s) >= (s.align.to == AlignTo::Artboard ? 2u : 3u);
}
inline bool canDistributeSpacing(const AppState& s)
{
    const std::size_t needed = !s.align.autoSpacing || s.align.to == AlignTo::Artboard ? 2u : 3u;
    return !detail::missingKey(s) && detail::things(s) >= needed;
}

// Choosing Key Object with several things selected makes the front one the key
// (a click on another picks that one); choosing something else forgets the key.
inline void setAlignTo(AppState& s, AlignTo to)
{
    s.align.to = to;
    if (to != AlignTo::Key)
        s.selection.setKey(0);
    else if (const auto items = orderedItems(s.drawing.document(), s.selection.ids());
             s.selection.key() == 0 && !items.empty())
        s.selection.setKey(items.back());
}

// A typed gap turns Auto off.
inline void setSpacing(AppState& s, double gap)
{
    s.align.spacing = gap;
    s.align.autoSpacing = false;
}
inline void toggleAutoSpacing(AppState& s) { s.align.autoSpacing = !s.align.autoSpacing; }

inline void align(AppState& s, Alignment how)
{
    alignops::align(s.drawing, s.selection, how, s.activeArtboard(), s.align.to, s.previewBounds);
}
inline void distribute(AppState& s, Alignment how)
{
    alignops::distribute(s.drawing, s.selection, how, s.activeArtboard(), s.align.to, s.previewBounds);
}
inline void distributeSpacing(AppState& s, Axis axis)
{
    alignops::distributeSpacing(s.drawing, s.selection, axis, detail::gap(s), s.activeArtboard(), s.align.to, s.previewBounds);
}
} // namespace aligncmd
