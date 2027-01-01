#pragma once
#include <cmath>
#include <optional>
#include <vector>
#include "core/ops/selection_ops.hpp"
#include "state/app_state.hpp"

// What the Transform panel does, as functions of the state (see core/ops/transform_ops.hpp
// for the maths). Each change of the selection is one undo step.
namespace xformcmd
{
// What the fields show for the selection, or nothing when it has no editable shape.
inline std::optional<xform::Frame> frame(const AppState& s)
{
    const auto b = selops::selectionBounds(s.drawing, s.selection, s.previewBounds);
    if (!b)
        return std::nullopt;
    return xform::frameOf(*b, s.transformRef);
}

// Gives the selection this value for `field`. False when nothing changes: nothing is
// selected, the value is not usable, or it is what it already is.
inline bool apply(AppState& s, xform::Field field, double value)
{
    const auto box = selops::selectionBox(s.drawing, s.selection, s.previewBounds);
    if (!box)
        return false;
    const Bounds* b = &box->visible;
    const xform::Frame f = xform::frameOf(*b, s.transformRef);
    const double now = field == xform::Field::X       ? f.x
                       : field == xform::Field::Y     ? f.y
                       : field == xform::Field::Width ? f.width
                       : field == xform::Field::Height ? f.height
                                                       : 0.0; // an angle is always "turn by"
    if (std::fabs(value - now) < 1e-9)
        return false;
    auto m = xform::affineFor(*b, s.transformRef, field, value, s.transformLinked);
    if (!m)
        return false;
    m = fitToVisible(*box, *m, s.scaleStrokes);
    s.finishTool();
    if (!selops::transform(s.drawing, s.selection, *m, s.scaleStrokes))
        return false;
    s.lastTransform = xform::Repeat{*m, false};
    return true;
}

// Scrubbing a field: many values, one undo step. Each value is applied to the shapes
// as they were when the drag began, so an angle is the whole turn, not one more.
struct Drag
{
    ObjectBox box;
    std::vector<Shape> start;
    mutable std::optional<Affine> applied = std::nullopt; // the last value taken
};

// Opens the drawing's edit session. Nothing when there is nothing to transform.
inline std::optional<Drag> beginDrag(AppState& s)
{
    s.finishTool();
    const auto b = selops::selectionBox(s.drawing, s.selection, s.previewBounds);
    if (!b)
        return std::nullopt;
    Drag drag{*b, selops::selectedShapes(s.drawing, s.selection)};
    std::vector<NodeId> ids;
    for (const Shape& shape : drag.start)
        ids.push_back(shape.id);
    s.drawing.beginEdit(ids);
    return drag;
}

// A value the field cannot take (a width of 0) leaves the shapes as they are.
inline void dragTo(AppState& s, const Drag& drag, xform::Field field, double value)
{
    auto m = xform::affineFor(drag.box.visible, s.transformRef, field, value, s.transformLinked);
    if (!m)
        return;
    m = fitToVisible(drag.box, *m, s.scaleStrokes);
    drag.applied = *m;
    for (Shape shape : drag.start)
    {
        transformShape(shape, *m, s.scaleStrokes);
        s.drawing.editShape(shape);
    }
}

inline void endDrag(AppState& s, const Drag* drag = nullptr)
{
    if (s.drawing.commitEdit() && drag && drag->applied)
        s.lastTransform = xform::Repeat{*drag->applied, false};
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
