#pragma once
#include <algorithm>
#include <memory>
#include <utility>
#include <vector>
#include "core/document/commands.hpp"
#include "core/document/history.hpp"

// One live edit, so that a drag shows as it goes and is still one undo step:
// begin() keeps the shapes as they were, replace() changes them as often as the
// pointer moves, commit() records the whole drag and cancel() puts them back.
// The document and history belong to Drawing and are passed in.
class EditSession
{
public:
    bool open() const { return open_; }

    // Starts an edit of these shapes (those that exist). Commit or cancel any
    // open edit first.
    void begin(const Document& doc, const std::vector<NodeId>& ids)
    {
        before_.clear();
        for (NodeId id : ids)
            if (const Shape* s = findShape(doc, id))
                before_.push_back(*s);
        open_ = !before_.empty();
    }

    // The shape as it was when the edit began, or null.
    const Shape* start(NodeId id) const
    {
        const auto it = std::find_if(before_.begin(), before_.end(), [id](const Shape& s) { return s.id == id; });
        return it == before_.end() ? nullptr : &*it;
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
        before_.clear();
        if (changes.empty())
            return false;
        history.record(std::make_unique<ModifyShapesCommand>(std::move(changes)));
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
        before_.clear();
        return true;
    }

    // Forgets the edit without touching the document (it was replaced).
    void discard()
    {
        open_ = false;
        before_.clear();
    }

private:
    bool open_ = false;
    std::vector<Shape> before_; // the shapes as they were at begin()
};
