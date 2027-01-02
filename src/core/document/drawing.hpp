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
#include "core/document/drawing_state.hpp"
#include "core/document/layer_ops.hpp"
#include "core/document/shape_list.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/structure_ops.hpp"

// The picture and every edit that adds, removes or restructures something. Each
// is one undo step (rule 17 of docs/architecture.md). Reading, live drags and
// undo are in DrawingState (drawing_state.hpp). Replacing the whole document
// (setDocument, reset: New and Open) starts a fresh history. Drawing owns
// commands, so it moves but cannot be copied.
class Drawing : public DrawingState
{
public:
    Drawing() = default; // without it Drawing{} would be aggregate initialization

    // ---- adding and removing ----
    // Puts a shape on top inside `parent` (a layer or a group, else the first layer)
    // as one undo step and returns its new id (the id in `shape` is ignored).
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
    // addSubtrees at a place in the drawing order (see structure::insertAt). Empty
    // when they do not fit there.
    std::vector<NodeId> insertSubtrees(std::vector<Subtree> trees, NodeId parent, std::size_t index)
    {
        commitEdit();
        std::vector<NodeId> topIds;
        if (!runIfAny(structure::insertAt(document_, std::move(trees), parent, index, nextId_, topIds)))
            topIds.clear();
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
    template <class Make> // one step built from the document: make(document, nextId) returns a command or nothing
    bool change(Make make) { commitEdit(); return runIfAny(make(std::as_const(document_), nextId_)); }

    // A new layer above `above`. Returns its id.
    NodeId addLayer(NodeId above)
    {
        commitEdit();
        const NodeId id = nextId_++;
        run(structure::insertLayer(document_, above, id));
        return id;
    }
    // A new layer inside `parent`; its id, or 0 when nothing can be put there.
    NodeId addSublayer(NodeId parent)
    {
        commitEdit();
        return runIfAny(structure::insertSublayer(document_, parent, nextId_)) ? nextId_++ : 0;
    }
    bool setLayerOptions(NodeId id, const std::string& name, const Layer& options)
    {
        return runIfAny(structure::setLayerOptions(document_, id, name, options));
    }
    bool removeLayer(NodeId id) { return runIfAny(structure::removeLayer(document_, id)); }
    bool moveLayer(NodeId id, ZMove move) { return runIfAny(structure::moveLayer(document_, id, move)); }
    bool rename(NodeId id, const std::string& name) { return runIfAny(structure::rename(document_, id, name)); }
    bool setGuides(const std::vector<Guide>& guides) { return runIfAny(structure::setGuides(document_, guides)); } // one step
    bool setSavedSelections(const std::vector<SavedSelection>& sets) { return runIfAny(structure::setSavedSelections(document_, sets)); }
    bool setSwatches(const std::vector<Paint>& swatches) { return runIfAny(structure::setSwatches(document_, swatches)); } // one step
    bool setNodeFlags(NodeId id, std::optional<bool> visible, std::optional<bool> locked)
    {
        return runIfAny(structure::setFlags(document_, id, visible, locked));
    }
    // Changes shapes, adds pieces beside them and removes others, in one step.
    bool replaceWithPieces(const std::vector<Shape>& changed, std::vector<Placed> added, const std::vector<NodeId>& gone)
    {
        commitEdit();
        std::vector<std::unique_ptr<Command>> parts;
        std::vector<NodeId> made;
        if (auto cmd = structure::insertBeside(document_, changed, std::move(added), nextId_, made))
            parts.push_back(std::move(cmd));
        if (auto cmd = structure::remove(document_, gone)) // by id, so the additions do not disturb it
            parts.push_back(std::move(cmd));
        return !parts.empty() && runIfAny(std::make_unique<CompositeCommand>(std::move(parts)));
    }
    // Removes these shapes and puts the new ones where the last of them was, in
    // a new group when there are several, as one undo step. Returns the group or
    // the single shape, or 0 when it did not.
    NodeId replaceWithGroup(const std::vector<NodeId>& ids, std::vector<Shape> shapes)
    {
        commitEdit();
        if (ids.empty() || shapes.empty() || !findShape(document_, ids.back()))
            return 0;
        const NodeId parent = findNode(document_, ids.back())->parent;
        const bool grouped = shapes.size() > 1;
        if (depthOf(document_, parent) + (grouped ? 2 : 1) > kMaxDepth)
            return 0;
        const std::size_t at = indexInParent(document_, ids.back()) + 1;
        const NodeId top = nextId_++;
        std::vector<Subtree> trees;
        for (Shape& s : shapes)
        {
            fitGradients(s);
            s.id = grouped ? nextId_++ : top;
            trees.push_back(Subtree{s.id, {}, std::move(s), {}});
        }
        if (grouped)
            trees = {Subtree{top, {}, Group{}, std::move(trees)}};
        std::vector<std::unique_ptr<Command>> parts;
        parts.push_back(std::make_unique<InsertNodesCommand>(parent, at, std::move(trees)));
        if (auto cmd = structure::remove(document_, ids)) // by id, so the addition does not disturb it
            parts.push_back(std::move(cmd));
        run(std::make_unique<CompositeCommand>(std::move(parts)));
        return top;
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
                     std::vector<Paint> swatches = {}, std::vector<SavedSelection> savedSelections = {})
    {
        document_ = buildDocument(std::move(layers), std::move(artboards), nextId_, std::move(guides), std::move(swatches),
                                  std::move(savedSelections));
        history_.reset();
        edit_.discard();
        touch();
    }
    // A new empty document of this size (clamped to 1..16384), with no undo history.
    void reset(int width, int height) { setDocument(std::vector<Shape>{}, width, height); }
    // Changes the page size and keeps every shape (shapes outside a smaller page
    // are kept), as one undo step. Does nothing when the size is already this.
    //
    // Undo and redo can change the size too, so whoever shows the page must
    // follow it: go through AppState::undo()/redo(), which re-sync the viewport.
    void setSize(int width, int height) { runIfAny(structure::resize(document_, clampSize(width), clampSize(height))); }
    void setArtboards(std::vector<Artboard> list) { runIfAny(setArtboardsCommand(document_, std::move(list))); }

private:
    static int clampSize(int v) { return std::clamp(v, kMinPageSize, kMaxPageSize); }
};
