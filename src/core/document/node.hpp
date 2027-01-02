#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>
#include "core/document/live_paint.hpp"
#include "core/document/node_id.hpp"
#include "core/document/shape.hpp"
#include "core/geometry/boolean/operand.hpp"

struct CompoundResult;  // compound_shape.hpp
struct LivePaintResult; // live_paint_result.hpp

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
// The colors new layers take in turn. The first is the selection blue.
inline constexpr std::array<Rgba8, 9> kLayerColors{{{40, 140, 255}, {235, 70, 70}, {60, 190, 90}, {230, 180, 20}, {190, 80, 220},
                                                    {20, 185, 190}, {240, 130, 40}, {235, 90, 160}, {130, 135, 145}}};
struct Layer // a container directly under the root or another layer
{
    Rgba8 color = kLayerColors[0]; // of the selection on it; always opaque
    bool printable = true;         // off: left out of the PDF
    bool isTemplate = false;       // for tracing: locked when set, and left out of every export
    bool dim = false;              // painted faded on the canvas
    friend bool operator==(const Layer&, const Layer&) = default;
};
struct Group // children, and how see-through they are as ONE picture
{
    float opacity = 1.0f; // 0 to 1; on top of each member's own
    BlendMode blend = BlendMode::Normal;
    bool compound = false; // painted as one shape (compound_shape.hpp)
    // Derived from the members, so not part of the value.
    mutable std::shared_ptr<const CompoundResult> cache{};
    std::optional<LivePaint> live{}; // set: a Live Paint group
    mutable std::shared_ptr<const LivePaintResult> liveCache{};
    friend bool operator==(const Group& a, const Group& b)
    {
        return a.opacity == b.opacity && a.blend == b.blend && a.compound == b.compound && a.live == b.live;
    }
};

// What every node has.
struct NodeInfo
{
    std::string name; // may be empty
    bool visible = true;
    bool locked = false;
    BooleanOp op = BooleanOp::Unite; // in a compound group: how it joins what is below
    std::uint32_t paintTag = 0;      // in a Live Paint group: what colors know it by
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

// Which node may hold which: the root holds layers, a layer holds layers, groups and
// shapes, a group holds groups and shapes, a shape holds nothing. The one place that rule is written.
inline bool canContain(const NodeContent& parent, const NodeContent& child)
{
    if (isRoot(parent))
        return isLayer(child);
    if (isLayer(parent))
        return isLayer(child) || isGroup(child) || isShape(child);
    if (isGroup(parent))
        return isGroup(child) || isShape(child);
    return false;
}
