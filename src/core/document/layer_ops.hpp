#pragma once
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "core/document/node_name.hpp"
#include "core/document/structure_ops.hpp"

// The edits the Layers panel needs beyond structure_ops.hpp, in the same form:
// the command that does it, or nothing when there is nothing to do.
namespace structure
{
// "Layer N", with N one above the highest number in use.
inline std::string nextLayerName(const Document& doc)
{
    int highest = 0;
    for (NodeId id : findNode(doc, doc.root)->children)
    {
        const std::string& name = findNode(doc, id)->info.name;
        if (name.starts_with("Layer ") && name.size() > 6 && name.size() < 16 &&
            std::all_of(name.begin() + 6, name.end(), [](char c) { return c >= '0' && c <= '9'; }))
            highest = std::max(highest, std::stoi(name.substr(6)));
    }
    return "Layer " + std::to_string(highest + 1);
}

// A new empty layer, `layerId`, just above the layer `above` (on top when that is
// not a layer).
inline std::unique_ptr<Command> insertLayer(const Document& doc, NodeId above, NodeId layerId)
{
    const Node& root = *findNode(doc, doc.root);
    const auto it = std::find(root.children.begin(), root.children.end(), above);
    const std::size_t at = it == root.children.end() ? root.children.size()
                                                     : static_cast<std::size_t>(it - root.children.begin()) + 1;
    return std::make_unique<InsertNodesCommand>(
        doc.root, at, std::vector<Subtree>{Subtree{layerId, NodeInfo{nextLayerName(doc)}, Layer{}, {}}});
}

// Takes a layer out with all it holds. Never the last layer, nor a hidden or
// locked one.
inline std::unique_ptr<Command> removeLayer(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    if (!n || !isLayer(n->content) || !isEditable(doc, id) || findNode(doc, doc.root)->children.size() < 2)
        return nullptr;
    return std::make_unique<RemoveNodesCommand>(std::vector<NodeId>{id});
}

// Moves a layer among the layers.
inline std::unique_ptr<Command> moveLayer(const Document& doc, NodeId id, ZMove move)
{
    const Node* n = findNode(doc, id);
    if (!n || !isLayer(n->content) || !isEditable(doc, id))
        return nullptr;
    const std::vector<NodeId>& before = findNode(doc, doc.root)->children;
    std::vector<NodeId> after = arrangedOrder(before, {id}, move);
    if (after == before)
        return nullptr;
    return std::make_unique<ReorderChildrenCommand>(doc.root, before, std::move(after));
}

// Names a layer, group or shape (the name is cleaned, see cleanName).
inline std::unique_ptr<Command> rename(const Document& doc, NodeId id, const std::string& name)
{
    const Node* n = findNode(doc, id);
    if (!n || isRoot(n->content) || !isEditable(doc, id))
        return nullptr;
    std::string after = cleanName(name);
    if (after == n->info.name)
        return nullptr;
    NodeInfo info = n->info;
    info.name = std::move(after);
    return std::make_unique<SetNodeInfoCommand>(id, n->info, std::move(info));
}

// Shows or hides a node, and locks or unlocks it (an empty value is left as it
// is). Unlike the other edits this works on a hidden or locked node too: that is
// how it is shown or unlocked again. Not for the root.
inline std::unique_ptr<Command> setFlags(const Document& doc, NodeId id, std::optional<bool> visible,
                                         std::optional<bool> locked)
{
    const Node* n = findNode(doc, id);
    if (!n || isRoot(n->content))
        return nullptr;
    NodeInfo info = n->info;
    info.visible = visible.value_or(info.visible);
    info.locked = locked.value_or(info.locked);
    if (info == n->info)
        return nullptr;
    return std::make_unique<SetNodeInfoCommand>(id, n->info, info);
}

// Replaces all the guides (at most kMaxGuides, all sane). Nothing when they are the same.
inline std::unique_ptr<Command> setGuides(const Document& doc, const std::vector<Guide>& guides)
{
    if (guides == doc.guides || guides.size() > kMaxGuides ||
        !std::all_of(guides.begin(), guides.end(), [](const Guide& g) { return guideSane(g); }))
        return nullptr;
    return std::make_unique<SetGuidesCommand>(doc.guides, guides);
}

// Replaces the saved selections (see savedSelectionsSane). Nothing when they are the same.
inline std::unique_ptr<Command> setSavedSelections(const Document& doc, const std::vector<SavedSelection>& sets)
{
    if (sets == doc.savedSelections || !savedSelectionsSane(sets))
        return nullptr;
    return std::make_unique<SetSavedSelectionsCommand>(doc.savedSelections, sets);
}

// Replaces all the swatches (see swatchesSane). Nothing when they are the same.
inline std::unique_ptr<Command> setSwatches(const Document& doc, const std::vector<Paint>& swatches)
{
    if (swatches == doc.swatches || !swatchesSane(swatches))
        return nullptr;
    return std::make_unique<SetSwatchesCommand>(doc.swatches, swatches);
}

// The first artboard's new size (already clamped). Nothing when it is that size.
inline std::unique_ptr<Command> resize(const Document& doc, int width, int height)
{
    if (width == doc.width() && height == doc.height())
        return nullptr;
    return std::make_unique<ResizeCommand>(doc.width(), doc.height(), width, height);
}

// Replaces some shapes and removes others, as one step.
inline std::unique_ptr<Command> modifyAndRemove(const Document& doc, const std::vector<Shape>& changed,
                                                const std::vector<NodeId>& gone)
{
    std::vector<ModifyShapesCommand::Change> changes;
    for (const Shape& after : changed)
        if (const Shape* before = findShape(doc, after.id); before && !(*before == after))
            changes.push_back({*before, after});
    std::vector<std::unique_ptr<Command>> parts;
    if (!changes.empty())
        parts.push_back(std::make_unique<ModifyShapesCommand>(std::move(changes)));
    if (auto cmd = remove(doc, gone))
        parts.push_back(std::move(cmd));
    if (parts.empty())
        return nullptr;
    return std::make_unique<CompositeCommand>(std::move(parts));
}
} // namespace structure
