#pragma once
#include <optional>
#include <string>
#include <algorithm>
#include <unordered_set>
#include "core/document/document.hpp"

// Whether a document keeps the rules of docs/document-model.md, as the first
// problem found (a short sentence) or nothing when it is sound. The tests call it
// after every edit and every undo, and the file reader uses the same rules.
inline bool validName(const std::string& name)
{
    if (name.size() > kMaxNameBytes)
        return false;
    return std::none_of(name.begin(), name.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7f; });
}

inline std::optional<std::string> validateDocument(const Document& doc)
{
    const Node* root = findNode(doc, doc.root);
    if (!root || !isRoot(root->content) || root->parent != 0)
        return "no root";
    if (doc.artboards.empty())
        return "no artboard";
    for (const Artboard& a : doc.artboards)
        if (a.width < 1 || a.height < 1 || !validName(a.name))
            return "bad artboard";
    if (root->children.empty())
        return "no layer";
    if (doc.guides.size() > kMaxGuides ||
        !std::all_of(doc.guides.begin(), doc.guides.end(), [](const Guide& g) { return guideSane(g); }))
        return "bad guides";
    if (!savedSelectionsSane(doc.savedSelections))
        return "bad saved selections";
    if (!swatchesSane(doc.swatches))
        return "bad swatches";

    std::unordered_set<NodeId> seen;
    std::optional<std::string> problem;
    auto visit = [&](auto&& self, const Node& n, int depth) -> void
    {
        if (problem)
            return;
        if (depth > kMaxDepth)
            return void(problem = "too deep");
        if (!seen.insert(n.id).second)
            return void(problem = "a node is reachable twice");
        if (!validName(n.info.name))
            return void(problem = "bad name");
        if (const Shape* s = std::get_if<Shape>(&n.content); s && s->id != n.id)
            return void(problem = "a shape's id differs from its node's");
        if (const Shape* s = std::get_if<Shape>(&n.content); s && s->live && !liveSane(*s->live))
            return void(problem = "a shape's live values are out of range");
        if (isGroup(n.content) && n.children.empty())
            return void(problem = "an empty group");
        for (NodeId c : n.children)
        {
            const Node* child = findNode(doc, c);
            if (!child)
                return void(problem = "a child is missing");
            if (child->parent != n.id)
                return void(problem = "a child names another parent");
            if (!canContain(n.content, child->content))
                return void(problem = "a node is in a parent that cannot hold it");
            self(self, *child, depth + 1);
        }
    };
    visit(visit, *root, 0);
    if (problem)
        return problem;
    for (const auto& [id, n] : doc.nodes)
        if (id != n.id)
            return "a node is filed under another id";
    if (seen.size() != doc.nodes.size())
        return "a node is not reachable from the root";
    return std::nullopt;
}
