#pragma once
#include <utility>
#include <vector>
#include "core/document/document.hpp"
#include "core/document/drawing_types.hpp"

// Making a whole document from plain values (New, Open), and giving subtrees
// their ids. The Drawing owns the id counter and passes it in.

// Gives every node of the subtree an id, counting up from `next`.
inline void assignIds(Subtree& t, NodeId& next)
{
    t.id = next++;
    if (Shape* s = std::get_if<Shape>(&t.content))
        s->id = t.id;
    for (Subtree& c : t.children)
        assignIds(c, next);
}

// One layer holding these shapes, bottom first.
inline std::vector<Subtree> oneLayer(std::vector<Shape> shapes)
{
    std::vector<Subtree> kids;
    for (Shape& s : shapes)
        kids.push_back(Subtree{0, {}, std::move(s), {}});
    std::vector<Subtree> layers;
    layers.push_back(Subtree{0, NodeInfo{"Layer 1"}, Layer{}, std::move(kids)});
    return layers;
}

// A document of these layers and artboards. The ids in `layers` are ignored and
// given anew from 1. Without a layer one empty layer is made, and without an
// artboard one of the default size. Artboard sizes are clamped to the limits.
inline Document buildDocument(std::vector<Subtree> layers, std::vector<Artboard> artboards, NodeId& next,
                              std::vector<Guide> guides = {}, std::vector<Paint> swatches = {},
                              std::vector<SavedSelection> savedSelections = {})
{
    next = 1;
    Document doc;
    doc.root = next++;
    Node root;
    root.id = doc.root;
    root.content = Root{};
    doc.nodes[root.id] = std::move(root);
    if (layers.empty())
        layers.push_back(Subtree{0, NodeInfo{"Layer 1"}, Layer{}, {}});
    for (Subtree& layer : layers)
    {
        assignIds(layer, next);
        attachSubtree(doc, doc.root, findNode(doc, doc.root)->children.size(), layer);
    }
    if (artboards.empty())
        artboards.push_back(Artboard{"Artboard 1", 0, 0, static_cast<int>(kPageW), static_cast<int>(kPageH)});
    for (Artboard& a : artboards)
    {
        a.width = std::clamp(a.width, kMinPageSize, kMaxPageSize);
        a.height = std::clamp(a.height, kMinPageSize, kMaxPageSize);
    }
    doc.artboards = std::move(artboards);
    doc.guides = std::move(guides);
    doc.swatches = std::move(swatches);
    doc.savedSelections = std::move(savedSelections);
    return doc;
}
