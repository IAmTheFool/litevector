#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>
#include "liteui.hpp"
#include "state/layer_drag.hpp"
#include "ui/color_convert.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/layers_icons.hpp"
#include "ui/panels/layers_thumbnails.hpp"

// The list of the Layers panel: one canvas that paints only the rows in view, top
// of the stack first. Press a row to select it (Ctrl or Shift adds), its triangle
// to open or close it, the eye to show or hide it, the lock to lock or unlock it,
// double-click to rename (a layer: its options). Drag a row to move it (Esc: leave it). The bar
// at the left is the color of the row's layer, wider on the active layer.
// Pinned in memory: the callbacks capture `this`.
class LayersList
{
public:
    static constexpr float kRow = 24;

    explicit LayersList(AppState& state) : state_(state)
    {
        state_.cancelRowDrag = [this]
        {
            const bool moving = drag_.moving;
            endDrag(); // the release that follows finds no drag
            return moving;
        };
    }
    LayersList(const LayersList&) = delete;
    LayersList& operator=(const LayersList&) = delete;

    float height() const { return height_; } // as last painted

    View make(DamagePoller& damage)
    {
        View list;
        list.isCanvas = true;
        list.style.flexGrow = 1;
        list.style.width = Size::full();
        list.style.backgroundColor = Color{37, 37, 40};
        list.onPaint = [this](CanvasContext& ctx) { paint(ctx); };
        list.canvasDamage = damage.watch(
            [this]
            {
                const Key now{state_.drawing.revision(), state_.selection.revision(), state_.layersRevision,
                              state_.scope.layer(state_.drawing.document()), state_.scope.isolationRoot};
                if (now == painted_)
                    return false;
                painted_ = now;
                return true;
            });
        list.onPointerDown = [this](PointerEvent& e) { press(e); };
        list.onPointerMove = [this](PointerEvent& e) { move(e); };
        list.onPointerUp = [this](PointerEvent& e) { release(e); };
        list.onPointerCancel = [this](PointerEvent&) { endDrag(); };
        list.onDoubleClick = [this](PointerEvent& e)
        {
            if (const auto row = rowAt(e.y); row && !onArrow(*row, e.x) && e.x < width_ - 2 * kIcon)
            {
                const Node* n = findNode(state_.drawing.document(), row->id);
                if (n && isLayer(n->content))
                    layercmd::askOptions(state_, row->id);
                else
                    layercmd::askRename(state_, row->id);
            }
        };
        list.onWheel = [this](WheelEvent& e)
        {
            e.stopPropagation();
            scrollBy(static_cast<double>(e.dy));
        };
        return list;
    }

private:
    static constexpr float kIndent = 14;
    static constexpr float kArrow = 18; // the width that opens and closes a row
    static constexpr float kThumb = 18;
    static constexpr float kIcon = 22;  // the width of the eye, and of the lock, at the right end of a row
    static constexpr float kSlop = 4;   // a press moves this far before it is a drag

    struct Drag
    {
        NodeId row = 0;       // pressed, 0: none
        bool click = false;   // the press is still to be treated as a click, on release
        bool moving = false;
        float x = 0, y = 0;   // of the press
        std::vector<NodeId> ids;
        std::optional<LayerDropTarget> target;
    };

    std::vector<LayerRow> rows() const
    {
        return layerRows(state_.drawing.document(), state_.layersToggled, state_.layersSearch);
    }

    double maxScroll(std::size_t count) const
    {
        return std::max(0.0, static_cast<double>(count) * static_cast<double>(kRow) - static_cast<double>(height_));
    }

    void scrollBy(double by)
    {
        state_.layersScroll = std::clamp(state_.layersScroll + by, 0.0, maxScroll(rows().size()));
        ++state_.layersRevision;
    }

    // The pointer's place in rows from the top of the first one.
    double rowsDown(float y) const { return (static_cast<double>(y) + state_.layersScroll) / static_cast<double>(kRow); }

    // The row at this height in the list, or nothing below the last one.
    std::optional<LayerRow> rowAt(float y) const
    {
        const auto all = rows();
        const double at = rowsDown(y);
        if (at < 0 || at >= static_cast<double>(all.size()))
            return std::nullopt;
        return all[static_cast<std::size_t>(at)];
    }

    static bool onArrow(const LayerRow& r, float x)
    {
        const float left = static_cast<float>(r.depth) * kIndent;
        return r.container && x >= left && x < left + kArrow;
    }

    void press(PointerEvent& e)
    {
        e.stopPropagation();
        endDrag();
        if (e.button != MouseButton::Left || state_.overlays().dialogOpen())
            return;
        const auto row = rowAt(e.y);
        if (!row)
            return;
        const bool extend = e.mods.ctrl || e.mods.shift;
        if (e.x >= width_ - kIcon)
            layercmd::toggleLocked(state_, row->id);
        else if (e.x >= width_ - 2 * kIcon)
            layercmd::toggleVisible(state_, row->id);
        else if (onArrow(*row, e.x))
            layercmd::toggleOpen(state_, row->id);
        else
        {
            // A press on a selected row waits: it may drag the whole selection.
            const bool waits = !extend && state_.selection.has(row->id);
            if (!waits)
                layercmd::clickRow(state_, row->id, extend);
            // Ctrl or Shift that took the row out of the selection drags nothing.
            if (extend && !state_.selection.has(row->id) && !isLayerRow(row->id))
                return;
            drag_ = {row->id, waits, false, e.x, e.y, layercmd::dragged(state_, row->id), std::nullopt};
        }
    }

