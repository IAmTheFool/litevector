#pragma once
#include <cmath>
#include <optional>
#include <string_view>
#include <utility>
#include "core/document/node.hpp"
#include "io/litevector_read_shape.hpp"
#include "io/text_numbers.hpp"

// The words that compound shapes and Live Paint add in front of a node's line.
namespace litevector::detail
{
struct GroupWords // what they say about the group that follows
{
    bool compound = false;
    std::optional<LivePaint> live;
};

inline bool readLiveColor(textnum::TokenReader& t, LiveColor& c)
{
    std::string_view word;
    std::size_t count = 0;
    if (!t.next(word) || (word != "F" && word != "E") || !t.readSize(count) || count > 1'000'000)
        return false;
    c.edge = word == "E";
    for (std::size_t i = 0; i < count; ++i)
    {
        LiveSide s;
        for (std::uint32_t* field : {&s.tag, &s.path, &s.segment, &s.side})
        {
            std::size_t v = 0;
            if (!t.readSize(v) || v > 0xFFFFFFFFu)
                return false;
            *field = static_cast<std::uint32_t>(v);
        }
        if (s.side > 3)
            return false;
        c.sides.push_back(s);
    }
    std::optional<Paint> paint;
    if (!t.readReal(c.at.x) || !t.readReal(c.at.y) || !t.readReal(c.width) || !readPaint(t, paint) || !paint)
        return false;
    c.paint = *paint;
    return std::isfinite(c.at.x) && std::isfinite(c.at.y) && c.width >= 0.0f && c.width <= kMaxStrokeWidth;
}

// `O <operation>` and `P <tag>` for a member, then `C` or `V ...` for a group.
// `word` and `kind` move on to what follows.
inline bool readGroupWords(textnum::TokenReader& t, std::string_view& word, char& kind, NodeInfo& info, GroupWords& group)
{
    const auto advance = [&]
    {
        if (!t.next(word) || word.size() != 1)
            return false;
        kind = word[0];
        return true;
    };
    if (kind == 'O')
    {
        int op = 0;
        if (!t.readInt(op) || op < 1 || op > static_cast<int>(BooleanOp::Exclude) || !advance())
            return false;
        info.op = static_cast<BooleanOp>(op);
    }
    if (kind == 'P')
    {
        std::size_t tag = 0;
        if (!t.readSize(tag) || tag == 0 || tag > 0xFFFFFFFFu || !advance())
            return false;
        info.paintTag = static_cast<std::uint32_t>(tag);
    }
    if (kind == 'C')
        group.compound = true;
    else if (kind == 'V')
    {
        LivePaint live;
        std::size_t count = 0;
        if (!t.readReal(live.gap) || !(live.gap >= 0.0f && live.gap <= kMaxPaintGap) || !t.readSize(count) ||
            count > 1'000'000)
            return false;
        for (std::size_t i = 0; i < count; ++i)
        {
            LiveColor color;
            if (!readLiveColor(t, color))
                return false;
            live.colors.push_back(std::move(color));
        }
        group.live = std::move(live);
    }
    else
        return true;
    return advance() && (kind == 'B' || kind == 'G' || kind == 'H');
}

// Marks the group those words were for; false when something else followed.
inline bool markGroup(NodeContent& content, GroupWords& words)
{
    Group* g = std::get_if<Group>(&content);
    if (!g)
        return !words.compound && !words.live;
    g->compound = words.compound;
    g->live = std::move(words.live);
    return true;
}
} // namespace litevector::detail
