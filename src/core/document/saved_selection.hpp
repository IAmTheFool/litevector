#pragma once
#include <cstddef>
#include <string>
#include <vector>
#include "core/document/node_id.hpp"
#include "core/document/node_name.hpp"

// A named selection kept with the document. The ids may name nodes that have been
// deleted (undo can bring them back): whoever uses the list skips those.
struct SavedSelection
{
    std::string name;
    std::vector<NodeId> ids;

    friend bool operator==(const SavedSelection&, const SavedSelection&) = default;
};

inline constexpr std::size_t kMaxSavedSelections = 10; // what the Select menu shows

// A list a document may hold: not too long, every set named, no name twice.
inline bool savedSelectionsSane(const std::vector<SavedSelection>& sets)
{
    if (sets.size() > kMaxSavedSelections)
        return false;
    for (std::size_t i = 0; i < sets.size(); ++i)
    {
        if (sets[i].name.empty() || sets[i].name.size() > kMaxNameBytes)
            return false;
        for (std::size_t j = 0; j < i; ++j)
            if (sets[j].name == sets[i].name)
                return false;
    }
    return true;
}