    bool isLayerRow(NodeId id) const
    {
        const Node* n = findNode(state_.drawing.document(), id);
        return n && isLayer(n->content);
    }

    void move(PointerEvent& e)
    {
        e.stopPropagation();
        if (drag_.row == 0)
            return;
        if (!drag_.moving && std::hypot(e.x - drag_.x, e.y - drag_.y) < kSlop)
            return;
        drag_.moving = true;
        if (e.y < kRow / 2) // near an edge the list follows
            scrollBy(-static_cast<double>(kRow) / 2);
        else if (e.y > height_ - kRow / 2)
            scrollBy(static_cast<double>(kRow) / 2);
        const bool inside = e.x >= 0 && e.x < width_ && e.y >= 0 && e.y < height_;
        drag_.target = inside ? layerDropFor(state_, rows(), drag_.ids, rowsDown(e.y)) : std::nullopt;
        ++state_.layersRevision;
    }

    void release(PointerEvent& e)
    {
        e.stopPropagation();
        const Drag done = drag_;
        endDrag();
        if (done.row == 0 || state_.overlays().dialogOpen())
            return;
        if (done.moving && done.target)
            layercmd::drop(state_, done.ids, done.target->id, done.target->where);
        else if (!done.moving && done.click)
            layercmd::clickRow(state_, done.row, false);
    }

    void endDrag()
    {
        if (drag_.moving)
            ++state_.layersRevision; // take the mark off
        drag_ = {};
    }

    void paint(CanvasContext& ctx)
    {
        height_ = ctx.height();
        width_ = ctx.width();
        const Document& doc = state_.drawing.document();
        const auto all = rows();
        // Rows may have gone since the last scroll.
        state_.layersScroll = std::min(state_.layersScroll, maxScroll(all.size()));
        const NodeId active = state_.scope.layer(doc);

        ctx.setFont("", 13);
        ctx.setTextAlign(TextAlign::Start);
        ctx.setTextBaseline(TextBaseline::Middle);
        const auto [first, last] = visibleRows(state_.layersScroll, kRow, height_, all.size());
        for (std::size_t i = first; i < last; ++i)
        {
            const LayerRow& r = all[i];
            const Node* n = findNode(doc, r.id);
            if (!n)
                continue;
            const float y = static_cast<float>(static_cast<double>(i) * static_cast<double>(kRow) - state_.layersScroll);
            const float x = static_cast<float>(r.depth) * kIndent;
            if (state_.selection.has(r.id))
            {
                ctx.setFillColor(Color{9, 71, 113});
                ctx.fillRect(0, y, ctx.width(), kRow);
            }
            else if (r.id == active)
            {
                ctx.setFillColor(Color{62, 62, 68});
                ctx.fillRect(0, y, ctx.width(), kRow);
            }
            ctx.setFillColor(toColor(layerColorOf(doc, r.id)));
            ctx.fillRect(0, y, r.id == active ? 6.0f : 3.0f, kRow);
            if (r.container && !n->children.empty())
                layericons::triangle(ctx, x + kArrow / 2 + 1, y + kRow / 2, r.open);
            ctx.save(); // a deep row or a long name stops short of the icons
            ctx.beginPath();
            ctx.rect(0, y, width_ - 2 * kIcon, kRow);
            ctx.clip();
            thumbnails_.draw(ctx, doc, state_.drawing.revision(), r.id, x + kArrow, y + (kRow - kThumb) / 2, kThumb);
            ctx.setFillColor(isEditable(doc, r.id) ? Color{225, 225, 228} : Color{120, 120, 125});
            ctx.fillText(layerRowLabel(*n), x + kArrow + kThumb + 5, y + kRow / 2);
            ctx.restore();
            layericons::eye(ctx, width_ - 1.5f * kIcon, y + kRow / 2, n->info.visible);
            layericons::lock(ctx, width_ - 0.5f * kIcon, y + kRow / 2, n->info.locked);
        }
        paintDropMark(ctx, all);
    }

    // A box around the container that would take the rows, or a line where they
    // would go.
    void paintDropMark(CanvasContext& ctx, const std::vector<LayerRow>& all)
    {
        if (!drag_.target || drag_.target->row >= all.size())
            return;
        const float y = static_cast<float>(static_cast<double>(drag_.target->row) * static_cast<double>(kRow) -
                                           state_.layersScroll);
        const float x = static_cast<float>(all[drag_.target->row].depth) * kIndent + kArrow;
        ctx.setStrokeColor(Color{90, 170, 255});
        ctx.setLineWidth(2);
        ctx.beginPath();
        if (drag_.target->where == structure::DropWhere::Into)
            ctx.rect(1, y + 1, width_ - 2, kRow - 2);
        else
        {
            const float line = drag_.target->where == structure::DropWhere::Above ? y + 1 : y + kRow - 1;
            ctx.moveTo(x, line);
            ctx.lineTo(width_, line);
        }
        ctx.stroke();
    }

    struct Key
    {
        unsigned drawing = ~0u, selection = 0, panel = 0;
        NodeId active = 0, isolation = 0;
        friend bool operator==(const Key&, const Key&) = default;
    };

    AppState& state_;
    Key painted_;
    Drag drag_;
    LayerThumbnails thumbnails_;
    float height_ = 0, width_ = 220; // of the list, as last painted
};
