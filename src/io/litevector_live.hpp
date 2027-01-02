#pragma once
#include <optional>
#include <ostream>
#include "core/document/live_shape.hpp"
#include "io/text_numbers.hpp"

// What a shape was drawn as, in the .litevector format (docs/file-format.md):
// 0 for a shape that is only a path; otherwise a record number and eleven
// numbers (width height radius count innerPercent, then the placement
// a b c d e f), followed by what only that record has.
namespace litevector::detail
{
// Record numbers 1 to 3 are the LiveKind of the same number. A rectangle whose
// corners differ, or are not round, is record 5. Never renumber.
inline constexpr int kLiveRect = 1, kLiveEllipse = 4, kLiveCorners = 5;

inline void putLive(std::ostream& out, const std::optional<LiveShape>& live)
{
    if (!live)
    {
        out.put('0');
        return;
    }
    const auto real = [&out](double v)
    {
        out.put(' ');
        textnum::putReal(out, v);
    };
    const auto whole = [&out](int v)
    {
        out.put(' ');
        textnum::putInt(out, v);
    };
    const bool corners = live->kind == LiveKind::Rect && !plainCorners(live->corners);
    textnum::putInt(out, corners ? kLiveCorners : static_cast<int>(live->kind));
    real(live->width);
    real(live->height);
    real(corners || live->kind != LiveKind::Rect ? 0.0 : live->corners[0].radius);
    whole(live->count);
    whole(live->innerPercent);
    for (double v : {live->placement.a, live->placement.b, live->placement.c, live->placement.d, live->placement.e, live->placement.f})
        real(v);
    if (live->kind == LiveKind::Ellipse)
    {
        real(live->pieStart);
        real(live->pieEnd);
    }
    if (corners)
        for (const shape::Corner& c : live->corners)
        {
            real(c.radius);
            whole(static_cast<int>(c.type) + 1); // 1 to 3 in the file
        }
}

// A record this version does not know, or numbers a document cannot hold,
// refuse the file.
inline bool readLive(textnum::TokenReader& t, std::optional<LiveShape>& live)
{
    int record = 0;
    if (!t.readInt(record) || record < 0 || record > kLiveCorners)
        return false;
    if (record == 0)
        return true;
    LiveShape l;
    l.kind = record == kLiveCorners ? LiveKind::Rect : static_cast<LiveKind>(record);
    Affine& m = l.placement;
    double radius = 0;
    if (!t.readReal(l.width) || !t.readReal(l.height) || !t.readReal(radius) || !t.readInt(l.count) ||
        !t.readInt(l.innerPercent) || !t.readReal(m.a) || !t.readReal(m.b) || !t.readReal(m.c) || !t.readReal(m.d) ||
        !t.readReal(m.e) || !t.readReal(m.f) || radius < 0)
        return false;
    if (record == kLiveEllipse && (!t.readReal(l.pieStart) || !t.readReal(l.pieEnd)))
        return false;
    if (record == kLiveRect)
        l.corners = uniformCorners(radius);
    if (record == kLiveCorners)
        for (shape::Corner& c : l.corners)
        {
            int type = 0;
            if (!t.readReal(c.radius) || !t.readInt(type) || type < 1 || type > 3)
                return false;
            c.type = static_cast<shape::CornerType>(type - 1);
        }
    if (!liveSane(l))
        return false;
    live = l;
    return true;
}
} // namespace litevector::detail
