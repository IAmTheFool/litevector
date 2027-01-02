#pragma once
// The words before a node's line in the .litevector format that set its style:
// "B <mode>", a blend mode other than Normal, then
// "A <start> <end> <startScale> <endScale> <tip>", a shape's arrowheads, then
// "W <count> (<at> <left> <right>)...", its width profile.
#include <ostream>
#include <string_view>
#include "core/document/shape.hpp"
#include "io/text_numbers.hpp"

namespace litevector::detail
{
inline void putArrowWords(std::ostream& out, const ShapeStyle& st)
{
    if (st.startArrow == Arrowhead::None && st.endArrow == Arrowhead::None)
        return;
    out.write("A ", 2);
    textnum::putInt(out, static_cast<int>(st.startArrow));
    out.put(' ');
    textnum::putInt(out, static_cast<int>(st.endArrow));
    out.put(' ');
    textnum::putReal(out, st.startArrowScale);
    out.put(' ');
    textnum::putReal(out, st.endArrowScale);
    out.put(' ');
    textnum::putInt(out, static_cast<int>(st.arrowTip));
    out.put(' ');
}

inline void putWidthWords(std::ostream& out, const WidthProfile& widths)
{
    if (widths.empty())
        return;
    out.write("W ", 2);
    textnum::putInt(out, static_cast<int>(widths.size()));
    out.put(' ');
    for (const WidthPoint& w : widths)
        for (const float v : {w.at, w.left, w.right})
        {
            textnum::putReal(out, v);
            out.put(' ');
        }
}

inline bool readWidths(textnum::TokenReader& t, WidthProfile& out)
{
    int count = 0;
    if (!t.readInt(count) || count < 1 || count > static_cast<int>(kMaxWidthPoints))
        return false;
    out.resize(static_cast<std::size_t>(count));
    for (WidthPoint& w : out)
        if (!t.readReal(w.at) || !t.readReal(w.left) || !t.readReal(w.right))
            return false;
    return width::valid(out);
}

// Reads the B, A and W words if `kind` is at one, into `blend` and `st`, and moves
// `word` and `kind` on to what follows them.
inline bool readStyleWords(textnum::TokenReader& t, std::string_view& word, char& kind, int& blend, ShapeStyle& st)
{
    if (kind == 'B') // the blend mode of the shape or group that follows
    {
        if (!t.readInt(blend) || blend < 1 || blend >= kBlendModeCount || !t.next(word) || word.size() != 1)
            return false;
        kind = word[0];
        if (std::string_view("SMGHTFAW").find(kind) == std::string_view::npos)
            return false;
    }
    const auto shapeWord = [](char k) { return k == 'S' || k == 'M' || k == 'T' || k == 'F'; };
    const auto widths = [&]
    { return readWidths(t, st.widths) && t.next(word) && word.size() == 1 && shapeWord(kind = word[0]); };
    if (kind == 'W')
        return widths();
    if (kind != 'A')
        return true;
    int start = 0, end = 0, tip = 0;
    if (!t.readInt(start) || !t.readInt(end) || !t.readReal(st.startArrowScale) || !t.readReal(st.endArrowScale) ||
        !t.readInt(tip))
        return false;
    const auto known = [](int v) { return v >= 0 && v < kArrowheadCount; };
    const auto inRange = [](float v) { return v >= kMinArrowScale && v <= kMaxArrowScale; };
    if (!known(start) || !known(end) || tip < 0 || tip > 1 || !inRange(st.startArrowScale) ||
        !inRange(st.endArrowScale) || !t.next(word) || word.size() != 1)
        return false;
    st.startArrow = static_cast<Arrowhead>(start);
    st.endArrow = static_cast<Arrowhead>(end);
    st.arrowTip = static_cast<ArrowTip>(tip);
    kind = word[0];
    return kind == 'W' ? widths() : shapeWord(kind);
}

inline void copyArrows(const ShapeStyle& from, ShapeStyle& to)
{
    to.startArrow = from.startArrow;
    to.endArrow = from.endArrow;
    to.startArrowScale = from.startArrowScale;
    to.endArrowScale = from.endArrowScale;
    to.arrowTip = from.arrowTip;
    to.widths = from.widths;
}
} // namespace litevector::detail
