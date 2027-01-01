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
// How many layers there are, at every level.
inline std::size_t layerCount(const Document& doc)
{
    std::size_t count = 0;
    auto add = [&](const Node& n) { count += isLayer(n.content) ? 1u : 0u; };
    walkNodes(doc, doc.root, add);
    return count;
}

// "Layer N", with N one above the highest number in use by any layer.
inline std::string nextLayerName(const Document& doc)
{
    int highest = 0;
    auto look = [&](const Node& n)
    {
        const std::string& name = n.info.name;
        if (isLayer(n.content) && name.starts_with("Layer ") && name.size() > 6 && name.size() < 16 &&
            std::all_of(name.begin() + 6, name.end(), [](char c) { return c >= '0' && c <= '9'; }))
            highest = std::max(highest, std::stoi(name.substr(6)));
    };
    walkNodes(doc, doc.root, look);
    return "Layer " + std::to_string(highest + 1);
}

// A new empty layer, `layerId`, just above the layer `above`, beside it. On top of
// the top level when `above` is not a layer, or lies in a hidden or locked layer.
// A top-level layer takes the next color, a sublayer its parent's.
inline std::unique_ptr<Command> insertLayer(const Document& doc, NodeId above, NodeId layerId)
{
    const Node* beside = findNode(doc, above);
    const Node* parent = beside && isLayer(beside->content) ? findNode(doc, beside->parent) : nullptr;
    if (!parent || (!isRoot(parent->content) && !isEditable(doc, parent->id)))
        parent = findNode(doc, doc.root);
    const auto it = std::find(parent->children.begin(), parent->children.end(), above);
    const std::size_t at = it == parent->children.end() ? parent->children.size()
                                                        : static_cast<std::size_t>(it - parent->children.begin()) + 1;
    Layer layer;
    layer.color = isRoot(parent->content) ? kLayerColors[layerCount(doc) % kLayerColors.size()]
                                          : layerColorOf(doc, parent->id);
    return std::make_unique<InsertNodesCommand>(
        parent->id, at, std::vector<Subtree>{Subtree{layerId, NodeInfo{nextLayerName(doc)}, layer, {}}});
}

// A new empty layer on top inside the layer `parent`. Nothing when that is not a
// layer that can be edited, or there would be no room for a shape in the new one.
inline std::unique_ptr<Command> insertSublayer(const Document& doc, NodeId parent, NodeId layerId)
{
    const Node* p = findNode(doc, parent);
    if (!p || !isLayer(p->content) || !isEditable(doc, parent) || depthOf(doc, parent) + 2 > kMaxDepth)
        return nullptr;
    Layer layer;
    layer.color = layerColorOf(doc, parent);
    return std::make_unique<InsertNodesCommand>(
        parent, p->children.size(), std::vector<Subtree>{Subtree{layerId, NodeInfo{nextLayerName(doc)}, layer, {}}});
}

// Takes a layer out with all it holds. Never the last top-level layer, nor a
// hidden or locked one.
inline std::unique_ptr<Command> removeLayer(const Document& doc, NodeId id)
{
    const Node* n = findNode(doc, id);
    if (!n || !isLayer(n->content) || !isEditable(doc, id) ||
        (n->parent == doc.root && findNode(doc, doc.root)->children.size() < 2))
        return nullptr;
    return std::make_unique<RemoveNodesCommand>(std::vector<NodeId>{id});
}

// Moves a layer among its siblings (for a sublayer, objects are siblings too).
inline std::unique_ptr<Command> moveLayer(const Document& doc, NodeId id, ZMove move)
{
    const Node* n = findNode(doc, id);
    if (!n || !isLayer(n->content) || !isEditable(doc, id))
        return nullptr;
    const std::vector<NodeId>& before = findNode(doc, n->parent)->children;
    std::vector<NodeId> after = arrangedOrder(before, {id}, move);
    if (after == before)
        return nullptr;
    return std::make_unique<ReorderChildrenCommand>(n->parent, before, std::move(after));
}

// The Layer Options dialog: name, color and switches, as one step. Works on a hidden
// or locked layer too (a template is locked, and this is how it stops being one).
// Becoming a template locks the layer; ceasing to be one unlocks it.
inline std::unique_ptr<Command> setLayerOptions(const Document& doc, NodeId id, const std::string& name, Layer options)
{
    const Node* n = findNode(doc, id);
    const Layer* layer = n ? std::get_if<Layer>(&n->content) : nullptr;
    if (!layer)
        return nullptr;
    options.color.a = 255;
    NodeInfo info = n->info;
    info.name = cleanName(name);
    if (options.isTemplate != layer->isTemplate)
        info.locked = options.isTemplate;
    std::vector<std::unique_ptr<Command>> parts;
    if (!(info == n->info))
        parts.push_back(std::make_unique<SetNodeInfoCommand>(id, n->info, std::move(info)));
    if (!(options == *layer))
        parts.push_back(std::make_unique<SetLayerCommand>(id, *layer, options));
    if (parts.empty())
        return nullptr;
    return std::make_unique<CompositeCommand>(std::move(parts));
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
