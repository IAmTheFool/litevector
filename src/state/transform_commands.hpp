#pragma once
#include <cmath>
#include <optional>
#include <string>
#include "core/ops/selection_ops.hpp"
#include "state/app_state.hpp"

// What the Transform panel does, as functions of the state (see core/ops/transform_ops.hpp
// for the maths). Each change of the selection is one undo step.
namespace xformcmd
{
// What the fields show for the selection, or nothing when it has no editable shape.
inline std::optional<xform::Frame> frame(const AppState& s)
{
    const auto b = selops::selectionBounds(s.drawing, s.selection);
    if (!b)
        return std::nullopt;
    return xform::frameOf(*b, s.transformRef);
}

// Gives the selection this value for `field`. False when nothing changes: nothing is
// selected, the value is not usable, or it is what it already is.
inline bool apply(AppState& s, xform::Field field, double value)
{
    const auto b = selops::selectionBounds(s.drawing, s.selection);
    if (!b)
        return false;
    const xform::Frame f = xform::frameOf(*b, s.transformRef);
    const double now = field == xform::Field::X       ? f.x
                       : field == xform::Field::Y     ? f.y
                       : field == xform::Field::Width ? f.width
                       : field == xform::Field::Height ? f.height
                                                       : 0.0; // an angle is always "turn by"
    if (std::fabs(value - now) < 1e-9)
        return false;
    const auto m = xform::affineFor(*b, s.transformRef, field, value, s.transformLinked);
    if (!m)
        return false;
    s.finishTool();
    return selops::transform(s.drawing, s.selection, *m);
}

// The same for what was typed. False when it is not a number.
inline bool applyText(AppState& s, xform::Field field, const std::string& text)
{
    const auto v = xform::parseNumber(text);
    return v && apply(s, field, *v);
}

inline void setRef(AppState& s, xform::Ref r)
{
    s.transformRef = r;
    ++s.transformRevision;
}

inline void toggleLinked(AppState& s)
{
    s.transformLinked = !s.transformLinked;
    ++s.transformRevision;
}
} // namespace xformcmd
