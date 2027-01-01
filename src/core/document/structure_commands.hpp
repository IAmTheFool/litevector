#pragma once
#include <algorithm>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "core/document/commands.hpp"

// The commands that change the shape of the tree without making or deleting nodes.

// Moves nodes to another place, one after the other: each is taken out of where it
// is and put under `toParent` at `toIndex` among that parent's children as they are
// then. Where each came from is noted when the command is applied, so reverting
// can play the moves backwards.
class MoveNodesCommand final : public Command
{
public:
    struct Move
    {
        NodeId id;
        NodeId toParent;
        std::size_t toIndex;
    };
    explicit MoveNodesCommand(std::vector<Move> moves) : moves_(std::move(moves)) {}
    void apply(Document& doc) override
    {
        from_.clear();
        for (const Move& m : moves_)
        {
            const Node* n = findNode(doc, m.id);
            from_.push_back(From{n ? n->parent : 0, indexInParent(doc, m.id)});
            moveNode(doc, m.id, m.toParent, m.toIndex);
        }
    }
    void revert(Document& doc) override
    {
        for (std::size_t i = moves_.size(); i-- > 0;)
            if (i < from_.size())
                moveNode(doc, moves_[i].id, from_[i].parent, from_[i].index);
        from_.clear();
    }

private:
    struct From
    {
        NodeId parent;
        std::size_t index;
    };
    std::vector<Move> moves_;
    std::vector<From> from_;
};

// Changes the order of one parent's children. Holds the whole order before and
// after, by id; both are orders of the same children.
class ReorderChildrenCommand final : public Command
{
public:
    ReorderChildrenCommand(NodeId parent, std::vector<NodeId> before, std::vector<NodeId> after)
        : parent_(parent), before_(std::move(before)), after_(std::move(after))
    {
    }
    void apply(Document& doc) override { set(doc, after_); }
    void revert(Document& doc) override { set(doc, before_); }

private:
    void set(Document& doc, const std::vector<NodeId>& order)
    {
        if (Node* p = findNode(doc, parent_))
            p->children = order;
    }
    NodeId parent_;
    std::vector<NodeId> before_, after_;
};

// Changes a node's name, visibility or lock (its NodeInfo) to `after`.
class SetNodeInfoCommand final : public Command
{
public:
    SetNodeInfoCommand(NodeId id, NodeInfo before, NodeInfo after)
        : id_(id), before_(std::move(before)), after_(std::move(after))
    {
    }
    void apply(Document& doc) override { set(doc, after_); }
    void revert(Document& doc) override { set(doc, before_); }

private:
    void set(Document& doc, const NodeInfo& info)
    {
        if (Node* n = findNode(doc, id_))
            n->info = info;
    }
    NodeId id_;
    NodeInfo before_, after_;
};

// Replaces the document's guides.
class SetGuidesCommand final : public Command
{
public:
    SetGuidesCommand(std::vector<Guide> before, std::vector<Guide> after) : before_(std::move(before)), after_(std::move(after)) {}
    void apply(Document& doc) override { doc.guides = after_; }
    void revert(Document& doc) override { doc.guides = before_; }

private:
    std::vector<Guide> before_, after_;
};

// Replaces the document's swatches.
class SetSwatchesCommand final : public Command
{
public:
    SetSwatchesCommand(std::vector<Paint> before, std::vector<Paint> after) : before_(std::move(before)), after_(std::move(after)) {}
    void apply(Document& doc) override { doc.swatches = after_; }
    void revert(Document& doc) override { doc.swatches = before_; }

private:
    std::vector<Paint> before_, after_;
};

// Replaces the document's saved selections.
class SetSavedSelectionsCommand final : public Command
{
public:
    SetSavedSelectionsCommand(std::vector<SavedSelection> before, std::vector<SavedSelection> after)
        : before_(std::move(before)), after_(std::move(after))
    {
    }
    void apply(Document& doc) override { doc.savedSelections = after_; }
    void revert(Document& doc) override { doc.savedSelections = before_; }

private:
    std::vector<SavedSelection> before_, after_;
};

// New looks (opacity, blend mode) for groups.
class GroupLookCommand final : public Command
{
public:
    struct Change
    {
        NodeId id = 0;
        Group before, after;
    };
    explicit GroupLookCommand(std::vector<Change> changes) : changes_(std::move(changes)) {}
    void apply(Document& doc) override { set(doc, true); }
    void revert(Document& doc) override { set(doc, false); }

private:
    void set(Document& doc, bool after)
    {
        for (const Change& c : changes_)
            if (Node* n = findNode(doc, c.id))
                if (Group* g = std::get_if<Group>(&n->content))
                    *g = after ? c.after : c.before;
    }
    std::vector<Change> changes_;
};

// A layer's color and switches (its name and lock are SetNodeInfoCommand's).
class SetLayerCommand final : public Command
{
public:
    SetLayerCommand(NodeId id, Layer before, Layer after) : id_(id), before_(before), after_(after) {}
    void apply(Document& doc) override { set(doc, after_); }
    void revert(Document& doc) override { set(doc, before_); }

private:
    void set(Document& doc, const Layer& value)
    {
        if (Node* n = findNode(doc, id_))
            if (Layer* layer = std::get_if<Layer>(&n->content))
                *layer = value;
    }
    NodeId id_;
    Layer before_, after_;
};

// Several commands that are one step: applied in order, reverted in the reverse
// order. (Between its parts the document may break a rule, an empty group for
// one; it must be whole again when the last part is done.)
class CompositeCommand final : public Command
{
public:
    explicit CompositeCommand(std::vector<std::unique_ptr<Command>> parts) : parts_(std::move(parts)) {}
    void apply(Document& doc) override
    {
        for (auto& p : parts_)
            p->apply(doc);
    }
    void revert(Document& doc) override
    {
        for (auto it = parts_.rbegin(); it != parts_.rend(); ++it)
            (*it)->revert(doc);
    }

private:
    std::vector<std::unique_ptr<Command>> parts_;
};
