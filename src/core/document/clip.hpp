#pragma once
#include <vector>
#include "core/document/compound_shape.hpp"
#include "core/document/live_paint_result.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/scope.hpp"

// Clipping masks. A group with a shape marked `clipping` among its own children
// shows its other members only inside that shape, the mask. The mask's own paint
// is kept but not drawn. Should there be several, the bottom one is the mask.

// The mask of this group, or null when it does not clip.
inline const Shape* clipMaskOf(const Document& doc, const Node& group)
{
    if (!isGroup(group.content))
        return nullptr;
    for (NodeId c : group.children)
        if (const Shape* s = findShape(doc, c); s && s->clipping)
            return s;
    return nullptr;
}

// Whether this shape is the mask of the group it is in.
inline bool isClipMask(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    const Node* parent = n ? findNode(doc, n->parent) : nullptr;
    const Shape* mask = parent ? clipMaskOf(doc, *parent) : nullptr;
    return mask && mask->id == id;
}

// Whether the point shows through every mask above the shape. A hidden mask cuts
// nothing away.
inline bool insideClips(const Document& doc, NodeId id, Point p)
{
    const Node* n = findNode(doc, id);
    for (n = n ? findNode(doc, n->parent) : nullptr; n; n = findNode(doc, n->parent))
        if (const Shape* mask = clipMaskOf(doc, *n); mask && mask->id != id && isVisible(doc, mask->id) &&
                                                     !pathsContain(outlinePaths(*mask).inExpression(), mask->fillRule, p))
            return false;
    return true;
}

// One step of painting the picture, bottom first: a shape to draw, the start or
// end of what a mask cuts, or of a layer: something painted as one picture, then
// faded and blended into what is under it. `shape` is set for a Shape and (the
// mask) a ClipBegin, `opacity` and `blend` for a LayerBegin. A shape's own blend
// mode is in its style and has no layer steps.
struct PaintStep
{
    enum class Kind
    {
        Shape,
        ClipBegin,
        ClipEnd,
        LayerBegin,
        LayerEnd,
    };
    Kind kind = Kind::Shape;
    const ::Shape* shape = nullptr;
    float opacity = 1.0f;
    BlendMode blend = BlendMode::Normal;
    bool dimmed = false; // a Shape on a dimmed layer: the canvas paints it faded
};

// Where the picture is going. Template layers are only for the canvas, and layers
// that do not print are also left out of print (the PDF).
enum class PaintTarget
{
    Canvas,
    Export,
    Print,
};

// Whether anything shown below this node has a blend mode.
inline bool blendsBelow(const Document& doc, const Node& n)
{
    for (NodeId c : n.children)
        if (const Node* child = findNode(doc, c); child && child->info.visible)
        {
            const Shape* s = std::get_if<Shape>(&child->content);
            const Group* g = std::get_if<Group>(&child->content);
            if ((s && s->style.blend != BlendMode::Normal && !isClipMask(doc, c)) ||
                (g && g->blend != BlendMode::Normal) || blendsBelow(doc, *child))
                return true;
        }
    return false;
}

// What the canvas and the SVG export draw: the shown shapes, with the clipping
// around the members of each clip group. A mask that is drawn as such is not
// listed as a shape; begins and ends always pair up. When anything blends, the
// whole picture is one layer, so that it mixes with itself and not with the page
// (the SVG has no page either), and so is each clip group that holds a blend.
inline std::vector<PaintStep> paintSteps(const Document& doc, PaintTarget target = PaintTarget::Canvas)
{
    std::vector<PaintStep> out;
    auto visit = [&](auto&& self, NodeId id, bool dimmed) -> void
    {
        const Node* n = findNode(doc, id);
        if (!n || !n->info.visible)
            return;
        if (const Layer* layer = std::get_if<Layer>(&n->content))
        {
            if ((target != PaintTarget::Canvas && layer->isTemplate) || (target == PaintTarget::Print && !layer->printable))
                return;
            dimmed = dimmed || layer->dim;
        }
        if (const Shape* s = std::get_if<Shape>(&n->content))
            out.push_back({PaintStep::Kind::Shape, s, 1.0f, BlendMode::Normal, dimmed});
        const Group* group = std::get_if<Group>(&n->content);
        const Shape* mask = clipMaskOf(doc, *n);
        if (mask && !isVisible(doc, mask->id))
            mask = nullptr;
        const float opacity = group ? group->opacity : 1.0f;
        const BlendMode blend = group ? group->blend : BlendMode::Normal;
        const bool layered = opacity < 1.0f || blend != BlendMode::Normal ||
                             ((mask || isRoot(n->content)) && blendsBelow(doc, *n));
        if (layered)
            out.push_back({PaintStep::Kind::LayerBegin, nullptr, opacity, blend});
        const Shape* whole = compoundShapeOf(doc, *n);
        const LivePaintResult* live = livePaintOf(doc, *n);
        if (live)
        {
            mask = nullptr;
            for (const Shape& s : live->shapes)
                out.push_back({PaintStep::Kind::Shape, &s, 1.0f, BlendMode::Normal, dimmed});
        }
        if (whole)
        {
            mask = nullptr;
            out.push_back({PaintStep::Kind::Shape, whole, 1.0f, BlendMode::Normal, dimmed});
        }
        if (mask)
            out.push_back({PaintStep::Kind::ClipBegin, mask});
        for (NodeId c : n->children)
            if (!whole && !live && (!mask || c != mask->id))
                self(self, c, dimmed);
        if (mask)
            out.push_back({PaintStep::Kind::ClipEnd, nullptr});
        if (layered)
            out.push_back({PaintStep::Kind::LayerEnd, nullptr});
    };
    visit(visit, doc.root, false);
    return out;
}
