#pragma once
#include <memory>
#include <utility>
#include <vector>
#include "core/document/document_build.hpp"
#include "core/document/structure_ops.hpp"

// Compound paths: one shape that holds several paths and is filled as a whole, so
// that a path inside another is a hole. Make joins shapes into one, Release splits
// one up again. Like structure_ops.hpp these give the command that does it, or
// nothing when there is nothing to do.
namespace structure
{
// The shapes that can be edited under these ids (a group counts for its shapes), in
// drawing order.
inline std::vector<NodeId> editableShapes(const Document& doc, const std::vector<NodeId>& ids)
{
    std::vector<NodeId> out;
    for (NodeId item : editableItems(doc, ids))
        for (NodeId shape : editableShapesUnder(doc, item))
            out.push_back(shape);
    return out;
}

// Joins two or more shapes into the lowest of them: it keeps its place, its id and
// its look, and gets the paths of all of them (in drawing order). The others, and
// the groups that leaves empty, go. The fill rule becomes even-odd, so that a path
// inside another is a hole whichever way the two run. `into` is the shape that
// holds them all.
inline std::unique_ptr<Command> makeCompound(const Document& doc, const std::vector<NodeId>& ids, NodeId& into)
{
    const std::vector<NodeId> shapes = editableShapes(doc, ids);
    if (shapes.size() < 2)
        return nullptr;
    const Shape& before = *findShape(doc, shapes.front());
    Shape after = before;
    after.fillRule = ShapeFillRule::EvenOdd;
    after.live.reset();
    for (std::size_t i = 1; i < shapes.size(); ++i)
    {
        const Shape& other = *findShape(doc, shapes[i]);
        after.subpaths.insert(after.subpaths.end(), other.subpaths.begin(), other.subpaths.end());
    }
    std::vector<std::unique_ptr<Command>> parts;
    parts.push_back(std::make_unique<ModifyShapesCommand>(std::vector<ModifyShapesCommand::Change>{{before, std::move(after)}}));
    parts.push_back(remove(doc, std::vector<NodeId>(shapes.begin() + 1, shapes.end())));
    into = shapes.front();
    return std::make_unique<CompositeCommand>(std::move(parts));
}

// Changes shapes and puts each new one just above or below an existing shape,
// under the same parent. New ids are taken from `next` and listed in `made`, in
// the order of `added` (which is drawing order). Nothing when there is nothing to do.
inline std::unique_ptr<Command> insertBeside(const Document& doc, const std::vector<Shape>& changed, std::vector<Placed> added,
                                             NodeId& next, std::vector<NodeId>& made)
{
    std::vector<ModifyShapesCommand::Change> changes;
    for (const Shape& after : changed)
        if (const Shape* before = findShape(doc, after.id))
            changes.push_back({*before, after});
    std::vector<std::unique_ptr<Command>> parts;
    if (!changes.empty())
        parts.push_back(std::make_unique<ModifyShapesCommand>(std::move(changes)));
    made.assign(added.size(), 0);
    for (std::size_t i = 0; i < added.size(); ++i)
        if (findShape(doc, added[i].beside))
            made[i] = next++;
    // Top first: putting a shape in does not move the ones below it.
    for (std::size_t i = added.size(); i-- > 0;)
    {
        if (made[i] == 0)
            continue;
        const NodeId beside = added[i].beside;
        added[i].shape.id = made[i];
        parts.push_back(std::make_unique<InsertNodesCommand>(
            findNode(doc, beside)->parent, indexInParent(doc, beside) + (added[i].above ? 1 : 0),
            std::vector<Subtree>{Subtree{made[i], {}, std::move(added[i].shape), {}}}));
    }
    std::erase(made, 0);
    if (parts.empty())
        return nullptr;
    return std::make_unique<CompositeCommand>(std::move(parts));
}

// Splits every shape with more than one path into one shape per path, each with the
// look of the original. The first path stays in the original (its id and its place),
// the others follow just above it, with new ids taken from `next`. The fill rule
// goes back to non-zero. `made` lists all the shapes that came out, the originals
// included.
inline std::unique_ptr<Command> releaseCompound(const Document& doc, const std::vector<NodeId>& ids, NodeId& next,
                                                std::vector<NodeId>& made)
{
    std::vector<NodeId> sources;
    for (NodeId id : editableShapes(doc, ids))
        if (findShape(doc, id)->subpaths.size() > 1)
            sources.push_back(id);
    if (sources.empty())
        return nullptr;
    std::vector<ModifyShapesCommand::Change> changes;
    std::vector<std::unique_ptr<Command>> inserts;
    // Top first: putting shapes in above one does not move the shapes below it.
    for (auto it = sources.rbegin(); it != sources.rend(); ++it)
    {
        const Shape& whole = *findShape(doc, *it);
        Shape piece = whole;
        piece.fillRule = ShapeFillRule::NonZero;
        piece.live.reset();
        piece.subpaths = {whole.subpaths.front()};
        changes.push_back({whole, piece});
        made.push_back(*it);
        std::vector<Subtree> extra;
        for (std::size_t i = 1; i < whole.subpaths.size(); ++i)
        {
            piece.subpaths = {whole.subpaths[i]};
            Subtree t{0, {}, piece, {}};
            assignIds(t, next);
            made.push_back(t.id);
            extra.push_back(std::move(t));
        }
        inserts.push_back(std::make_unique<InsertNodesCommand>(findNode(doc, *it)->parent, indexInParent(doc, *it) + 1,
                                                               std::move(extra)));
    }
    std::vector<std::unique_ptr<Command>> parts;
    parts.push_back(std::make_unique<ModifyShapesCommand>(std::move(changes)));
    for (auto& insert : inserts)
        parts.push_back(std::move(insert));
    return std::make_unique<CompositeCommand>(std::move(parts));
}
} // namespace structure
