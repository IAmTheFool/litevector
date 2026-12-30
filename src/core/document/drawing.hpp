#pragma once
#include <algorithm>
#include <functional>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/artboard_ops.hpp"
#include "core/document/commands.hpp"
#include "core/document/compound_ops.hpp"
#include "core/document/document_build.hpp"
#include "core/document/drawing_types.hpp"
#include "core/document/edit_session.hpp"
#include "core/document/history.hpp"
#include "core/document/layer_ops.hpp"
#include "core/document/shape_list.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/structure_ops.hpp"

// The picture: a document (layers, groups and shapes in a tree, and a page size)
// and the history of the edits made to it. shapes() lists the shapes in drawing
// order (the first is at the bottom); document() is the tree itself.
// Every change bumps revision(), so a view repaints by comparing revisions
// instead of every handler remembering to set a dirty flag.
// Every edit is one undo step (rule 17 of docs/architecture.md). A drag is made
// in two parts so it can show live and still be one step: beginEdit() names the
// shapes, editShape() replaces them as often as the pointer moves, commitEdit()
// records the whole drag. Replacing the whole document (setDocument, reset: New
// and Open) starts a fresh history. Drawing owns commands, so it moves but cannot
// be copied.
class Drawing
{
public:
    Drawing() : document_(makeDocument(static_cast<int>(kPageW), static_cast<int>(kPageH))) {}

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

    // ---- adding and removing ----
    // Puts a shape on top inside `parent` (a layer or a group, else the first layer)
    // as one undo step and returns its new id (the id in `shape` is ignored).
    void setDerive(std::function<void(Document&)> derive) { derive_ = std::move(derive); }
    NodeId addShape(Shape shape, NodeId parent = 0) { return addShapes({std::move(shape)}, parent).front(); }
    // Puts several shapes on top as ONE undo step (duplicate); returns their ids in order.
    std::vector<NodeId> addShapes(std::vector<Shape> shapes, NodeId parent = 0)
    {
        std::vector<Subtree> trees;
        for (Shape& s : shapes)
            fitGradients(s), trees.push_back(Subtree{0, {}, std::move(s), {}});
        return addSubtrees(std::move(trees), parent);
    }
    // Puts whole subtrees (shapes and groups, as copied) on top inside `parent` as ONE
    // undo step (paste). Returns the ids of the nodes put in, one per subtree: what
    // the user would select. A parent that is not a layer or group, or too deep for
    // the subtrees, means the first layer.
    std::vector<NodeId> addSubtrees(std::vector<Subtree> trees, NodeId parent = 0)
    {
        commitEdit();
        std::vector<NodeId> topIds;
        runIfAny(structure::insertOnTop(document_, std::move(trees), parent, nextId_, topIds));
        return topIds;
    }
    // Removes these shapes (those that exist and can be edited), or those of these
    // groups, and the groups left with none, as one undo step.
    void removeShapes(const std::vector<NodeId>& ids)
    {
        commitEdit();
        if (auto cmd = structure::remove(document_, ids))
            run(std::move(cmd));
    }
    // Removes every shape that can be edited, as one undo step (none: no step).
    void clear()
    {
        std::vector<NodeId> all;
        for (const Shape& s : shapes()) all.push_back(s.id);
        removeShapes(all);
    }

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

    // ---- structure ----
    // Puts two or more nodes (groups stay whole) into one new group, as one undo
    // step. Returns the new group's id, or 0 when it did not.
    NodeId group(const std::vector<NodeId>& ids, bool clip = false) // clip: see structure::group
    {
        commitEdit();
        const NodeId id = nextId_;
        auto cmd = structure::group(document_, ids, id, clip);
        if (!cmd)
            return 0;
        ++nextId_;
        run(std::move(cmd));
        return id;
    }
    // Dissolves the groups among these nodes, one level, as one undo step. Returns
    // whether any group was dissolved.
    bool ungroup(const std::vector<NodeId>& ids) { return runIfAny(structure::ungroup(document_, ids)); }
    bool releaseClip(const std::vector<NodeId>& ids) { return runIfAny(structure::releaseClip(document_, ids)); }
    // The opacity of these groups: live inside an open edit, else one undo step.
    void setGroupOpacity(const std::vector<NodeId>& ids, float opacity)
    {
        if (!edit_.open())
            runIfAny(structure::changeGroups(document_, ids, [opacity](Group& g) { g.opacity = opacity; }));
        else if (edit_.fade(document_, ids, opacity))
            touch();
    }
    void setGroupBlend(const std::vector<NodeId>& ids, BlendMode blend) // one step
    {
        runIfAny(structure::changeGroups(document_, ids, [blend](Group& g) { g.blend = blend; }));
    }
    // Changes the drawing order of these nodes among their siblings, as one undo
    // step. A group moves as one. Does nothing when the order would not change.
    void reorder(const std::vector<NodeId>& ids, ZMove move) { runIfAny(structure::reorder(document_, ids, move)); }
    // Joins these shapes into one compound shape (see compound_ops.hpp) as one undo
    // step. Returns the shape that holds them all, or 0 when there were fewer than two.
    NodeId makeCompound(const std::vector<NodeId>& ids)
    {
        commitEdit();
        NodeId into = 0;
        runIfAny(structure::makeCompound(document_, ids, into));
        return into;
    }
    // One shape per path, as one undo step. Returns all that came out (or none).
    std::vector<NodeId> releaseCompound(const std::vector<NodeId>& ids)
    {
        commitEdit();
        std::vector<NodeId> made;
        runIfAny(structure::releaseCompound(document_, ids, nextId_, made));
        return made;
    }

