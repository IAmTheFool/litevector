#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>
#include "core/geometry/variable_stroke.hpp"
#include "core/tools/tool.hpp"

// Shapes the width of a stroke. Drag on a stroked path to put a width point
// there and pull it wider or narrower. A point's two knobs change its width
// (Alt: that side only); its middle slides it along the path; Alt-click on the
// middle removes it. One drag is one undo step. Points are shared by all the
// paths of a shape.
class WidthTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        reset();
        if (info.button != PointerButton::Left)
            return;
        const auto id = target(ctx, p);
        const Shape* s = id ? ctx.drawing.find(*id) : nullptr;
        if (!id || !s)   
            return;
        before_ = *s;
        press_ = p;
        ctx.selection.set({ctx.unitOf(*id)});
        const double reach = ctx.docDistance(kHitTolerance);
        const std::vector<Path> line = drawnPaths(before_).inExpression();
        // Knobs and middles of the points that are there.
        for (const Path& path : line)
        {
            const auto m = stroke::detail::measure(path);
            for (std::size_t i = 0; i < before_.style.widths.size(); ++i)
            {
                const WidthPoint& w = before_.style.widths[i];
                const Spot spot = spotAt(m, static_cast<double>(w.at), before_.style, w);
                const bool onLeft = distance(p, spot.left) <= reach, onRight = distance(p, spot.right) <= reach;
                const bool onMiddle = distance(p, spot.at) <= reach;
                if (!onLeft && !onRight && !onMiddle)
                    continue;
                index_ = i;
                path_ = path;
                if (onMiddle && info.mods.alt)
                    drag_ = Drag::Remove;
                else if (onMiddle)
                    drag_ = Drag::Slide;
                else
                {
                    drag_ = Drag::Width;
                    leftSide_ = onLeft && (!onRight || distance(p, spot.left) <= distance(p, spot.right));
                }
                show(before_);
                return;
            }
        }
        // A new point where the path was pressed.
        const auto near = nearest(line, p);
        if (!near || near->distance > reach + reachOf(before_.style) ||
            before_.style.widths.size() >= kMaxWidthPoints)
        {
            reset();
            return;
        }
        path_ = line[near->path];
        WidthPoint w = width::sample(before_.style.widths, near->at);
        index_ = width::insert(before_.style.widths, w);
        added_ = true;
        drag_ = Drag::Width;
        show(before_);
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (drag_ == Drag::None || drag_ == Drag::Remove)
            return;
        if (!moved_ && distance(press_, p) < ctx.docDistance(kDragThreshold))
            return;
        Shape s = before_;
        WidthProfile& widths = s.style.widths;
        const auto m = stroke::detail::measure(path_);
        if (drag_ == Drag::Width)
        {
            WidthPoint& w = widths[index_];
            const Spot spot = spotAt(m, static_cast<double>(w.at), s.style, w);
            const double half = static_cast<double>(s.style.strokeWidth) / 2;
            // A new point widens whichever way it is pulled; a knob stays on its side.
            const double pulled = dot(p - spot.at, spot.across);
            if (added_)
                leftSide_ = pulled >= 0;
            const double across = added_ ? std::fabs(pulled) : pulled * (leftSide_ ? 1 : -1);
            const float f = static_cast<float>(std::clamp(across / half, 0.0, static_cast<double>(kMaxWidthFactor)));
            if (info.mods.alt)
                (leftSide_ ? w.left : w.right) = f;
            else
            {
                // Both sides change by the same amount, so an uneven point stays so.
                const float change = f - (leftSide_ ? w.left : w.right);
                w.left = std::clamp(w.left + change, 0.0f, kMaxWidthFactor);
                w.right = std::clamp(w.right + change, 0.0f, kMaxWidthFactor);
            }
        }
        else if (const auto near = nearest({path_}, p))
        {
            // It stays between its neighbours.
            const float low = index_ > 0 ? widths[index_ - 1].at : 0.0f;
            const float high = index_ + 1 < widths.size() ? widths[index_ + 1].at : 1.0f;
            widths[index_].at = std::clamp(static_cast<float>(near->at), low, high);
        }
        begin(ctx);
        s.style.align = StrokeAlign::Center;
        ctx.drawing.editShape(s);
        show(s);
    }

    void pointerUp(ToolContext& ctx, Point, const PointerInfo&) override
    {
        if (drag_ == Drag::Remove || (added_ && !moved_)) // the press was the whole edit
        {
            Shape s = before_;
            if (drag_ == Drag::Remove)
                s.style.widths.erase(s.style.widths.begin() + static_cast<std::ptrdiff_t>(index_));
            begin(ctx);
            s.style.align = StrokeAlign::Center;
            ctx.drawing.editShape(s);
            show(s);
        }
        if (moved_)
            ctx.drawing.commitEdit();
        reset();
    }

    void cancel(ToolContext& ctx) override
    {
        if (moved_)
            ctx.drawing.cancelEdit();
        reset();
        clearShown();
    }

    void hover(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        const auto id = target(ctx, p);
        if (const Shape* s = id ? ctx.drawing.find(*id) : nullptr)
            show(*s);
        else
            clearShown();
    }

    void finish(ToolContext&) override { clearShown(); }

    void overlay(ToolOverlay& out) const override
    {
        for (const Spot& spot : shown_)
        {
            out.anchors.push_back(spot.at);
            out.handles.emplace_back(spot.at, spot.left);
            out.handles.emplace_back(spot.at, spot.right);
        }
    }

    unsigned previewRevision() const override { return rev_; }

