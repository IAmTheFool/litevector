#pragma once
#include <algorithm>
#include "state/style_editing.hpp"

// The Stroke controls beyond width, cap, join and the first dash and gap. Like
// the rest of styleedit, each changes new shapes and the selection.
namespace styleedit
{
// Dash and gap by position: 0 is the first dash, 1 the first gap, up to 5.
inline float& dashSlot(ShapeStyle& s, int i)
{
    float* const slots[] = {&s.dash, &s.gap, &s.dash2, &s.gap2, &s.dash3, &s.gap3};
    return *slots[std::clamp(i, 0, 5)];
}

inline void setDashSlot(DocumentSession& doc, ToolState& tools, int i, float v)
{
    apply(doc, tools, [i, v](ShapeStyle& s) { dashSlot(s, i) = clampDash(v); });
}
inline void setDashOffset(DocumentSession& doc, ToolState& tools, float v)
{
    apply(doc, tools, [v](ShapeStyle& s) { s.dashOffset = std::clamp(v, 0.0f, kMaxDashOffset); });
}
inline void setAlign(DocumentSession& doc, ToolState& tools, StrokeAlign a)
{
    apply(doc, tools, [a](ShapeStyle& s) { s.align = a; });
}
inline void setFitDashes(DocumentSession& doc, ToolState& tools, bool fit)
{
    apply(doc, tools, [fit](ShapeStyle& s) { s.fitDashes = fit; });
}
} // namespace styleedit
