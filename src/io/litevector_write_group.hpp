#pragma once
#include <cstdint>
#include <optional>
#include <ostream>
#include "core/document/node.hpp"
#include "io/text_numbers.hpp"

namespace litevector::detail
{
// P <tag> for a Live Paint member; V <gap> <count> and the colors for its group.
template <class PutPaint>
void putLivePaintWords(std::ostream& out, const Node& n, const Group* group, PutPaint putPaint)
{
    const auto word = [&](char w) { out.put(w), out.put(' '); };
    const auto whole = [&](std::uint32_t v) { textnum::putSize(out, v), out.put(' '); };
    const auto real = [&](auto v) { textnum::putReal(out, v), out.put(' '); };
    if (n.info.paintTag != 0)
        word('P'), whole(n.info.paintTag);
    if (!group || !group->live)
        return;
    word('V');
    real(group->live->gap);
    textnum::putSize(out, group->live->colors.size());
    out.put(' ');
    for (const LiveColor& c : group->live->colors)
    {
        word(c.edge ? 'E' : 'F');
        textnum::putSize(out, c.sides.size());
        out.put(' ');
        for (const LiveSide& s : c.sides)
            whole(s.tag), whole(s.path), whole(s.segment), whole(s.side);
        real(c.at.x), real(c.at.y), real(c.width);
        putPaint(std::optional<Paint>(c.paint));
        out.put(' ');
    }
}
} // namespace litevector::detail
