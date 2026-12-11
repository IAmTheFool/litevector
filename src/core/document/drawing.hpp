#pragma once
#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_set>
#include <utility>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/commands.hpp"
#include "core/document/drawing_types.hpp"
#include "core/document/history.hpp"

// The picture: shapes in drawing order (the first is at the bottom), a page size
// and the history of the edits made to them.
//
// Every change bumps revision(), so a view repaints by comparing revisions
// instead of every handler remembering to set a dirty flag.
//
// Every edit is one undo step (rule 17 of docs/architecture.md). A drag is made
// in two parts so it can show live and still be one step: beginEdit() names the
// shapes, editShape() replaces them as often as the pointer moves, commitEdit()
// records the whole drag. Replacing the whole document (setDocument, reset: New
// and Open) starts a fresh history. Drawing owns commands, so it moves but cannot
// be copied.
class Drawing
{
public:
    Drawing()
    {
        page_.width = static_cast<int>(kPageW);
        page_.height = static_cast<int>(kPageH);
    }

    const std::vector<Shape>& shapes() const { return page_.shapes; }
    int width() const { return page_.width; }
    int height() const { return page_.height; }
    unsigned revision() const { return revision_; }
    bool editOpen() const { return editing_; }
    bool canUndo() const { return !editing_ && history_.canUndo(); }
    bool canRedo() const { return !editing_ && history_.canRedo(); }
    const Page& page() const { return page_; }

    // The shape with this id, or null.
    const Shape* find(ShapeId id) const
    {
        const auto it = std::find_if(page_.shapes.begin(), page_.shapes.end(), [id](const Shape& s) { return s.id == id; });
        return it == page_.shapes.end() ? nullptr : &*it;
    }

    // The ids of every shape in `id`'s group, or just `id` for a shape on its own.
    std::vector<ShapeId> groupOf(ShapeId id) const
    {
        const Shape* s = find(id);
        if (!s || s->group == 0)
            return {id};
        std::vector<ShapeId> out;
        for (const Shape& o : page_.shapes)
            if (o.group == s->group)
                out.push_back(o.id);
        return out;
    }

    // A copy of the picture right now, for work on another thread (saving).
    DrawingSnapshot snapshot() const { return DrawingSnapshot{page_, revision_}; }

    // A group number no shape has yet.
    std::uint32_t newGroupId() { return nextGroup_++; }

    // ---- adding and removing ----

    // Puts a shape on top, as one undo step, and returns its new id (the id in
    // `shape` is ignored). A new edit discards the redo history.
    ShapeId addShape(Shape shape) { return addShapes({std::move(shape)}).front(); }

    // Puts several shapes on top as ONE undo step (paste, duplicate). Returns their
    // new ids in order.
    std::vector<ShapeId> addShapes(std::vector<Shape> shapes)
    {
        commitEdit();
        std::vector<ShapeId> ids;
        for (Shape& s : shapes)
        {
            s.id = nextId_++;
            nextGroup_ = std::max(nextGroup_, s.group + 1);
            ids.push_back(s.id);
        }
        if (!shapes.empty())
            history_.execute(page_, std::make_unique<AddShapesCommand>(std::move(shapes)));
        touch();
        return ids;
    }

    // Removes the shapes with these ids (those that exist), as one undo step.
    void removeShapes(const std::vector<ShapeId>& ids)
    {
        commitEdit();
        std::unordered_set<ShapeId> want(ids.begin(), ids.end());
        std::vector<ShapeId> present;
        for (const Shape& s : page_.shapes)
            if (want.contains(s.id))
                present.push_back(s.id);
        if (present.empty())
            return;
        history_.execute(page_, std::make_unique<RemoveShapesCommand>(std::move(present)));
        touch();
    }

    // Removes every shape, as one undo step. Does nothing when the page is empty.
    void clear()
    {
        std::vector<ShapeId> all;
        for (const Shape& s : page_.shapes)
            all.push_back(s.id);
        removeShapes(all);
    }

    // ---- live edits: one drag is one undo step ----

    // Starts an edit of these shapes (those that exist). A previous open edit is
    // committed first.
    void beginEdit(const std::vector<ShapeId>& ids)
    {
        commitEdit();
        before_.clear();
        for (ShapeId id : ids)
            if (const Shape* s = find(id))
                before_.push_back(*s);
        editing_ = !before_.empty();
    }

