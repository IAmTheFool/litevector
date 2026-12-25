#pragma once
#include <algorithm>
#include <cstddef>
#include <unordered_map>
#include <utility>
#include <vector>
#include "core/document/document.hpp"
#include "core/document/history.hpp"

// The edits a Drawing can make, one class each. Every one keeps what it needs to
// undo itself and leaves the document exactly as it was when reverted. The ones
// that change the shape of the tree (Move, Reorder, Composite) are in
// structure_commands.hpp.

// Puts subtrees under a parent, from `index` on. The ids in the subtrees are set
// by the drawing before the command is made, so redoing it brings back the same
// ids.
class InsertNodesCommand final : public Command
{
public:
    InsertNodesCommand(NodeId parent, std::size_t index, std::vector<Subtree> trees)
        : parent_(parent), index_(index), trees_(std::move(trees))
    {
    }
    void apply(Document& doc) override
    {
        for (std::size_t i = 0; i < trees_.size(); ++i)
            attachSubtree(doc, parent_, index_ + i, trees_[i]);
    }
    void revert(Document& doc) override
    {
        for (const Subtree& t : trees_)
            detachSubtree(doc, t.id);
    }

private:
    NodeId parent_;
    std::size_t index_;
    std::vector<Subtree> trees_;
};

// Takes nodes (and everything under them) out of the document by id, remembering
// where each was so that reverting puts every one back in its place. The nodes
// must not lie inside one another (Drawing passes cover roots).
class RemoveNodesCommand final : public Command
{
public:
    explicit RemoveNodesCommand(std::vector<NodeId> ids) : ids_(std::move(ids)) {}
    void apply(Document& doc) override
    {
        removed_.clear();
        for (NodeId id : ids_)
        {
            const Node* n = findNode(doc, id);
            if (!n)
                continue;
            Removed r{n->parent, indexInParent(doc, id), {}};
            r.tree = detachSubtree(doc, id);
            removed_.push_back(std::move(r));
        }
    }
    void revert(Document& doc) override
    {
        for (auto it = removed_.rbegin(); it != removed_.rend(); ++it)
            attachSubtree(doc, it->parent, it->index, it->tree);
        removed_.clear();
    }

private:
    struct Removed
    {
        NodeId parent;
        std::size_t index;
        Subtree tree;
    };
    std::vector<NodeId> ids_;
    std::vector<Removed> removed_; // in the order they were taken out
};

// Replaces shapes (same ids) by their changed versions: a move, a resize, a
// style change, an anchor drag. Holds both versions of each, so it works for
// any change a tool can make to a shape.
class ModifyShapesCommand final : public Command
{
public:
    struct Change
    {
        Shape before, after;
    };
    explicit ModifyShapesCommand(std::vector<Change> changes) : changes_(std::move(changes)) {}
    void apply(Document& doc) override { set(doc, true); }
    void revert(Document& doc) override { set(doc, false); }

private:
    void set(Document& doc, bool after)
    {
        for (const Change& c : changes_)
            if (Shape* s = findShape(doc, c.before.id))
                *s = after ? c.after : c.before;
    }
    std::vector<Change> changes_;
};

// Changes the size of the first artboard. The shapes are untouched, so reverting
// only needs the old size.
class ResizeCommand final : public Command
{
public:
    ResizeCommand(int oldW, int oldH, int newW, int newH) : oldW_(oldW), oldH_(oldH), newW_(newW), newH_(newH) {}
    void apply(Document& doc) override { set(doc, newW_, newH_); }
    void revert(Document& doc) override { set(doc, oldW_, oldH_); }

private:
    static void set(Document& doc, int w, int h)
    {
        if (doc.artboards.empty())
            return;
        doc.artboards.front().width = w;
        doc.artboards.front().height = h;
    }
    int oldW_, oldH_, newW_, newH_;
};
