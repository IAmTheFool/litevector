#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include "core/document/paint.hpp"
#include "core/document/shape.hpp"
#include "core/tools/tool_options.hpp"

// Whether two shapes look alike (the Magic Wand). `tolerance` is a percentage:
// of the full range for a color channel, a gradient stop's place and opacity,
// and of the reference width for a stroke width.
namespace stylematch
{
inline bool colors(Rgba8 a, Rgba8 b, int tolerance)
{
    const int reach = (tolerance * 255 + 50) / 100;
    return std::abs(a.r - b.r) <= reach && std::abs(a.g - b.g) <= reach && std::abs(a.b - b.b) <= reach &&
           std::abs(a.a - b.a) <= reach;
}

// "None" matches only "none". A gradient matches a gradient of the same kind with
// as many stops; where it is placed does not count.
inline bool paints(const std::optional<Paint>& a, const std::optional<Paint>& b, int tolerance)
{
    if (!a || !b)
        return !a && !b;
    if (a->solid() && b->solid())
        return colors(*a->solid(), *b->solid(), tolerance);
    const Gradient* g = a->gradient();
    const Gradient* h = b->gradient();
    if (!g || !h || g->kind != h->kind)
        return false;
    return std::equal(g->stops.begin(), g->stops.end(), h->stops.begin(), h->stops.end(),
                      [tolerance](const GradientStop& x, const GradientStop& y)
                      {
                          return colors(x.color, y.color, tolerance) &&
                                 std::fabs(x.offset - y.offset) * 100.0f <= static_cast<float>(tolerance) + 0.001f;
                      });
}

// Whether `s` matches `ref` in everything the options ask for. With nothing asked
// for, nothing matches.
inline bool similar(const ShapeStyle& ref, const ShapeStyle& s, const ToolOptions& o)
{
    if (!o.wandFill && !o.wandStroke && !o.wandWidth && !o.wandOpacity && !o.wandBlend)
        return false;
    if (o.wandFill && !paints(ref.fill, s.fill, o.wandTolerance))
        return false;
    if (o.wandStroke && !paints(ref.stroke, s.stroke, o.wandTolerance))
        return false;
    if (o.wandWidth)
    {
        if (ref.stroke.has_value() != s.stroke.has_value())
            return false;
        const float reach = ref.strokeWidth * static_cast<float>(o.wandTolerance) / 100.0f;
        if (ref.stroke && std::fabs(ref.strokeWidth - s.strokeWidth) > reach + 0.001f)
            return false;
    }
    if (o.wandOpacity && std::fabs(ref.opacity - s.opacity) * 100.0f > static_cast<float>(o.wandTolerance) + 0.001f)
        return false;
    return !o.wandBlend || ref.blend == s.blend;
}
} // namespace stylematch
