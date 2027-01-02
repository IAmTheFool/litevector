#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "core/document/node_name.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/document.hpp"

// The document as the lines of the Layers panel: the top of the stack first, a
// layer or group followed by what is in it when it is open. Layers start open and
// groups closed; `toggled` holds the ids the user has flipped.
struct LayerRow
{
    NodeId id = 0;
    int depth = 0; // 0 for a layer
    bool container = false;
    bool open = false;
};

// What a row says: the node's name, or what it is.
inline std::string layerRowLabel(const Node& n)
{
    if (!n.info.name.empty())
        return n.info.name;
    if (isLayer(n.content))
        return "Layer";
    if (isGroup(n.content))
        return "Group";
    const Shape* s = std::get_if<Shape>(&n.content);
    if (s && s->clipping)
        return "Clip path";
    if (const TextObject* text = s ? textOf(*s) : nullptr) // what it says, on one line
    {
        std::string line = text->text;
        for (char& c : line)
            if (c == '\n')
                c = ' ';
        return "T  " + cleanName(line);
    }
    return s && s->subpaths.size() > 1 ? "Compound path" : "Path";
}

// ASCII letters in lower case, for searching.
inline std::string lowered(std::string text)
{
    for (char& c : text)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return text;
}

// With a `query` only the rows whose label holds it show (upper and lower case
// alike), with the rows above them, all open.
inline std::vector<LayerRow> layerRows(const Document& doc, const std::set<NodeId>& toggled, const std::string& query = {})
{
    const std::string wanted = lowered(query);
    std::vector<LayerRow> out;
    auto visit = [&](auto&& self, NodeId id, int depth) -> void
    {
        const Node* n = findNode(doc, id);
        if (!n)
            return;
        const bool container = !isShape(n->content);
        const bool open = container && (!wanted.empty() || isLayer(n->content) != toggled.contains(id));
        const std::size_t mine = out.size();
        out.push_back({id, depth, container, open});
        if (open)
            for (auto it = n->children.rbegin(); it != n->children.rend(); ++it)
                self(self, *it, depth + 1);
        // Neither it nor anything under it matched: drop it again.
        if (!wanted.empty() && out.size() == mine + 1 && lowered(layerRowLabel(*n)).find(wanted) == std::string::npos)
            out.pop_back();
    };
    if (const Node* root = findNode(doc, doc.root))
        for (auto it = root->children.rbegin(); it != root->children.rend(); ++it)
            visit(visit, *it, 0);
    return out;
}

// The rows [first, last) that show in a view `height` tall, scrolled by `scroll`.
inline std::pair<std::size_t, std::size_t> visibleRows(double scroll, double rowHeight, double height, std::size_t count)
{
    const auto first = std::min(count, static_cast<std::size_t>(std::max(0.0, scroll) / rowHeight));
    const auto last = std::min(count, static_cast<std::size_t>(std::ceil((std::max(0.0, scroll) + height) / rowHeight)));
    return {first, std::max(first, last)};
}
