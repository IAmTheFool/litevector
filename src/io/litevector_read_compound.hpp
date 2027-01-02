#pragma once
#include <string_view>
#include "core/document/node.hpp"
#include "io/text_numbers.hpp"

// The words a compound shape adds in front of a node's line.
namespace litevector::detail
{
// `O <operation>` for a member, then `C` for a compound group. `word` and `kind`
// move on to what follows.
inline bool readCompoundWords(textnum::TokenReader& t, std::string_view& word, char& kind, NodeInfo& info, bool& compound)
{
    if (kind == 'O')
    {
        int op = 0;
        if (!t.readInt(op) || op < 1 || op > static_cast<int>(BooleanOp::Exclude) || !t.next(word) || word.size() != 1)
            return false;
        info.op = static_cast<BooleanOp>(op);
        kind = word[0];
    }
    compound = kind == 'C';
    if (!compound)
        return true;
    if (!t.next(word) || word.size() != 1 || (word[0] != 'B' && word[0] != 'G' && word[0] != 'H'))
        return false;
    kind = word[0];
    return true;
}

// Marks the group that followed a `C`; false when something else did.
inline bool markCompound(NodeContent& content, bool compound)
{
    if (Group* g = std::get_if<Group>(&content))
        g->compound = compound;
    else
        return !compound;
    return true;
}
} // namespace litevector::detail