    // Changes shapes and adds others beside existing ones, in one step. New ids, in order.
    std::vector<NodeId> insertBeside(const std::vector<Shape>& changed, std::vector<Placed> added)
    {
        commitEdit();
        std::vector<NodeId> ids;
        runIfAny(structure::insertBeside(document_, changed, std::move(added), nextId_, ids));
        return ids;
    }

    // ---- layers and names (see layer_ops.hpp); each is one undo step ----
    // A new layer above `above`. Returns its id.
    template <class Make> // one step built from the document: make(document, nextId) returns a command or nothing
    bool change(Make make) { commitEdit(); return runIfAny(make(std::as_const(document_), nextId_)); }

    NodeId addLayer(NodeId above)
    {
        commitEdit();
        const NodeId id = nextId_++;
        run(structure::insertLayer(document_, above, id));
        return id;
    }
    bool removeLayer(NodeId id) { return runIfAny(structure::removeLayer(document_, id)); }
    bool moveLayer(NodeId id, ZMove move) { return runIfAny(structure::moveLayer(document_, id, move)); }
    bool rename(NodeId id, const std::string& name) { return runIfAny(structure::rename(document_, id, name)); }
    bool setGuides(const std::vector<Guide>& guides) { return runIfAny(structure::setGuides(document_, guides)); } // one step
    bool setSwatches(const std::vector<Paint>& swatches) { return runIfAny(structure::setSwatches(document_, swatches)); } // one step
    bool setNodeFlags(NodeId id, std::optional<bool> visible, std::optional<bool> locked)
    {
        return runIfAny(structure::setFlags(document_, id, visible, locked));
    }
    // Replaces some shapes and removes others in one step.
    bool modifyAndRemove(const std::vector<Shape>& changed, const std::vector<NodeId>& gone)
    {
        return runIfAny(structure::modifyAndRemove(document_, changed, gone));
    }

    // ---- whole document ----
    // Replaces the whole document by one layer holding these shapes (their ids are
    // ignored and given anew) and a page of this size. Starts a fresh history.
    void setDocument(std::vector<Shape> shapes, int width, int height)
    {
        setDocument(oneLayer(std::move(shapes)), {Artboard{"Artboard 1", 0, 0, width, height}});
    }
    // Replaces the whole document by these layers (ids ignored and given anew),
    // artboards, guides and swatches. No layer: one empty layer; no artboard: one of the default
    // size. Starts a fresh history.
    void setDocument(std::vector<Subtree> layers, std::vector<Artboard> artboards, std::vector<Guide> guides = {},
                     std::vector<Paint> swatches = {})
    {
        document_ = buildDocument(std::move(layers), std::move(artboards), nextId_, std::move(guides), std::move(swatches));
        history_.reset();
        edit_.discard();
        touch();
    }
    // A new empty document of this size (clamped to 1..8192), with no undo history.
    void reset(int width, int height) { setDocument(std::vector<Shape>{}, width, height); }
    // Changes the page size and keeps every shape (shapes outside a smaller page
    // are kept), as one undo step. Does nothing when the size is already this.
    //
    // Undo and redo can change the size too, so whoever shows the page must
    // follow it: go through AppState::undo()/redo(), which re-sync the viewport.
    void setSize(int width, int height) { runIfAny(structure::resize(document_, clampSize(width), clampSize(height))); }
    void setArtboards(std::vector<Artboard> list) { runIfAny(setArtboardsCommand(document_, std::move(list))); }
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

private:
    static int clampSize(int v) { return std::clamp(v, kMinPageSize, kMaxPageSize); }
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
