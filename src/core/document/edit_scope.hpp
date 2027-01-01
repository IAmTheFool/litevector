#pragma once
#include <vector>
#include "core/document/scope.hpp"

// Where the user is working: the group being edited from inside (the isolation
// root) and the layer new shapes go to. Session state like the selection (rule 20 of
// docs/architecture.md): not part of the document, not undone. It lives in
// DocumentSession and reaches tools through ToolContext.
//
// Every question takes the document and checks the ids against it, so a group or
// layer that has been deleted, or locked or hidden, simply stops counting; prune()
// then forgets it. Nothing here needs to be kept in step with an edit by hand.
struct EditScope
{
    NodeId isolationRoot = 0; // 0: not inside a group
    std::size_t artboard = 0; // the active one; read it through artboardIndex()
    NodeId activeLayer = 0;   // 0: the first layer

    // The group being edited from inside, or 0. A click then works on its direct
    // children, and nothing outside it can be picked.
    NodeId isolation(const Document& doc) const
    {
        const Node* n = findNode(doc, isolationRoot);
        return n && isGroup(n->content) && isEditable(doc, n->id) ? n->id : 0;
    }

    // The layer new shapes go to: the active one while it exists, else the first.
    NodeId layer(const Document& doc) const
    {
        const Node* n = findNode(doc, activeLayer);
        return n && isLayer(n->content) ? n->id : firstLayer(doc);
    }

    // Where a new shape, a paste or a duplicate goes: the isolation root, otherwise
    // the active layer. 0 when that place is hidden or locked: nothing may be put
    // there, and the caller does nothing.
    NodeId insertParent(const Document& doc) const
    {
        const NodeId iso = isolation(doc);
        const NodeId target = iso != 0 ? iso : layer(doc);
        return target != 0 && isEditable(doc, target) ? target : 0;
    }

    // Starts working inside a group. False (and nothing changes) for anything that is
    // not a group that can be edited.
    bool enter(const Document& doc, NodeId group)
    {
        const Node* n = findNode(doc, group);
        if (!n || !isGroup(n->content) || !isEditable(doc, group))
            return false;
        isolationRoot = group;
        return true;
    }

    // Steps out one level: into the group above the isolation root when there is one,
    // otherwise out of isolation. False when not inside a group.
    bool leave(const Document& doc)
    {
        const NodeId iso = isolation(doc);
        if (iso == 0)
        {
            const bool had = isolationRoot != 0;
            isolationRoot = 0;
            return had;
        }
        const Node* self = findNode(doc, iso);
        const Node* parent = self ? findNode(doc, self->parent) : nullptr;
        isolationRoot = parent && isGroup(parent->content) && isEditable(doc, parent->id) ? parent->id : 0;
        return true;
    }

    // Where the isolation root sits: the layers it is on, outermost first, then
    // each group down to the root itself. Empty when not inside a group.
    std::vector<NodeId> trail(const Document& doc) const
    {
        std::vector<NodeId> out;
        for (const Node* n = findNode(doc, isolation(doc)); n && !isRoot(n->content); n = findNode(doc, n->parent))
            out.insert(out.begin(), n->id);
        return out;
    }

    // Forgets what is no longer there. Call after anything that can remove nodes
    // (undo, delete, ungroup), next to Selection::prune.
    void prune(const Document& doc)
    {
        if (isolation(doc) == 0)
            isolationRoot = 0;
        if (activeLayer != 0 && layer(doc) != activeLayer)
            activeLayer = 0;
    }

    friend bool operator==(const EditScope&, const EditScope&) = default;
};
