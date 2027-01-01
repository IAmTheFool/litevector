#pragma once
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>
#include "core/document/guide.hpp"
#include "core/document/saved_selection.hpp"
#include "core/document/swatches.hpp"
#include "io/litevector_read_shape.hpp"
#include "io/text_numbers.hpp"

// The optional sections after the last layer of a .litevector file.
namespace litevector
{
namespace detail
{
// The guides after their word "G": the count, then each one.
inline bool readGuides(textnum::TokenReader& t, std::vector<Guide>& guides)
{
    std::size_t count = 0;
    if (!t.readSize(count) || count < 1 || count > kMaxGuides)
        return false;
    std::string_view word;
    for (std::size_t i = 0; i < count; ++i)
    {
        Guide g;
        if (!t.next(word) || (word != "V" && word != "H"))
            return false;
        g.vertical = word == "V"; // before the next read: `word` points into the reader's buffer
        if (!t.readReal(g.pos) || !guideSane(g))
            return false;
        guides.push_back(g);
    }
    return true;
}

// The swatches after their word "W": the count, then each paint.
inline bool readSwatches(textnum::TokenReader& t, std::vector<Paint>& swatches)
{
    std::size_t count = 0;
    if (!t.readSize(count) || count < 1 || count > kMaxSwatches)
        return false;
    for (std::size_t i = 0; i < count; ++i)
    {
        std::optional<Paint> p;
        if (!readPaint(t, p) || !p)
            return false;
        swatches.push_back(std::move(*p));
    }
    return swatchesSane(swatches);
}

// The saved selections after their word "N". `last` is the highest node number
// in the file; `readName(t, name)` reads a name.
template <class ReadName>
bool readSavedSelections(textnum::TokenReader& t, std::vector<SavedSelection>& sets, NodeId last, ReadName readName)
{
    std::size_t count = 0;
    if (!t.readSize(count) || count < 1 || count > kMaxSavedSelections)
        return false;
    for (std::size_t i = 0; i < count; ++i)
    {
        SavedSelection set;
        std::size_t members = 0;
        if (!readName(t, set.name) || !t.readSize(members) || members > last)
            return false;
        for (std::size_t m = 0; m < members; ++m)
        {
            std::size_t number = 0;
            if (!t.readSize(number) || number < 2 || number > last)
                return false;
            set.ids.push_back(static_cast<NodeId>(number));
        }
        sets.push_back(std::move(set));
    }
    return savedSelectionsSane(sets);
}

// The optional sections after the last layer (see writeDocument): the guides,
// the swatches and the saved selections, in that order, each at most once.
template <class ReadName>
bool readSections(textnum::TokenReader& t, std::vector<Guide>& guides, std::vector<Paint>& swatches,
                  std::vector<SavedSelection>& sets, NodeId last, ReadName readName)
{
    int done = 0; // the place in the order of the last section read
    std::string_view word;
    while (!t.atEnd())
    {
        if (!t.next(word))
            return false;
        if (word == "G" && done < 1)
        {
            done = 1;
            if (!readGuides(t, guides))
                return false;
        }
        else if (word == "W" && done < 2)
        {
            done = 2;
            if (!readSwatches(t, swatches))
                return false;
        }
        else if (word == "N" && done < 3)
        {
            done = 3;
            if (!readSavedSelections(t, sets, last, readName))
                return false;
        }
        else
            return false;
    }
    return true;
}
} // namespace detail
} // namespace litevector
