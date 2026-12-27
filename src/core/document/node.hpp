#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <variant>
#include <vector>
#include "core/document/node_id.hpp"
#include "core/document/shape.hpp"

// The pieces of the document tree (docs/document-model.md). Layers, groups and
// shapes are nodes; the document holds them in a table and each node lists its
// children by id, bottom first.

// How deep the tree may go: the root is level 0, so a shape in a group in a layer
// is at level 3. Reading a file and Group stop at this, so no recursion over the
// tree can run away.
inline constexpr int kMaxDepth = 64;
// The longest name of a node or an artboard, in bytes.
inline constexpr std::size_t kMaxNameBytes = 256;

struct Root // hidden; its children are the layers
{
    friend bool operator==(const Root&, const Root&) = default;
};
struct Layer // a top-level container
{
    friend bool operator==(const Layer&, const Layer&) = default;
};
struct Group // children, and how see-through they are as ONE picture
{
    float opacity = 1.0f; // 0 to 1; on top of each member's own
    BlendMode blend = BlendMode::Normal;
    friend bool operator==(const Group&, const Group&) = default;
};

// What every node has.
struct NodeInfo
{
    std::string name; // may be empty
    bool visible = true;
    bool locked = false;
    friend bool operator==(const NodeInfo&, const NodeInfo&) = default;
};

using NodeContent = std::variant<Root, Layer, Group, Shape>;

struct Node
{
    NodeId id = 0;
    NodeId parent = 0; // 0 only for the root
    std::vector<NodeId> children;
    NodeInfo info;
    NodeContent content;
    friend bool operator==(const Node&, const Node&) = default;
};

// A page of the document.
struct Artboard
{
    std::string name;
    int x = 0, y = 0, width = 0, height = 0;
    friend bool operator==(const Artboard&, const Artboard&) = default;
};

// A subtree as a plain value, without live links. Used to put nodes in, to copy
// and paste, to read a file, and to keep removed nodes for undo. `id` is 0 for a
// node that has no id yet (the drawing gives one) and non-zero when undo brings a
// node back with the id it had.
struct Subtree
{
    NodeId id = 0;
    NodeInfo info;
    NodeContent content;
    std::vector<Subtree> children;
    friend bool operator==(const Subtree&, const Subtree&) = default;
};

// Levels below the subtree's root: 0 for a shape, 1 for a group of shapes.
inline int subtreeHeight(const Subtree& t)
{
    int h = 0;
    for (const Subtree& c : t.children)
        h = std::max(h, 1 + subtreeHeight(c));
    return h;
}

inline bool isShape(const NodeContent& c) { return std::holds_alternative<Shape>(c); }
inline bool isGroup(const NodeContent& c) { return std::holds_alternative<Group>(c); }
inline bool isLayer(const NodeContent& c) { return std::holds_alternative<Layer>(c); }
inline bool isRoot(const NodeContent& c) { return std::holds_alternative<Root>(c); }

// Which node may hold which: the root holds layers, a layer and a group hold groups
// and shapes, a shape holds nothing. The one place that rule is written.
inline bool canContain(const NodeContent& parent, const NodeContent& child)
{
    if (isRoot(parent))
        return isLayer(child);
    if (isLayer(parent) || isGroup(parent))
        return isGroup(child) || isShape(child);
    return false;
}
