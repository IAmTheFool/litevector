#pragma once
#include <algorithm>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>
#include "core/document/commands.hpp"
#include "core/document/history.hpp"
#include "core/document/structure_commands.hpp"

// One live edit, so that a drag shows as it goes and is still one undo step:
// begin() keeps the shapes as they were, replace() changes them as often as the
// pointer moves, commit() records the whole drag and cancel() puts them back.
// The document and history belong to Drawing and are passed in.
class EditSession
{
public:
    bool open() const { return open_; }

    // Starts an edit of these shapes and groups (those that exist; of a group only
    // its opacity can change). Commit or cancel any
    // open edit first.
    void begin(const Document& doc, const std::vector<NodeId>& ids)
    {
        discard();
        for (NodeId id : ids)
            if (const Shape* s = findShape(doc, id))
            {
                index_.emplace(id, before_.size());
                before_.push_back(*s);
            }
            else if (const Node* n = findNode(doc, id); n && isGroup(n->content))
                groups_.push_back({id, std::get<Group>(n->content), {}});
        open_ = !before_.empty() || !groups_.empty();
    }

    // Sets the opacity of the groups of this edit that are among `ids`. Returns
    // whether anything changed.
    bool fade(Document& doc, const std::vector<NodeId>& ids, float opacity) const
    {
        bool changed = false;
        for (const GroupLookCommand::Change& c : groups_)
            if (std::find(ids.begin(), ids.end(), c.id) != ids.end())
                if (Node* n = findNode(doc, c.id))
                    if (Group* g = std::get_if<Group>(&n->content); g && g->opacity != opacity)
                        g->opacity = opacity, changed = true;
        return changed;
    }

    // The shape as it was when the edit began, or null.
    const Shape* start(NodeId id) const
    {
        const auto it = index_.find(id);
        return it == index_.end() ? nullptr : &before_[it->second];
    }

    // The shape in the document that this edit may change, or null.
    Shape* target(Document& doc, NodeId id) const { return open_ && start(id) ? findShape(doc, id) : nullptr; }

    // Records the edit as one undo step, if anything changed. Returns whether a
    // step was recorded.
    bool commit(const Document& doc, History& history)
    {
        if (!open_)
            return false;
        open_ = false;
        std::vector<ModifyShapesCommand::Change> changes;
        for (Shape& before : before_)
            if (const Shape* now = findShape(doc, before.id); now && !(*now == before))
                changes.push_back({std::move(before), *now});
        std::vector<GroupLookCommand::Change> fades;
        for (GroupLookCommand::Change c : groups_)
            if (const Node* n = findNode(doc, c.id))
                if (const Group* g = std::get_if<Group>(&n->content); g && !(*g == c.before))
                {
                    c.after = *g;
                    fades.push_back(c);
                }
        discard();
        std::vector<std::unique_ptr<Command>> parts;
        if (!changes.empty())
            parts.push_back(std::make_unique<ModifyShapesCommand>(std::move(changes)));
        if (!fades.empty())
            parts.push_back(std::make_unique<GroupLookCommand>(std::move(fades)));
        if (parts.empty())
            return false;
        history.record(std::make_unique<CompositeCommand>(std::move(parts)));
        return true;
    }

    // Puts every shape back as it was. False when no edit was open.
    bool cancel(Document& doc)
    {
        if (!open_)
            return false;
        open_ = false;
        for (const Shape& before : before_)
            if (Shape* now = findShape(doc, before.id))
                *now = before;
        for (const GroupLookCommand::Change& c : groups_)
            if (Node* n = findNode(doc, c.id))
                if (Group* g = std::get_if<Group>(&n->content))
                    *g = c.before;
        discard();
        return true;
    }

    // Forgets the edit without touching the document (it was replaced).
    void discard()
    {
        open_ = false;
        before_.clear();
        index_.clear();
        groups_.clear();
    }

private:
    bool open_ = false;
    std::vector<Shape> before_; // the shapes as they were at begin()
    std::unordered_map<NodeId, std::size_t> index_; // where each id is in before_
    std::vector<GroupLookCommand::Change> groups_; // `after` is filled in at commit()
};
