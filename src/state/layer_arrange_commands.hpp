#pragma once
#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>
#include "core/document/layer_arrange_ops.hpp"
#include "state/layer_commands.hpp"

// Drag and drop, Merge Down, Flatten, Release to Layers and Locate of the Layers
// panel, as functions of the state (see layer_commands.hpp).
namespace layercmd
{
// Opens every layer and group above `id`, so its row exists.
inline void reveal(AppState& s, NodeId id)
{
    const Document& doc = s.drawing.document();
    const Node* n = findNode(doc, id);
    for (n = n ? findNode(doc, n->parent) : nullptr; n && !isRoot(n->content); n = findNode(doc, n->parent))
    {
        if (isLayer(n->content)) // layers start open, groups closed
            s.layersToggled.erase(n->id);
        else
            s.layersToggled.insert(n->id);
    }
    ++s.layersRevision;
}

// The rows a drag of the row `id` carries: the whole selection when it is part of
// it, else that row alone.
inline std::vector<NodeId> dragged(const AppState& s, NodeId id)
{
    if (s.selection.has(id))
        return s.selection.ids();
    return {id};
}

inline bool canDrop(const AppState& s, const std::vector<NodeId>& ids, NodeId target, structure::DropWhere where)
{
    return structure::drop(s.drawing.document(), ids, target, where) != nullptr;
}

// One drop, one undo step. The place that took the rows opens and its layer
// becomes active. False when nothing moved.
inline bool drop(AppState& s, const std::vector<NodeId>& ids, NodeId target, structure::DropWhere where)
{
    s.finishTool();
    pinActiveLayer(s);
    if (!s.drawing.change([&](const Document& d, NodeId&) { return structure::drop(d, ids, target, where); }))
        return false;
    const Document& doc = s.drawing.document();
    for (NodeId id : ids)
        if (const Node* n = findNode(doc, id)) // an emptied group among them is gone
        {
            reveal(s, id);
            if (!isLayer(n->content))
                s.scope.activeLayer = layerOf(doc, id);
        }
    const NodeId iso = s.scope.isolation(doc);
    if (iso != 0 && std::any_of(ids.begin(), ids.end(), [&](NodeId id) { return !isBelow(doc, id, iso); }))
        s.scope.isolationRoot = 0; // something left the group being edited
    s.pruneToDocument();
    ++s.layersRevision;
    return true;
}

// The active layer into the layer below it, which becomes active.
inline void mergeDown(AppState& s)
{
    s.finishTool();
    pinActiveLayer(s);
    const NodeId id = s.scope.activeLayer;
    const NodeId into = structure::mergeTarget(s.drawing.document(), id);
    if (!s.drawing.change([id](const Document& d, NodeId&) { return structure::mergeDown(d, id); }))
    {
        s.notice.set("Merge needs a layer below, both shown and unlocked");
        return;
    }
    s.scope.activeLayer = into;
    s.scope.isolationRoot = 0;
    s.pruneToDocument();
    ++s.layersRevision;
}

// Everything shown and unlocked into one layer: the top-level one that holds the
// active layer, else the topmost that can be edited.
inline void flatten(AppState& s)
{
    s.finishTool();
    pinActiveLayer(s);
    const Document& doc = s.drawing.document();
    NodeId into = s.scope.activeLayer;
    for (const Node* n = findNode(doc, into); n && n->parent != doc.root; n = findNode(doc, n->parent))
        into = n->parent;
    if (!isEditable(doc, into))
        for (NodeId top : findNode(doc, doc.root)->children)
            if (isEditable(doc, top))
                into = top;
    if (!s.drawing.change([into](const Document& d, NodeId&) { return structure::flatten(d, into); }))
    {
        s.notice.set("Nothing to flatten");
        return;
    }
    s.scope.activeLayer = into;
    s.scope.isolationRoot = 0;
    s.pruneToDocument();
    ++s.layersRevision;
}

// Each object of the active layer onto a sublayer of its own.
inline void releaseToLayers(AppState& s)
{
    s.finishTool();
    pinActiveLayer(s);
    const NodeId id = s.scope.activeLayer;
    if (!s.drawing.change([id](const Document& d, NodeId& next) { return structure::releaseToLayers(d, id, next); }))
    {
        s.notice.set("No objects to release in this layer");
        return;
    }
    s.layersToggled.erase(id); // open, so the new layers show
    s.scope.isolationRoot = 0;
    ++s.layersRevision;
}

// Scrolls the list to the selected object that is highest in it, or without a
// selection to the active layer. The list is `height` tall with rows `row` tall.
// A search is cleared when it hides that row.
inline void locate(AppState& s, double row, double height)
{
    const Document& doc = s.drawing.document();
    std::vector<NodeId> wanted = s.selection.ids();
    if (wanted.empty())
        wanted.push_back(s.scope.layer(doc));
    for (NodeId id : wanted)
        reveal(s, id);
    const auto find = [&](const std::vector<LayerRow>& all)
    {
        return std::find_if(all.begin(), all.end(), [&](const LayerRow& r)
                            { return std::find(wanted.begin(), wanted.end(), r.id) != wanted.end(); });
    };
    auto all = layerRows(doc, s.layersToggled, s.layersSearch);
    if (find(all) == all.end())
    {
        s.layersSearch.clear();
        all = layerRows(doc, s.layersToggled);
    }
    const auto it = find(all);
    if (it == all.end())
        return;
    const double top = static_cast<double>(it - all.begin()) * row;
    if (top < s.layersScroll || top + row > s.layersScroll + height) // in the middle, if out of view
        s.layersScroll = std::clamp(top - (height - row) / 2, 0.0,
                                    std::max(0.0, static_cast<double>(all.size()) * row - height));
}
} // namespace layercmd
