#pragma once
#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>
#include "core/document/saved_selection.hpp"
#include "core/ops/select_same.hpp"
#include "state/app_state.hpp"

// The Select menu: Same, Inverse and the named selections. Saving and deleting a
// name is one undo step each and is saved with the file; selecting is not.
namespace selectcmd
{
inline void same(AppState& s, selops::SameBy by)
{
    selops::selectSame(s.drawing, s.selection, by, s.scope.isolation(s.drawing.document()));
}

inline void inverse(AppState& s)
{
    selops::selectInverse(s.drawing, s.selection, s.scope.isolation(s.drawing.document()));
}

inline const std::vector<SavedSelection>& saved(const AppState& s) { return s.drawing.document().savedSelections; }

// Whether the selection can be saved under a new name.
inline bool canSave(const AppState& s) { return !s.selection.empty() && saved(s).size() < kMaxSavedSelections; }

// The name the dialog starts with: the first "Selection N" that is free.
inline std::string suggestedName(const AppState& s)
{
    for (std::size_t n = 1;; ++n)
    {
        std::string name = "Selection " + std::to_string(n);
        if (std::none_of(saved(s).begin(), saved(s).end(), [&](const SavedSelection& x) { return x.name == name; }))
            return name;
    }
}

// Keeps the selection under the name, in place of a set already called that.
inline bool save(AppState& s, const std::string& typed)
{
    const std::string name = cleanName(typed);
    if (name.find_first_not_of(' ') == std::string::npos || s.selection.empty())
        return false;
    auto sets = saved(s);
    const auto at = std::find_if(sets.begin(), sets.end(), [&](const SavedSelection& x) { return x.name == name; });
    if (at != sets.end())
        at->ids = s.selection.ids();
    else
        sets.push_back({name, s.selection.ids()});
    return s.drawing.setSavedSelections(sets);
}

// Selects what is left of a saved set: not what was deleted, is hidden or locked,
// or lies outside the isolation root.
inline void recall(AppState& s, std::size_t index)
{
    if (index >= saved(s).size())
        return;
    const Document& doc = s.drawing.document();
    const NodeId root = s.scope.isolation(doc);
    std::vector<NodeId> ids;
    for (const NodeId id : saved(s)[index].ids)
    {
        const std::vector<NodeId> shapes = editableShapesUnder(doc, id);
        if (!shapes.empty() && std::all_of(shapes.begin(), shapes.end(), [&](NodeId n) { return isSelectable(doc, n, root); }))
            ids.push_back(id);
    }
    s.selection.set(ids);
}

// The saved set that holds exactly what is selected, if any.
inline std::optional<std::size_t> current(const AppState& s)
{
    const std::vector<NodeId> ids = s.selection.ids(); // in id order
    for (std::size_t i = 0; i < saved(s).size(); ++i)
    {
        std::vector<NodeId> held = saved(s)[i].ids;
        std::sort(held.begin(), held.end());
        if (!ids.empty() && held == ids)
            return i;
    }
    return std::nullopt;
}

inline bool removeCurrent(AppState& s)
{
    const auto at = current(s);
    if (!at)
        return false;
    auto sets = saved(s);
    sets.erase(sets.begin() + static_cast<std::ptrdiff_t>(*at));
    return s.drawing.setSavedSelections(sets);
}
} // namespace selectcmd
