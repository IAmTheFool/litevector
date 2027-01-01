#pragma once
#include <cstddef>
#include <map>
#include <ostream>
#include <vector>
#include "core/document/document.hpp"
#include "io/text_numbers.hpp"

// The saved selections section of a .litevector file.
namespace litevector
{
namespace detail
{
// The number each node under `id` has in the file (see litevector_file.hpp).
inline void numberNodes(const Document& doc, NodeId id, std::map<NodeId, std::size_t>& numbers)
{
    const Node* n = findNode(doc, id);
    if (!n)
        return;
    numbers.emplace(id, numbers.size() + 1);
    for (const NodeId child : n->children)
        numberNodes(doc, child, numbers);
}

// N <count>, then per set its name, how many nodes, and their numbers. Deleted
// nodes are not written. `putName(out, name)` writes a name.
template <class PutName>
void putSavedSelections(std::ostream& out, const Document& doc, PutName putName)
{
    std::map<NodeId, std::size_t> numbers;
    numberNodes(doc, doc.root, numbers);
    out.write("N ", 2);
    textnum::putSize(out, doc.savedSelections.size());
    out.put('\n');
    for (const SavedSelection& set : doc.savedSelections)
    {
        std::vector<std::size_t> live;
        for (const NodeId id : set.ids)
            if (const auto at = numbers.find(id); at != numbers.end())
                live.push_back(at->second);
        putName(out, set.name);
        out.put(' ');
        textnum::putSize(out, live.size());
        for (const std::size_t number : live)
        {
            out.put(' ');
            textnum::putSize(out, number);
        }
        out.put('\n');
    }
}
} // namespace detail
} // namespace litevector
