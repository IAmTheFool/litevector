#pragma once
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>
#include "core/ops/corner_ops.hpp"
#include "core/tools/tool.hpp"

// The Direct Selection tool's work on a corner widget. It acts on the selected
// corners when the pressed anchor is one of them, else on all of its shape.
class CornerDrag
{
public:
    enum class Press
    {
        Miss,    // no widget there
        Drag,    // a drag began: one edit session, ended by the tool
        Changed, // Alt+click changed the corner type: nothing to drag
    };

    Press press(ToolContext& ctx, Point p, double tolerance, bool alt)
    {
        const auto all = cornerops::widgets(ctx.drawing, ctx.selection, ctx.pxScale);
        const auto hit = std::find_if(all.rbegin(), all.rend(), [&](const auto& w) { return distance(w.at, p) <= tolerance; });
        if (hit == all.rend())
            return Press::Miss;
        pressed_ = *hit;
        targets_.clear();
        const bool selected = ctx.selection.hasAnchor(pressed_.anchor);
        std::set<NodeId> ids;
        for (const cornerops::Widget& w : all)
            if (selected ? ctx.selection.hasAnchor(w.anchor) : w.anchor.shape == pressed_.anchor.shape)
            {
                targets_.push_back(w);
                ids.insert(w.anchor.shape);
            }
        if (alt)
        {
            changeType(ctx, ids);
            return Press::Changed;
        }
        ctx.drawing.beginEdit({ids.begin(), ids.end()});
        return Press::Drag;
    }

    // `d` is how far the pointer is from where it was pressed. Every target gets
    // the pressed corner's new radius, as far as it has room.
    void drag(ToolContext& ctx, Point d) const
    {
        const livecorner::Corner& c = pressed_.corner;
        double radius = c.radius + (d.x * c.inward.x + d.y * c.inward.y) * std::cos(c.turn / 2);
        if (radius < ctx.docDistance(1.0))
            radius = 0; // back at the corner
        std::map<NodeId, Shape> changed;
        for (const cornerops::Widget& w : targets_)
            if (const Shape* before = ctx.drawing.editStart(w.anchor.shape))
            {
                Shape& s = changed.try_emplace(w.anchor.shape, *before).first->second;
                s.subpaths[w.anchor.subpath].anchors[w.anchor.index].radius = std::clamp(radius, 0.0, w.corner.maxRadius);
            }
        for (auto& [id, s] : changed)
        {
            keepWhatFits(s);
            ctx.drawing.editShape(s);
        }
    }

private:
    // Neighbours share a side: store what is drawn, not what was asked for.
    void keepWhatFits(Shape& s) const
    {
        std::map<std::size_t, std::vector<livecorner::Corner>> fitted; // before any is rewritten
        for (const cornerops::Widget& w : targets_)
            if (w.anchor.shape == s.id && !fitted.contains(w.anchor.subpath))
                fitted[w.anchor.subpath] = livecorner::corners(s.subpaths[w.anchor.subpath]);
        for (const cornerops::Widget& w : targets_)
            if (w.anchor.shape == s.id)
                for (const livecorner::Corner& c : fitted[w.anchor.subpath])
                    if (c.index == w.anchor.index)
                        s.subpaths[w.anchor.subpath].anchors[c.index].radius = c.radius;
    }

    // Round, inverted, chamfer, and round again.
    void changeType(ToolContext& ctx, const std::set<NodeId>& ids) const
    {
        const Shape* from = ctx.drawing.find(pressed_.anchor.shape);
        const Anchor& a = from->subpaths[pressed_.anchor.subpath].anchors[pressed_.anchor.index];
        const auto next = static_cast<shape::CornerType>((static_cast<int>(a.corner) + 1) % 3);
        std::vector<Shape> changed;
        for (NodeId id : ids)
        {
            Shape s = *ctx.drawing.find(id);
            for (const cornerops::Widget& w : targets_)
                if (w.anchor.shape == id)
                    s.subpaths[w.anchor.subpath].anchors[w.anchor.index].corner = next;
            changed.push_back(std::move(s));
        }
        ctx.drawing.replaceShapes(changed);
    }

    cornerops::Widget pressed_;
    std::vector<cornerops::Widget> targets_;
};
