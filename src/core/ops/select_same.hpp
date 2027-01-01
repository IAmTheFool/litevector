#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
#include "core/document/clip.hpp"
#include "core/document/drawing.hpp"
#include "core/document/scope.hpp"
#include "core/document/selection.hpp"
#include "core/ops/style_match.hpp"

// Select > Same and Select > Inverse.
namespace selops
{
enum class SameBy : std::uint8_t
{
    Fill,
    Stroke,
    StrokeWidth,
    Opacity,
    Blend,
    Type, // text, compound path or path
};

inline int shapeType(const Shape& s) { return s.text.has_value() ? 2 : s.subpaths.size() > 1 ? 1 : 0; }

// Whether two shapes are exactly alike in this one way.
inline bool sameBy(SameBy by, const Shape& a, const Shape& b)
{
    if (by == SameBy::Type)
        return shapeType(a) == shapeType(b);
    ToolOptions only;
    only.wandTolerance = 0;
    only.wandFill = by == SameBy::Fill;
    only.wandStroke = by == SameBy::Stroke;
    only.wandWidth = by == SameBy::StrokeWidth;
    only.wandOpacity = by == SameBy::Opacity;
    only.wandBlend = by == SameBy::Blend;
    return stylematch::similar(a.style, b.style, only);
}

// Selects every shape that is like any of the selected ones. Hidden and locked
// shapes, clip masks and shapes outside the isolation root are left.
inline void selectSame(const Drawing& d, Selection& sel, SameBy by, NodeId isolationRoot = 0)
{
    std::vector<Shape> wanted;
    for (const NodeId id : sel.shapeIds(d.document()))
        if (const Shape* s = d.find(id))
            wanted.push_back(*s);
    if (wanted.empty())
        return;
    std::vector<NodeId> ids;
    for (const Shape& s : d.shapes())
    {
        if (!isSelectable(d.document(), s.id, isolationRoot))
            continue;
        const bool picked = sel.covers(d.document(), s.id);
        if (picked || (!isClipMask(d.document(), s.id) &&
                       std::any_of(wanted.begin(), wanted.end(), [&](const Shape& w) { return sameBy(by, w, s); })))
            ids.push_back(s.id);
    }
    sel.set(ids);
}

// Selects what is not selected: whole groups where none of the group is selected,
// else the shapes of the group that are not.
inline void selectInverse(const Drawing& d, Selection& sel, NodeId isolationRoot = 0)
{
    const Document& doc = d.document();
    std::vector<NodeId> partly; // the units that hold something selected
    for (const Shape& s : d.shapes())
        if (sel.covers(doc, s.id))
            partly.push_back(selectionUnit(doc, s.id, isolationRoot));
    std::vector<NodeId> ids;
    for (const Shape& s : d.shapes())
    {
        if (!isSelectable(doc, s.id, isolationRoot) || sel.covers(doc, s.id))
            continue;
        const NodeId unit = selectionUnit(doc, s.id, isolationRoot);
        if (unit != 0)
            ids.push_back(std::find(partly.begin(), partly.end(), unit) == partly.end() ? unit : s.id);
    }
    sel.set(ids);
}
} // namespace selops
