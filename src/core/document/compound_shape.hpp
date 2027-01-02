#pragma once
// Compound shapes: a group marked `compound` is painted as one shape, made by
// applying each member's operation (NodeInfo::op) to what is below it, bottom
// first. The members are kept and stay editable. The result is cached in the
// group and rebuilt when a member differs from what it was built from, so no
// edit, undo or load has to remember to invalidate it.

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/document.hpp"
#include "core/geometry/boolean/boolean.hpp"

// What a result was built from, and the result.
struct CompoundResult
{
    struct Input // one shown node under the compound, depth first
    {
        int depth = 0;
        BooleanOp op = BooleanOp::Unite;
        bool compound = false;
        std::vector<Path> paths; // of a shape, as drawn
        ShapeFillRule fillRule = ShapeFillRule::NonZero;
        friend bool operator==(const Input&, const Input&) = default;
    };
    NodeId id = 0;
    std::vector<Input> inputs;
    ShapeStyle style;
    bool ok = false; // false: the engine could not combine them
    Shape shape;
};

inline const Shape* compoundShapeOf(const Document& doc, const Node& n);

namespace compound
{
// Whether the node takes part: shown, and not a clipping mask.
inline bool counts(const Node& n)
{
    const Shape* s = std::get_if<Shape>(&n.content);
    return n.info.visible && !(s && s->clipping);
}

inline void collect(const Document& doc, const Node& group, int depth, std::vector<CompoundResult::Input>& out)
{
    for (NodeId c : group.children)
    {
        const Node* n = findNode(doc, c);
        if (!n || !counts(*n))
            continue;
        const Group* g = std::get_if<Group>(&n->content);
        CompoundResult::Input in{depth, n->info.op, g && g->compound, {}, ShapeFillRule::NonZero};
        if (const Shape* s = std::get_if<Shape>(&n->content))
        {
            in.paths = drawnPaths(*s).inExpression();
            in.fillRule = drawnFillRule(*s);
        }
        out.push_back(std::move(in));
        collect(doc, *n, depth + 1, out);
    }
}

// `a` with `b` applied to it; nothing when the engine fails.
inline std::optional<BooleanOperand> apply(BooleanOperand a, BooleanOperand b, BooleanOp op)
{
    if (a.paths.empty())
        return (op == BooleanOp::Unite || op == BooleanOp::Exclude) ? std::move(b) : BooleanOperand{};
    if (b.paths.empty())
        return op == BooleanOp::Intersect ? BooleanOperand{} : std::move(a);
    std::optional<std::vector<Path>> paths = boolean::compute(a, b, op);
    if (!paths)
        return std::nullopt;
    return BooleanOperand{std::move(*paths), ShapeFillRule::NonZero};
}

// The area a node covers. An open path counts as closed.
inline std::optional<BooleanOperand> areaOf(const Document& doc, const Node& n)
{
    if (const Shape* s = std::get_if<Shape>(&n.content))
    {
        BooleanOperand out{drawnPaths(*s).inExpression(), drawnFillRule(*s)};
        std::erase_if(out.paths, [](const Path& p) { return p.anchors.size() < 2; });
        for (Path& p : out.paths)
            p.closed = true;
        return out;
    }
    const Group* g = std::get_if<Group>(&n.content);
    if (g && g->compound)
    {
        const Shape* s = compoundShapeOf(doc, n);
        if (!s)
            return std::nullopt;
        return BooleanOperand{s->subpaths, s->fillRule};
    }
    // A compound applies the members' operations; any other group unites them.
    BooleanOperand sum;
    for (NodeId c : n.children)
        if (const Node* child = findNode(doc, c); child && counts(*child))
        {
            std::optional<BooleanOperand> area = areaOf(doc, *child);
            if (!area)
                return std::nullopt;
            std::optional<BooleanOperand> next = apply(std::move(sum), std::move(*area), BooleanOp::Unite);
            if (!next)
                return std::nullopt;
            sum = std::move(*next);
        }
    return sum;
}

// The look: that of the topmost member that does not subtract, else the bottom one.
inline const ShapeStyle* styleOf(const Document& doc, const Node& n)
{
    if (const Shape* s = std::get_if<Shape>(&n.content))
        return &s->style;
    const Node* pick = nullptr;
    for (NodeId c : n.children)
        if (const Node* child = findNode(doc, c); child && counts(*child))
            if (!pick || child->info.op != BooleanOp::Subtract)
                pick = child;
    return pick ? styleOf(doc, *pick) : nullptr;
}

inline CompoundResult build(const Document& doc, const Node& group, std::vector<CompoundResult::Input> inputs,
                            const ShapeStyle& style)
{
    CompoundResult out{group.id, std::move(inputs), style, false, {}};
    out.shape.id = group.id;
    out.shape.style = style;
    BooleanOperand sum;
    bool first = true;
    for (NodeId c : group.children)
    {
        const Node* child = findNode(doc, c);
        if (!child || !counts(*child))
            continue;
        std::optional<BooleanOperand> area = areaOf(doc, *child);
        if (!area)
            return out;
        // The bottom member is what the others work on: its operation is not used.
        std::optional<BooleanOperand> next = apply(std::move(sum), std::move(*area), first ? BooleanOp::Unite : child->info.op);
        if (!next)
            return out;
        sum = std::move(*next);
        first = false;
    }
    out.shape.subpaths = std::move(sum.paths);
    out.shape.fillRule = sum.fillRule;
    out.ok = true;
    return out;
}
} // namespace compound

// The shape a compound group is painted as. Null when the node is not one, or
// when the engine failed (the members are then painted as they are). Valid until
// the next edit.
inline const Shape* compoundShapeOf(const Document& doc, const Node& n)
{
    const Group* g = std::get_if<Group>(&n.content);
    if (!g || !g->compound)
        return nullptr;
    std::vector<CompoundResult::Input> inputs;
    compound::collect(doc, n, 0, inputs);
    const ShapeStyle* found = compound::styleOf(doc, n);
    const ShapeStyle style = found ? *found : ShapeStyle{};
    if (!g->cache || g->cache->id != n.id || g->cache->inputs != inputs || !(g->cache->style == style))
        g->cache = std::make_shared<const CompoundResult>(compound::build(doc, n, std::move(inputs), style));
    return g->cache->ok ? &g->cache->shape : nullptr;
}

// The result of the outermost compound the node is inside, or null.
inline const Shape* enclosingCompoundShape(const Document& doc, NodeId id)
{
    const Shape* out = nullptr;
    const Node* n = findNode(doc, id);
    for (n = n ? findNode(doc, n->parent) : nullptr; n; n = findNode(doc, n->parent))
        if (const Shape* s = compoundShapeOf(doc, *n))
            out = s;
    return out;
}
