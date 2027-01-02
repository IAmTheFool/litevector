// Object > Create Outlines: each selected text becomes ordinary paths, a group
// with one compound path per letter, in the text's place. The outlines the
// document already holds are used as they are, so nothing moves; the fonts only
// say which paths make which letter. Where they cannot (a missing or different
// font), the text becomes one compound path.
#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/text/flow.hpp"

namespace selops
{
namespace outlines_detail
{
inline Letters lettersOf(const Shape& s, const TextObject& t, const GlyphOutliner* fonts)
{
    const DrawnPaths held = drawnPaths(s);
    const std::vector<Path>& kept = held.get();
    Letters laid;
    if (fonts && t.flow == TextFlow::Point)
        for (const PlacedGlyph& g : fonts->outline(t.text, t.font).glyphs)
            addGlyph(laid, g, Affine{});
    else if (fonts)
    {
        bool overflow = false;
        laid = layFrame(s, t, *fonts, overflow);
    }
    std::size_t count = 0;
    for (const auto& letter : laid)
        count += letter.size();
    if (count != kept.size())
        return Letters{kept};
    auto next = kept.begin();
    for (auto& letter : laid) // the same split, of the paths we have
        for (Path& p : letter)
            p = *next++;
    return laid;
}

// What takes the text's place. `groupFits`: the depth limit allows a group here.
inline Subtree outlined(const Node& node, const Shape& text, Letters letters, bool groupFits)
{
    Shape whole = text;
    fitGradients(whole); // one gradient over the whole text, not one per letter
    whole.text.reset();
    whole.live.reset();
    whole.fillRule = ShapeFillRule::NonZero;
    // A mask has to stay one shape.
    if (letters.size() < 2 || !groupFits || text.clipping)
    {
        const DrawnPaths glyphs = drawnPaths(text);
        whole.subpaths = glyphs.get();
        return Subtree{0, node.info, std::move(whole), {}};
    }
    // Opacity and blend go to the group, or overlapping letters would show them.
    Group group;
    group.opacity = whole.style.opacity;
    group.blend = whole.style.blend;
    whole.style.opacity = 1.0f;
    whole.style.blend = BlendMode::Normal;
    Subtree tree{0, node.info, group, {}};
    for (std::vector<Path>& paths : letters)
    {
        Shape letter = whole;
        letter.subpaths = std::move(paths);
        tree.children.push_back(Subtree{0, NodeInfo{}, std::move(letter), {}});
    }
    return tree;
}

// The selected texts that can be converted.
inline std::vector<NodeId> texts(const Drawing& d, const Selection& sel)
{
    std::vector<NodeId> out;
    for (NodeId id : sel.shapeIds(d.document()))
        if (const Shape* s = d.find(id); s && textOf(*s) && !drawnPaths(*s).empty() && isEditable(d.document(), id))
            out.push_back(id);
    return out;
}
} // namespace outlines_detail

inline bool canCreateOutlines(const Drawing& d, const Selection& sel) { return !outlines_detail::texts(d, sel).empty(); }

// One undo step. Selects what was made. Returns whether anything was.
inline bool createOutlines(Drawing& d, Selection& sel, const GlyphOutliner* fonts)
{
    const std::vector<NodeId> ids = outlines_detail::texts(d, sel);
    std::vector<NodeId> made;
    const bool done = d.change(
        [&](const Document& doc, NodeId& nextId) -> std::unique_ptr<Command>
        {
            std::vector<std::unique_ptr<Command>> parts;
            for (NodeId id : ids)
            {
                const Node* node = findNode(doc, id);
                const Shape* shape = findShape(doc, id);
                const TextObject* text = shape ? textOf(*shape) : nullptr;
                if (!node || !text)
                    continue;
                const bool groupFits = depthOf(doc, node->parent) + 2 <= kMaxDepth;
                Subtree tree = outlines_detail::outlined(*node, *shape, outlines_detail::lettersOf(*shape, *text, fonts), groupFits);
                assignIds(tree, nextId);
                made.push_back(tree.id);
                // Out, then in at the same place: the other positions are as before.
                const std::size_t at = indexInParent(doc, id);
                parts.push_back(std::make_unique<RemoveNodesCommand>(std::vector<NodeId>{id}));
                parts.push_back(std::make_unique<InsertNodesCommand>(node->parent, at, std::vector<Subtree>{std::move(tree)}));
            }
            if (parts.empty())
                return nullptr;
            return std::make_unique<CompositeCommand>(std::move(parts));
        });
    if (done)
        sel.set(made);
    return done;
}
} // namespace selops