    // Replaces a shape that is part of the open edit (matched by its id). False,
    // and nothing changed, when there is no open edit or the shape is not in it.
    bool editShape(const Shape& changed)
    {
        Shape* now = editing_ && editStart(changed.id) ? findMutable(changed.id) : nullptr;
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
    const Shape* editStart(ShapeId id) const
    {
        const auto it = std::find_if(before_.begin(), before_.end(), [id](const Shape& s) { return s.id == id; });
        return it == before_.end() ? nullptr : &*it;
    }

    // Ends the open edit and records it as one undo step, if anything changed.
    // Returns whether a step was recorded. Does nothing without an open edit.
    bool commitEdit()
    {
        if (!editing_)
            return false;
        editing_ = false;
        std::vector<ModifyShapesCommand::Change> changes;
        for (Shape& before : before_)
            if (const Shape* now = find(before.id); now && !(*now == before))
                changes.push_back({std::move(before), *now});
        before_.clear();
        if (changes.empty())
            return false;
        history_.record(std::make_unique<ModifyShapesCommand>(std::move(changes)));
        return true;
    }

    // Ends the open edit and puts every shape back as it was.
    void cancelEdit()
    {
        if (!editing_)
            return;
        editing_ = false;
        for (const Shape& before : before_)
            if (Shape* now = findMutable(before.id))
                *now = before;
        before_.clear();
        touch();
    }

    // One undo step that replaces these shapes (matched by id) by the given ones.
    void replaceShapes(const std::vector<Shape>& changed)
    {
        std::vector<ShapeId> ids;
        for (const Shape& s : changed)
            ids.push_back(s.id);
        beginEdit(ids);
        for (const Shape& s : changed)
            editShape(s);
        commitEdit();
    }

    // Changes the drawing order of these shapes, as one undo step. Shapes keep
    // their order among themselves. Does nothing when the order would not change.
    void reorder(const std::vector<ShapeId>& ids, ZMove move)
    {
        commitEdit();
        const std::unordered_set<ShapeId> chosen(ids.begin(), ids.end());
        std::vector<ShapeId> before, after;
        for (const Shape& s : page_.shapes)
            before.push_back(s.id);
        after = arrangedOrder(before, chosen, move);
        if (after == before)
            return;
        history_.execute(page_, std::make_unique<ReorderCommand>(std::move(before), std::move(after)));
        touch();
    }

    // ---- whole document ----

    // Replaces the whole document: shapes (their ids are ignored and given anew),
    // and page size. Starts a fresh history.
    void setDocument(std::vector<Shape> shapes, int width, int height)
    {
        page_.shapes = std::move(shapes);
        nextId_ = 1;
        nextGroup_ = 1;
        for (Shape& s : page_.shapes)
        {
            s.id = nextId_++;
            nextGroup_ = std::max(nextGroup_, s.group + 1);
        }
        page_.width = clampSize(width);
        page_.height = clampSize(height);
        history_.reset();
        editing_ = false;
        before_.clear();
        touch();
    }

    // A new empty page of this size: no shapes and no undo history. Sizes are
    // clamped to 1..8192.
    void reset(int width, int height) { setDocument({}, width, height); }

    // Changes the page size and keeps every shape (shapes outside a smaller page
    // are kept), as one undo step. Does nothing when the size is already this.
    //
    // Undo and redo can change the size too, so whoever shows the page must
    // follow it: go through AppState::undo()/redo(), which re-sync the viewport.
    void setSize(int width, int height)
    {
        width = clampSize(width);
        height = clampSize(height);
        if (width == page_.width && height == page_.height)
            return;
        commitEdit();
        history_.execute(page_, std::make_unique<ResizeCommand>(page_.width, page_.height, width, height));
        touch();
    }

    bool undo()
    {
        if (!canUndo())
            return false;
        history_.undo(page_);
        touch();
        return true;
    }

    bool redo()
    {
        if (!canRedo())
            return false;
        history_.redo(page_);
        touch();
        return true;
    }

private:
    static int clampSize(int v) { return std::clamp(v, kMinPageSize, kMaxPageSize); }
    void touch() { ++revision_; }
    Shape* findMutable(ShapeId id)
    {
        const auto it = std::find_if(page_.shapes.begin(), page_.shapes.end(), [id](const Shape& s) { return s.id == id; });
        return it == page_.shapes.end() ? nullptr : &*it;
    }

    Page page_;
    History history_;
    bool editing_ = false;
    std::vector<Shape> before_; // the shapes of the open edit as they were at beginEdit
    unsigned revision_ = 0;
    ShapeId nextId_ = 1;
    std::uint32_t nextGroup_ = 1;
};