private:
    enum class Drag
    {
        None,
        Width,
        Slide,
        Remove,
    };
    // A width point as it is seen: on the path, with the ends of its two sides.
    struct Spot
    {
        Point at, left, right, across; // across: towards the left side
    };
    struct Near
    {
        std::size_t path = 0;
        double at = 0, distance = 0;
    };

    static double reachOf(const ShapeStyle& st)
    {
        return static_cast<double>(st.strokeWidth) / 2 * width::widest(st.widths);
    }

    static Spot spotAt(const stroke::detail::Measured& m, double at, const ShapeStyle& st, const WidthPoint& w)
    {
        if (m.segments.empty())
            return {};
        const double length = at * m.length;
        std::size_t i = 0;
        while (i + 1 < m.segments.size() && length > m.starts[i + 1])
            ++i;
        const auto station = stroke::detail::station(
            m.segments[i], std::clamp(length - m.starts[i], 0.0, m.segments[i].length));
        const Point across = stroke::detail::normal(station.direction);
        const double half = static_cast<double>(st.strokeWidth) / 2;
        return {station.at, station.at + across * (half * static_cast<double>(w.left)),
                station.at - across * (half * static_cast<double>(w.right)), across};
    }

    // The place on the paths nearest to `p`, as a fraction of that path's length.
    static std::optional<Near> nearest(const std::vector<Path>& paths, Point p)
    {
        std::optional<Near> best;
        for (std::size_t k = 0; k < paths.size(); ++k)
        {
            const auto m = stroke::detail::measure(paths[k]);
            for (std::size_t i = 0; i < m.segments.size(); ++i)
            {
                const auto& s = m.segments[i];
                double along = 0, away = 0;
                if (s.c.isStraight())
                {
                    const Point d = s.c.p3 - s.c.p0;
                    const double t = std::clamp(dot(p - s.c.p0, d) / dot(d, d), 0.0, 1.0);
                    along = t * s.length;
                    away = distance(p, s.c.p0 + d * t);
                }
                else
                {
                    const auto hit = bezier::nearest(s.c, p);
                    const double slot = hit.t * 64;
                    const auto n = std::min<std::size_t>(static_cast<std::size_t>(slot), 63);
                    along = s.table[n] + (s.table[n + 1] - s.table[n]) * (slot - static_cast<double>(n));
                    away = hit.distance;
                }
                if (!best || away < best->distance)
                    best = Near{k, (m.starts[i] + along) / m.length, away};
            }
        }
        return best;
    }

    // The stroked shape meant: a selected one whose line or knobs are here, else
    // the one under the pointer.
    static std::optional<NodeId> target(const ToolContext& ctx, Point p)
    {
        const double reach = ctx.docDistance(kHitTolerance);
        for (const NodeId id : ctx.selection.shapeIds(ctx.drawing.document()))
            if (const Shape* s = ctx.drawing.find(id); s && s->style.stroke && ctx.pickable(id))
                if (const auto near = nearest(drawnPaths(*s).inExpression(), p);
                    near && near->distance <= reach + reachOf(s->style))
                    return id;
        const auto id = ctx.hit(p);
        const Shape* s = id ? ctx.drawing.find(*id) : nullptr;
        return s && s->style.stroke ? id : std::nullopt;
    }

    void begin(ToolContext& ctx)
    {
        if (!moved_)
            ctx.drawing.beginEdit({before_.id});
        moved_ = true;
    }

    void show(const Shape& s)
    {
        shown_.clear();
        const DrawnPaths held = drawnPaths(s);
        for (const Path& path : held)
        {
            const auto m = stroke::detail::measure(path);
            if (!m.segments.empty())
                for (const WidthPoint& w : s.style.widths)
                    shown_.push_back(spotAt(m, static_cast<double>(w.at), s.style, w));
        }
        ++rev_;
    }

    void clearShown()
    {
        if (shown_.empty())
            return;
        shown_.clear();
        ++rev_;
    }

    // Ends the gesture; the points stay on show.
    void reset()
    {
        drag_ = Drag::None;
        moved_ = added_ = false;
    }

    Drag drag_ = Drag::None;
    bool moved_ = false, added_ = false, leftSide_ = true;
    std::size_t index_ = 0;
    Shape before_; // as pressed, with the new point if there is one
    Path path_;    // the path of the point being changed
    Point press_;
    std::vector<Spot> shown_;
    unsigned rev_ = 0;
};
