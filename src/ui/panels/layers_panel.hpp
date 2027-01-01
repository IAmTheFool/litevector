#pragma once
#include <algorithm>
#include <memory>
#include <string>
#include <tuple>
#include <vector>
#include "liteui.hpp"
#include "state/layer_commands.hpp"
#include "ui/color_convert.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/button.hpp"

// The Layers panel: the layers and what is in them, top of the stack
// first, with buttons to add (beside or inside), delete, move, rename and set options. The list is one canvas
// that paints only the rows in view. Press a row to select it (Ctrl or Shift
// adds), its triangle to open or close it, the eye to show or hide it, the lock
// to lock or unlock it, double-click to rename (a layer: its options). The bar at
// the left is the color of the row's layer, wider on the active layer.
// Pinned in memory: the callbacks capture `this`.
class LayersPanel
{
public:
    LayersPanel(AppState& state, DamagePoller& damage) : state_(state)
    {
        panel_.style.direction = FlexDirection::Column;
        panel_.style.width = Size::pixel(kWidth);
        panel_.style.flexShrink = 0;
        panel_.style.backgroundColor = Color{45, 45, 48};

        panel_.addChild(makeList(damage));
        panel_.addChild(makeButtons());
    }
    LayersPanel(const LayersPanel&) = delete;
    LayersPanel& operator=(const LayersPanel&) = delete;

    View& view() { return panel_; }

private:
    static constexpr float kWidth = 220;
    static constexpr float kRow = 24;
    static constexpr float kIndent = 14;
    static constexpr float kArrow = 18; // the width that opens and closes a row
    static constexpr float kIcon = 22;  // the width of the eye, and of the lock, at the right end of a row

    std::vector<LayerRow> rows() const { return layerRows(state_.drawing.document(), state_.layersToggled); }

    double maxScroll(std::size_t count) const
    {
        return std::max(0.0, static_cast<double>(count) * static_cast<double>(kRow) - static_cast<double>(height_));
    }

    // The row at this height in the list, or nothing below the last one.
    std::optional<LayerRow> rowAt(float y) const
    {
        const auto all = rows();
        const double at = (static_cast<double>(y) + state_.layersScroll) / static_cast<double>(kRow);
        if (at < 0 || at >= static_cast<double>(all.size()))
            return std::nullopt;
        return all[static_cast<std::size_t>(at)];
    }

    static bool onArrow(const LayerRow& r, float x)
    {
        const float left = static_cast<float>(r.depth) * kIndent;
        return r.container && x >= left && x < left + kArrow;
    }

