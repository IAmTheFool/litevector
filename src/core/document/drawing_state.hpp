#pragma once
#include <functional>
#include <memory>
#include <utility>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/commands.hpp"
#include "core/document/document_build.hpp"
#include "core/document/drawing_types.hpp"
#include "core/document/edit_session.hpp"
#include "core/document/history.hpp"
#include "core/document/shape_list.hpp"

// What a Drawing holds and how it changes: a document (layers, groups and shapes
// in a tree, and a page size) and the history of the edits made to it. shapes()
// lists the shapes in drawing order (the first is at the bottom); document() is
// the tree itself. Every change bumps revision(), so a view repaints by comparing
// revisions instead of every handler remembering to set a dirty flag.
// A drag is made in two parts so it can show live and still be one undo step:
// beginEdit() names the shapes, editShape() replaces them as often as the pointer
// moves, commitEdit() records the whole drag.
// Only Drawing (drawing.hpp) derives from this.
class DrawingState
{
public:
    // The shapes in drawing order. Valid until the next edit.
    const ShapeList& shapes() const
    {
        if (shapesRevision_ != revision_)
        {
            shapes_ = ShapeList(allShapes(document_));
            shapesRevision_ = revision_;
        }
        return shapes_;
    }
    int width() const { return document_.width(); }
    int height() const { return document_.height(); }
    unsigned revision() const { return revision_; }
    bool editOpen() const { return edit_.open(); }
    bool canUndo() const { return !edit_.open() && history_.canUndo(); }
    bool canRedo() const { return !edit_.open() && history_.canRedo(); }
    const Document& document() const { return document_; }
    // The shape with this id, or null.
    const Shape* find(NodeId id) const { return findShape(document_, id); }
    // A copy of the picture right now, for work on another thread (saving).
    DrawingSnapshot snapshot() const { return DrawingSnapshot{document_, revision_}; }

    // Run after every change, before the revision moves (text reflow).
    void setDerive(std::function<void(Document&)> derive) { derive_ = std::move(derive); }

    // ---- live edits: one drag is one undo step ----
    // Starts an edit of these shapes (those that exist). A previous open edit is
    // committed first.
    void beginEdit(const std::vector<NodeId>& ids)
    {
        commitEdit();
        edit_.begin(document_, ids);
    }
    // Replaces a shape that is part of the open edit (matched by its id). False,
    // and nothing changed, when there is no open edit or the shape is not in it.
    bool editShape(const Shape& changed)
    {
        Shape* now = edit_.target(document_, changed.id);
        if (!now)
            return false;
        if (!(*now == changed))
        {
            *now = changed;
            touch();
        }
        return true;
    }
    // The shape as it was when the open edit began, or null.
    const Shape* editStart(NodeId id) const { return edit_.start(id); }
    // Ends the open edit and records it as one undo step, if anything changed.
    // Returns whether a step was recorded. Does nothing without an open edit.
    bool commitEdit() { return edit_.commit(document_, history_); }
    // Ends the open edit and puts every shape back as it was.
    void cancelEdit()
    {
        if (edit_.cancel(document_))
            touch();
    }
    // One undo step that replaces these shapes (matched by id) by the given ones.
    void replaceShapes(const std::vector<Shape>& changed)
    {
        std::vector<NodeId> ids;
        for (const Shape& s : changed)
            ids.push_back(s.id);
        beginEdit(ids);
        for (const Shape& s : changed)
            editShape(s);
        commitEdit();
    }

    // ---- undo and redo ----
    bool undo()
    {
        if (!canUndo())
            return false;
        history_.undo(document_);
        touch();
        return true;
    }
    bool redo()
    {
        if (!canRedo())
            return false;
        history_.redo(document_);
        touch();
        return true;
    }

protected:
    DrawingState() : document_(makeDocument(static_cast<int>(kPageW), static_cast<int>(kPageH))) {}
    void touch() { if (derive_) derive_(document_); ++revision_; } // derive_: text reflow
    std::function<void(Document&)> derive_;
    bool runIfAny(std::unique_ptr<Command> cmd)
    {
        commitEdit(); // `cmd` adds, removes or replaces: a drag does not change what it read
        if (!cmd)
            return false;
        run(std::move(cmd));
        return true;
    }
    void run(std::unique_ptr<Command> cmd)
    {
        history_.execute(document_, std::move(cmd));
        touch();
    }
    Document document_;
    History history_;
    EditSession edit_;
    unsigned revision_ = 0;
    NodeId nextId_ = 3; // 1 and 2 are the root and the first layer of a new document
    mutable ShapeList shapes_{ShapeList::Pointers{}}; // shapes() as of shapesRevision_
    mutable unsigned shapesRevision_ = ~0u;
};
