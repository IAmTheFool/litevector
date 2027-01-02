#pragma once
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/boolean/boolean.hpp"
#include "core/geometry/cutting.hpp"

// Cutting art apart. Each call is one undo step. A shape the engine cannot
// work on is left as it was.
namespace selops
{
namespace detail
{
// The edits gathered from several shapes.
struct Cuts
{
    std::vector<Shape> changed;
    std::vector<Placed> added;
    std::vector<NodeId> gone;

    // `before` becomes these pieces: none removes it.
    void replace(const Shape& before, std::vector<std::vector<Path>> pieces)
    {
        if (pieces.empty())
        {
            gone.push_back(before.id);
            return;
        }
        Shape s = before;
        s.live.reset();
        s.fillRule = ShapeFillRule::NonZero;
        s.subpaths = std::move(pieces.front());
        changed.push_back(s);
        for (std::size_t i = pieces.size(); i-- > 1;)
        {
            s.subpaths = std::move(pieces[i]);
            added.push_back(Placed{before.id, true, s});
        }
    }
    bool apply(Drawing& d)
    {
        return !(changed.empty() && gone.empty()) && d.replaceWithPieces(changed, std::move(added), gone);
    }
};

inline bool allClosed(const Shape& s)
{
    for (const Path& p : s.subpaths)
        if (!p.closed)
            return false;
    return true;
}

// Whether the Eraser and Knife may cut it: a mask and text are left alone.
inline bool canCut(const Shape& s) { return !s.clipping && !s.text.has_value(); }

inline BooleanOperand operandOf(const Shape& s) { return {livecorner::rounded(s.subpaths), s.fillRule}; }

// Whether the two overlap anywhere.
inline bool overlaps(const BooleanOperand& a, const BooleanOperand& b)
{
    const auto common = boolean::compute(a, b, BooleanOp::Intersect);
    return common && !common->empty();
}
} // namespace detail

// Takes what the nib covers out of the shapes: areas from closed shapes (a
// shape may fall into several), lengths from open paths.
inline bool erase(Drawing& d, const std::vector<NodeId>& ids, const Path& nib, double width)
{
    const auto area = cutting::swept(nib, width);
    if (!area)
        return false;
    const BooleanOperand eraser{*area};
    detail::Cuts cuts;
    for (const NodeId id : ids)
    {
        const Shape& s = *d.find(id);
        if (!detail::canCut(s))
            continue;
        if (detail::allClosed(s))
        {
            const BooleanOperand whole = detail::operandOf(s);
            if (!detail::overlaps(whole, eraser))
                continue;
            if (const auto left = boolean::compute(whole, eraser, BooleanOp::Subtract))
                cuts.replace(s, cutting::islands(*left));
            continue;
        }
        std::vector<std::vector<Path>> pieces;
        bool hit = false;
        for (const Path& p : s.subpaths)
            if (auto left = cutting::trim(p, nib, width / 2))
            {
                hit = true;
                for (Path& piece : *left)
                    pieces.push_back({std::move(piece)});
            }
            else
                pieces.push_back({p});
        if (hit)
            cuts.replace(s, std::move(pieces));
    }
    return cuts.apply(d);
}

// The Path Eraser: trims the outlines themselves, so a closed path opens.
inline bool erasePaths(Drawing& d, const std::vector<NodeId>& ids, const Path& nib, double width)
{
    detail::Cuts cuts;
    for (const NodeId id : ids)
    {
        const Shape& s = *d.find(id);
        if (!detail::canCut(s))
            continue;
        std::vector<Path> kept;
        bool hit = false;
        for (const Path& p : s.subpaths)
            if (auto left = cutting::trim(p, nib, width / 2))
            {
                hit = true;
                kept.insert(kept.end(), left->begin(), left->end());
            }
            else
                kept.push_back(p);
        if (hit)
            cuts.replace(s, kept.empty() ? std::vector<std::vector<Path>>{} : std::vector<std::vector<Path>>{kept});
    }
    return cuts.apply(d);
}

// The Knife: closed shapes the line crosses fall apart along it. The cut is a
// slit `slit` wide, far below what can be seen.
inline bool knife(Drawing& d, const std::vector<NodeId>& ids, const Path& line, double slit = 0.02)
{
    const auto area = cutting::swept(line, slit);
    if (!area)
        return false;
    detail::Cuts cuts;
    for (const NodeId id : ids)
    {
        const Shape& s = *d.find(id);
        if (!detail::canCut(s) || !detail::allClosed(s))
            continue;
        const BooleanOperand whole = detail::operandOf(s);
        const auto left = boolean::compute(whole, {*area}, BooleanOp::Subtract);
        if (!left)
            continue;
        auto pieces = cutting::islands(*left);
        if (pieces.size() > 1 || (pieces.size() == 1 && pieces[0].size() < s.subpaths.size())) // a ring opened
            cuts.replace(s, std::move(pieces));
    }
    return cuts.apply(d);
}

// The top selected shape cuts every closed shape under it, and goes away.
inline bool divideBelow(Drawing& d, Selection& sel)
{
    const std::vector<NodeId> ids = structure::editableShapes(d.document(), sel.shapeIds(d.document()));
    if (ids.empty() || !detail::allClosed(*d.find(ids.back())))
        return false;
    const NodeId top = ids.back();
    const BooleanOperand cutter = detail::operandOf(*d.find(top));
    detail::Cuts cuts;
    for (const Shape& s : d.shapes())
    {
        if (s.id == top)
            break;
        if (!detail::canCut(s) || !detail::allClosed(s) || !isSelectable(d.document(), s.id, 0))
            continue;
        const BooleanOperand whole = detail::operandOf(s);
        const auto in = boolean::compute(whole, cutter, BooleanOp::Intersect);
        const auto out = boolean::compute(whole, cutter, BooleanOp::Subtract);
        if (!in || !out || in->empty() || out->empty())
            continue;
        auto pieces = cutting::islands(*out);
        for (auto& piece : cutting::islands(*in))
            pieces.push_back(std::move(piece));
        cuts.replace(s, std::move(pieces));
    }
    if (cuts.changed.empty())
        return false;
    cuts.gone.push_back(top);
    cuts.apply(d);
    sel.clear();
    return true;
}
} // namespace selops
