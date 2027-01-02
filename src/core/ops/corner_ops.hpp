#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/structure_ops.hpp"

// The corner widgets of the Direct Selection tool: where they are, shared by the
// tool (to pick them) and the canvas (to draw them).
namespace cornerops
{
inline constexpr double kWidgetInset = 14.0; // screen units from a sharp corner
inline constexpr double kSmallestSide = 24.0; // screen units: no widget on a shorter side

struct Widget
{
    AnchorRef anchor;
    Point at;                    // in the document
    livecorner::Corner corner;
};

// One per corner of the selected shapes that can be edited; of a shape with
// selected anchors, only theirs. Text keeps its letters as typed: none there.
inline std::vector<Widget> widgets(const Drawing& d, const Selection& sel, double pxScale)
{
    std::vector<Widget> out;
    if (!(pxScale > 0))
        return out;
    for (NodeId id : structure::editableShapes(d.document(), sel.shapeIds(d.document())))
    {
        const Shape* s = d.find(id);
        if (!s || isText(*s))
            continue;
        const bool chosen = std::any_of(sel.anchors().begin(), sel.anchors().end(), [id](const AnchorRef& a) { return a.shape == id; });
        for (std::size_t sp = 0; sp < s->subpaths.size(); ++sp)
            for (const livecorner::Corner& c : livecorner::corners(s->subpaths[sp]))
            {
                const AnchorRef ref{id, sp, c.index};
                const double side = c.maxRadius * std::tan(c.turn / 2);
                if ((chosen && !sel.hasAnchor(ref)) || (c.radius <= 0 && side * pxScale < kSmallestSide))
                    continue;
                const double reach = kWidgetInset / pxScale + c.radius / std::max(std::cos(c.turn / 2), 0.1);
                out.push_back(Widget{ref, c.vertex + c.inward * reach, c});
            }
    }
    return out;
}
} // namespace cornerops
