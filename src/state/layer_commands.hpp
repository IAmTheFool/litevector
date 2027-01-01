#pragma once
#include <string>
#include "core/document/layer_rows.hpp"
#include "state/app_state.hpp"

// What the Layers panel does, as functions of the state, so the panel only paints
// and reports clicks and the tests run the same code. Each edit is one undo step.
//
// The buttons act on the selection when there is one, otherwise on the active
// layer (clicking a layer's row clears the selection).
namespace layercmd
{
// The node Rename acts on: the one selected thing, or the active layer. 0 when
// several things are selected.
inline NodeId target(const AppState& s)
{
    if (s.selection.count() == 1)
        return s.selection.ids().front();
    return s.selection.empty() ? s.scope.layer(s.drawing.document()) : 0;
}

inline bool canRename(const AppState& s)
{
    const NodeId id = target(s);
    return id != 0 && isEditable(s.drawing.document(), id);
}

// Holds the active layer by id before an edit: "0, the first layer" would mean
// another layer after one is added below it or moved.
inline void pinActiveLayer(AppState& s) { s.scope.activeLayer = s.scope.layer(s.drawing.document()); }

// A press on a row. A layer becomes the active one. A group or shape is selected
// (`extend`: added to or taken from the selection) and its layer becomes active;
// a hidden or locked one cannot be selected.
inline void clickRow(AppState& s, NodeId id, bool extend)
{
    const Document& doc = s.drawing.document();
    const Node* n = findNode(doc, id);
    if (!n || isRoot(n->content))
        return;
    s.finishTool(); // the Pen's open path belongs to the layer it was drawn in
    const NodeId iso = s.scope.isolation(doc);
    if (isLayer(n->content))
    {
        s.scope.activeLayer = id;
        s.scope.isolationRoot = 0; // another layer, or the same: out of the group
        s.selection.clear();
    }
    else if (isEditable(doc, id))
    {
        if (iso != 0 && id != iso && !isBelow(doc, id, iso))
            s.scope.isolationRoot = 0; // a row outside the group being edited
        s.scope.activeLayer = layerOf(doc, id);
        if (extend)
            s.selection.toggle(id);
        else
            s.selection.only(id);
    }
    ++s.layersRevision;
}

// Opens or closes a layer or group.
inline void toggleOpen(AppState& s, NodeId id)
{
    if (!s.layersToggled.erase(id))
        s.layersToggled.insert(id);
    ++s.layersRevision;
}

// A new layer above the active one, beside it, which becomes the active layer.
inline void addLayer(AppState& s)
{
    s.finishTool();
    pinActiveLayer(s);
    s.scope.activeLayer = s.drawing.addLayer(s.scope.activeLayer);
    s.scope.isolationRoot = 0; // or new shapes would still go into the group
    s.selection.clear();
    ++s.layersRevision;
}

// A new layer inside the active one, which becomes the active layer. Nothing when
// the active layer is hidden or locked.
inline void addSublayer(AppState& s)
{
    s.finishTool();
    pinActiveLayer(s);
    const NodeId parent = s.scope.activeLayer;
    const NodeId id = s.drawing.addSublayer(parent);
    if (id == 0)
        return;
    s.layersToggled.erase(parent); // open, so the new layer shows
    s.scope.activeLayer = id;
    s.scope.isolationRoot = 0;
    s.selection.clear();
    ++s.layersRevision;
}

// Deletes the selection, or without one the active layer (never the last top-level
// one). The layer below it among its siblings becomes active, else the one above,
// else the layer it was in.
inline void remove(AppState& s)
{
    s.finishTool();
    pinActiveLayer(s);
    if (!s.selection.empty())
        s.drawing.removeShapes(s.selection.ids());
    else
    {
        const NodeId id = s.scope.activeLayer;
        const Document& doc = s.drawing.document();
        const Node* gone = findNode(doc, id);
        const NodeId parent = gone ? gone->parent : 0;
        const std::size_t at = indexInParent(doc, id);
        if (s.drawing.removeLayer(id))
        {
            const std::vector<NodeId>& rest = findNode(doc, parent)->children;
            NodeId next = 0;
            for (std::size_t i = 0; i < rest.size(); ++i) // the nearest layer below, else the first above
                if (isLayer(findNode(doc, rest[i])->content) && (i < at || next == 0))
                    next = rest[i];
            s.scope.activeLayer = next != 0 ? next : parent;
        }
    }
    s.pruneToDocument();
    ++s.layersRevision;
}

// Up or down in the stack: the selection, or without one the active layer, among
// its siblings.
inline void move(AppState& s, ZMove m)
{
    s.finishTool();
    pinActiveLayer(s);
    if (!s.selection.empty())
        s.drawing.reorder(s.selection.ids(), m);
    else
        s.drawing.moveLayer(s.scope.activeLayer, m);
}

// The eye and the lock of a row. What can no longer be edited leaves the selection.
inline void toggleVisible(AppState& s, NodeId id)
{
    const Node* n = findNode(s.drawing.document(), id);
    if (!n)
        return;
    s.finishTool();
    pinActiveLayer(s);
    s.drawing.setNodeFlags(id, !n->info.visible, std::nullopt);
    s.pruneToDocument();
    ++s.layersRevision;
}

inline void toggleLocked(AppState& s, NodeId id)
{
    const Node* n = findNode(s.drawing.document(), id);
    if (!n)
        return;
    s.finishTool();
    pinActiveLayer(s);
    s.drawing.setNodeFlags(id, std::nullopt, !n->info.locked);
    s.pruneToDocument();
    ++s.layersRevision;
}

inline void rename(AppState& s, NodeId id, const std::string& name)
{
    pinActiveLayer(s);
    s.drawing.rename(id, name);
}

// Opens the Rename dialog for `id`, if it can be renamed.
inline void askRename(AppState& s, NodeId id)
{
    if (!findNode(s.drawing.document(), id) || !isEditable(s.drawing.document(), id))
        return;
    s.renameTarget = id;
    s.renameArtboard = false;
    s.namingSelection = false;
    s.openOverlay(Overlay::RenameDialog);
}

// Opens Layer Options for the layer `id`, hidden or locked ones too.
inline void askOptions(AppState& s, NodeId id)
{
    const Node* n = findNode(s.drawing.document(), id);
    const Layer* layer = n ? std::get_if<Layer>(&n->content) : nullptr;
    if (!layer)
        return;
    s.optionsTarget = id;
    s.optionsDraft = *layer;
    s.openOverlay(Overlay::LayerOptions);
}

// The dialog's OK: the draft and the name, as one step.
inline void confirmOptions(AppState& s, const std::string& name)
{
    s.finishTool();
    pinActiveLayer(s);
    s.drawing.setLayerOptions(s.optionsTarget, name, s.optionsDraft);
    s.pruneToDocument(); // a template is locked: its objects leave the selection
    ++s.layersRevision;
    s.closeOverlay(Overlay::LayerOptions);
}

inline void confirmRename(AppState& s, const std::string& name)
{
    rename(s, s.renameTarget, name);
    s.closeOverlay(Overlay::RenameDialog);
}
} // namespace layercmd