    View makeList(DamagePoller& damage)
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
        list.onPointerDown = [this](PointerEvent& e)
        {
            e.stopPropagation();
            if (e.button != MouseButton::Left || state_.overlays().dialogOpen())
                return;
            const auto row = rowAt(e.y);
            if (!row)
                return;
            if (e.x >= width_ - kIcon)
                layercmd::toggleLocked(state_, row->id);
            else if (e.x >= width_ - 2 * kIcon)
                layercmd::toggleVisible(state_, row->id);
            else if (onArrow(*row, e.x))
                layercmd::toggleOpen(state_, row->id);
            else
                layercmd::clickRow(state_, row->id, e.mods.ctrl || e.mods.shift);
        };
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
            state_.layersScroll = std::clamp(state_.layersScroll + static_cast<double>(e.dy), 0.0, maxScroll(rows().size()));
            ++state_.layersRevision;
        };
        return list;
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
                triangle(ctx, x + kArrow / 2 + 1, y + kRow / 2, r.open);
            ctx.save(); // a long name stops short of the icons
            ctx.beginPath();
            ctx.rect(0, y, width_ - 2 * kIcon, kRow);
            ctx.clip();
            ctx.setFillColor(isEditable(doc, r.id) ? Color{225, 225, 228} : Color{120, 120, 125});
            ctx.fillText(layerRowLabel(*n), x + kArrow + 4, y + kRow / 2);
            ctx.restore();
            eye(ctx, width_ - 1.5f * kIcon, y + kRow / 2, n->info.visible);
            lock(ctx, width_ - 0.5f * kIcon, y + kRow / 2, n->info.locked);
        }
    }

    static constexpr Color kOn{225, 225, 228};
    static constexpr Color kOff{95, 95, 100};

    // An open eye when shown; a faint one with a slash when hidden.
    static void eye(CanvasContext& ctx, float cx, float cy, bool shown)
    {
        ctx.setStrokeColor(shown ? kOn : kOff);
        ctx.setFillColor(shown ? kOn : kOff);
        ctx.setLineWidth(1.3f);
        ctx.beginPath();
        ctx.ellipse(cx, cy, 6.5f, 3.8f, 0, 0, 6.2831853f);
        ctx.stroke();
        if (shown)
        {
            ctx.beginPath();
            ctx.arc(cx, cy, 1.9f, 0, 6.2831853f);
            ctx.fill();
        }
        else
        {
            ctx.beginPath();
            ctx.moveTo(cx - 5, cy + 5);
            ctx.lineTo(cx + 5, cy - 5);
            ctx.stroke();
        }
    }

    // A closed lock when locked; a faint open one when not.
    static void lock(CanvasContext& ctx, float cx, float cy, bool locked)
    {
        ctx.setStrokeColor(locked ? kOn : kOff);
        ctx.setFillColor(locked ? kOn : kOff);
        ctx.setLineWidth(1.3f);
        ctx.beginPath();
        ctx.arc(cx, cy - 1.5f, 3.0f, 3.1415927f, 6.2831853f);
        ctx.stroke();
        if (!locked) // the open shackle: one side lifted
        {
            ctx.beginPath();
            ctx.moveTo(cx + 3, cy - 1.5f);
            ctx.lineTo(cx + 3, cy - 4.5f);
            ctx.stroke();
        }
        ctx.beginPath();
        ctx.rect(cx - 4.5f, cy - 1.5f, 9, 6.5f);
        if (locked)
            ctx.fill();
        else
            ctx.stroke();
    }

    static void triangle(CanvasContext& ctx, float cx, float cy, bool open)
    {
        ctx.setFillColor(Color{170, 170, 175});
        ctx.beginPath();
        if (open)
        {
            ctx.moveTo(cx - 4, cy - 2);
            ctx.lineTo(cx + 4, cy - 2);
            ctx.lineTo(cx, cy + 3);
        }
        else
        {
            ctx.moveTo(cx - 2, cy - 4);
            ctx.lineTo(cx + 3, cy);
            ctx.lineTo(cx - 2, cy + 4);
        }
        ctx.closePath();
        ctx.fill();
    }

    // Three rows: fewer do not fit the panel's width.
    View makeButtons()
    {
        View box;
        box.style.direction = FlexDirection::Column;
        box.style.gap = 4;
        box.style.padding = EdgeInsets{6, 6, 6, 6};
        View edit = buttonRow();
        add(edit, "New", [this] { layercmd::addLayer(state_); });
        add(edit, "Sublayer", [this] { layercmd::addSublayer(state_); });
        add(edit, "Delete", [this] { layercmd::remove(state_); });
        View about = buttonRow();
        add(about, "Rename", [this] { layercmd::askRename(state_, layercmd::target(state_)); });
        add(about, "Options", [this] { layercmd::askOptions(state_, state_.scope.layer(state_.drawing.document())); });
        View order = buttonRow();
        add(order, "Up", [this] { layercmd::move(state_, ZMove::Forward); });
        add(order, "Down", [this] { layercmd::move(state_, ZMove::Backward); });
        box.addChild(std::move(edit));
        box.addChild(std::move(about));
        box.addChild(std::move(order));
        return box;
    }

    static View buttonRow()
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 4;
        return row;
    }

    void add(View& row, const std::string& label, std::function<void()> run)
    {
        View b = makeButton(label, Color{70, 70, 75}, Color{90, 90, 96},
                            [this, run = std::move(run)]
                            {
                                if (!state_.overlays().dialogOpen())
                                    run();
                            });
        b.style.padding = EdgeInsets{5, 8, 5, 8};
        row.addChild(std::move(b));
    }

    struct Key
    {
        unsigned drawing = ~0u, selection = 0, panel = 0;
        NodeId active = 0, isolation = 0;
        friend bool operator==(const Key&, const Key&) = default;
    };

    AppState& state_;
    Key painted_;
    float height_ = 0, width_ = 220; // of the list, as last painted
    View panel_;
};
