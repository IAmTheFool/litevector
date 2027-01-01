#pragma once
#include <algorithm>
#include <compare>
#include <cstddef>
#include <set>
#include <utility>
#include <vector>
#include "core/document/document.hpp"
#include "core/document/scope.hpp"

// One anchor of one path of one shape.
struct AnchorRef
{
    NodeId shape = 0;
    std::size_t subpath = 0;
    std::size_t index = 0;
    friend constexpr auto operator<=>(const AnchorRef&, const AnchorRef&) = default;
};

// What is selected: shapes and groups (a group selected as a unit stands for all
// its shapes), and, for the Direct Selection tool, single anchors. Held by node id,
// so it stays right when nodes are reordered or moved; after an edit that can remove
// nodes or anchors (undo, delete), prune() drops what is gone. The selection is not
// part of the undo history. It never holds the root or a layer.
//
// An operation that needs shapes (move, style, align) asks for shapeIds() or units();
// one that works on the tree (group, arrange, copy) takes ids(). The selection does
// not stop a shape and its own group both being in it (a Shift-click across scopes);
// orderedItems() (scope.hpp) is how consumers see through that.
//
// revision() changes on every real change, so the view can repaint by comparing.
class Selection
{
public:
    unsigned revision() const { return revision_; }
    bool empty() const { return nodes_.empty(); }
    // How many things are selected: a group counts as one.
    std::size_t count() const { return nodes_.size(); }
    // Whether this very node is selected (a shape inside a selected group is not).
    bool has(NodeId id) const { return nodes_.contains(id); }
    const std::set<NodeId>& nodes() const { return nodes_; }
    std::vector<NodeId> ids() const { return {nodes_.begin(), nodes_.end()}; }

    // The shapes the selection stands for, in drawing order: each selected shape and
    // every shape under a selected group, except those hidden or locked.
    std::vector<NodeId> shapeIds(const Document& doc) const
    {
        std::vector<NodeId> out;
        for (const auto& unit : units(doc))
            out.insert(out.end(), unit.begin(), unit.end());
        return out;
    }
    // The same, one list per selected thing (a group's shapes together), in drawing
    // order. Moving or aligning a group treats its list as one object.
    std::vector<std::vector<NodeId>> units(const Document& doc) const
    {
        std::vector<std::vector<NodeId>> out;
        for (NodeId item : orderedItems(doc, ids()))
            if (auto shapes = editableShapesUnder(doc, item); !shapes.empty())
                out.push_back(std::move(shapes));
        return out;
    }
    // Whether the shape is selected itself or lies in a selected group.
    bool covers(const Document& doc, NodeId shape) const
    {
        for (const Node* n = findNode(doc, shape); n; n = findNode(doc, n->parent))
            if (nodes_.contains(n->id))
                return true;
        return false;
    }

    // The key object: the one selected thing the others align to (it stays put).
    // 0 when there is none. It is always one of at least two selected things.
    NodeId key() const { return key_; }
    void setKey(NodeId id)
    {
        if (id == key_ || (id != 0 && (nodes_.size() < 2 || !has(id))))
            return;
        key_ = id;
        ++revision_;
    }

    void clear()
    {
        if (nodes_.empty() && anchors_.empty())
            return;
        nodes_.clear();
        anchors_.clear();
        key_ = 0;
        ++revision_;
    }
    void only(NodeId id) { set({id}); }
    void set(const std::vector<NodeId>& ids)
    {
        std::set<NodeId> next(ids.begin(), ids.end());
        if (next == nodes_ && anchors_.empty())
            return;
        nodes_ = std::move(next);
        anchors_.clear();
        dropStaleKey();
        ++revision_;
    }
    void add(NodeId id)
    {
        if (nodes_.insert(id).second)
            ++revision_;
    }
    void remove(NodeId id)
    {
        if (nodes_.erase(id) == 0)
            return;
        std::erase_if(anchors_, [id](const AnchorRef& a) { return a.shape == id; });
        dropStaleKey();
        ++revision_;
    }
    void toggle(NodeId id)
    {
        if (has(id))
            remove(id);
        else
            add(id);
    }

    // ---- anchors ----
    const std::set<AnchorRef>& anchors() const { return anchors_; }
    bool hasAnchor(AnchorRef a) const { return anchors_.contains(a); }
    void clearAnchors()
    {
        if (anchors_.empty())
            return;
        anchors_.clear();
        ++revision_;
    }
    // Selecting an anchor selects its shape too.
    void addAnchor(AnchorRef a)
    {
        const bool shapeNew = nodes_.insert(a.shape).second;
        if (anchors_.insert(a).second || shapeNew)
            ++revision_;
    }
    void toggleAnchor(AnchorRef a)
    {
        if (hasAnchor(a))
        {
            anchors_.erase(a);
            ++revision_;
        }
        else
            addAnchor(a);
    }
    void onlyAnchor(AnchorRef a)
    {
        anchors_.clear();
        addAnchor(a);
        ++revision_;
    }

    // Drops what the document no longer has or no longer lets be picked: nodes that
    // are gone, hidden or locked, nodes inside another selected node, and every
    // anchor whose shape is no longer selected or is no longer on its path.
    void prune(const Document& doc)
    {
        std::set<NodeId> kept;
        for (NodeId id : orderedItems(doc, ids()))
            if (isEditable(doc, id))
                kept.insert(id);
        bool changed = kept != nodes_;
        nodes_ = std::move(kept);
        dropStaleKey();
        for (auto it = anchors_.begin(); it != anchors_.end();)
        {
            const Shape* shape = findShape(doc, it->shape);
            if (!shape || !covers(doc, it->shape) || it->subpath >= shape->subpaths.size() ||
                it->index >= shape->subpaths[it->subpath].anchors.size())
            {
                it = anchors_.erase(it);
                changed = true;
            }
            else
                ++it;
        }
        if (changed)
            ++revision_;
    }

private:
    // The key object goes when it is no longer one of several selected things.
    void dropStaleKey()
    {
        if (nodes_.size() < 2 || !nodes_.contains(key_))
            key_ = 0;
    }

    NodeId key_ = 0;
    std::set<NodeId> nodes_;
    std::set<AnchorRef> anchors_;
    unsigned revision_ = 0;
};
