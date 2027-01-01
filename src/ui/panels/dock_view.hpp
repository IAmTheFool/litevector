#pragma once
// The dock: the column right of the canvas and the floating panels. Nothing is
// ever added to or taken out of the view tree: there is one tab strip per
// possible group and one frame per panel, all absolute children of the column,
// and the layout (state.dock) says where each is and whether it shows. See
// core/workspace/dock_place.hpp for the geometry.
//
// Press a tab to bring its panel forward, the arrow to collapse the group, the
// cross to hide the panel in front. Drag a tab to move one panel, or the empty
// part of a strip to move the group: onto another strip to tab them, into the
// column to dock, anywhere else to float.
// Pinned in memory: the callbacks capture `this`.

#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <optional>
#include <utility>
#include <vector>
#include <utility>
#include "liteui.hpp"
#include "core/workspace/dock_place.hpp"
#include "state/app_state.hpp"
#include "state/pathfinder_grid.hpp"
#include "state/swatch_grid.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/dock_paint.hpp"
#include "ui/panels/transform_panel.hpp"

class DockView
{
public:
    // `contents` is the panels' views, in PanelId order.
    DockView(AppState& state, DamagePoller& damage, const std::array<View*, kPanelCount>& contents) : state_(state)
    {
        column_.style.width = std::function<Size()>([this] { return Size::pixel(dock::columnWidth(state_.dock)); });
        column_.style.flexShrink = 0;
        column_.style.backgroundColor = Color{45, 45, 48};
        // The column tells where the area under the bars ends, which floating
        // panels are placed in.
        column_.onLayout = [this](float x, float y, float w, float h)
        {
            if (x + w == areaW_ && h == areaH_ && x == columnX_ && y == top_)
                return;
            columnX_ = x;
            top_ = y;
            areaW_ = x + w;
            areaH_ = h;
            if (LiteUI::current())
                LiteUI::current()->wake(); // place the panels again with the new size
        };
        for (std::size_t p = 0; p < kPanelCount; ++p)
            column_.addChild(makeFrame(static_cast<PanelId>(p), *contents[p]));
        for (std::size_t g = 0; g < kPanelCount; ++g)
            column_.addChild(makeStrip(g, damage));
        column_.addChild(makeMarker());
    }
    DockView(const DockView&) = delete;
    DockView& operator=(const DockView&) = delete;

    View& view() { return column_; }

private:
    static constexpr float kDragStart = 5;
    dock::Heights heights() const
    {
        return {TransformPanel::kHeight, swatchgrid::height(state_.drawing.document().swatches.size()),
                pathfindergrid::kHeight, 0.0f, AlignPanel::kHeight};
    }

    std::vector<dock::Place> places() const { return dock::place(state_.dock, heights(), areaW_, areaH_); }

    std::optional<dock::Place> placeOfGroup(std::size_t group) const
    {
        for (const dock::Place& p : places())
            if (p.group == group)
                return p;
        return std::nullopt;
    }

    dock::Drop drop() const
    {
        const auto& d = state_.dockDrag;
        return dock::dropAt(state_.dock, heights(), areaW_, areaH_, d.source, d.x, d.y, d.grabX, d.grabY);
    }

    // A group being dragged whole that is floating follows the pointer.
    std::pair<float, float> offset(const dock::Place& p) const
    {
        const auto& d = state_.dockDrag;
        if (!d.dragging || !p.floating || p.group != state_.dock.groupOf(d.source.panel) ||
            !(d.source.wholeGroup || state_.dock.groups()[p.group].panels.size() == 1))
            return {p.x, p.y};
        return {d.x - d.grabX, d.y - d.grabY};
    }

    // Floating groups lie over the docked ones, later ones on top, all below the menus.
    static int depth(const dock::Place& p) { return p.floating ? 10 + static_cast<int>(p.group) : 1; }

    static void absolute(View& v)
    {
        v.style.position = Position::Absolute;
        v.style.width = Size::pixel(dock::kWidth);
        v.style.flexShrink = 0;
    }

    // Presses and the wheel over a panel do not reach the canvas under it.
    static void opaque(View& v)
    {
        v.style.cursor = Cursor::Default;
        v.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
        v.onPointerMove = [](PointerEvent& e) { e.stopPropagation(); };
        v.onWheel = [](WheelEvent& e) { e.stopPropagation(); };
    }

    // Puts `v` where `where` says for this group or panel, or hides it.
    void follow(View& v, std::function<std::optional<dock::Place>()> where, float below)
    {
        v.style.display = std::function<Display()>([where] { return where() ? Display::Flex : Display::None; });
        v.style.left = std::function<float()>(
            [this, where]
            {
                const auto p = where();
                return p ? offset(*p).first - columnX_ : 0.0f;
            });
        v.style.top = std::function<float()>(
            [this, where, below]
            {
                const auto p = where();
                return p ? offset(*p).second + below : 0.0f;
            });
        v.style.zIndex = std::function<int()>(
            [where]
            {
                const auto p = where();
                return p ? depth(*p) : 1;
            });
    }

    View makeFrame(PanelId id, View& content)
    {
        const auto where = [this, id]() -> std::optional<dock::Place>
        {
            for (const dock::Place& p : places())
                if (p.shown == id && !p.collapsed)
                    return p;
            return std::nullopt;
        };
        View frame;
        absolute(frame);
        opaque(frame);
        frame.style.direction = FlexDirection::Column;
        frame.style.backgroundColor = Color{45, 45, 48};
        frame.style.height = std::function<Size()>(
            [where]
            {
                const auto p = where();
                return Size::pixel(p ? p->contentHeight : 0.0f);
            });
        follow(frame, where, dock::kHeader);
        if (panelInfo(id).fills)
            content.style.flexGrow = 1;
        frame.addChild(content);
        return frame;
    }

    View makeStrip(std::size_t group, DamagePoller& damage)
    {
        View strip;
        strip.isCanvas = true;
        absolute(strip);
        strip.style.height = Size::pixel(dock::kHeader);
        strip.style.cursor = Cursor::Default;
        follow(strip, [this, group] { return placeOfGroup(group); }, 0);
        strip.onPaint = [this, group](CanvasContext& ctx) { paintDockStrip(ctx, state_.dock, group); };
        strip.canvasDamage = damage.watch(
            [this, group, painted = ~0u]() mutable
            {
                if (painted == state_.dockRevision)
                    return false;
                painted = state_.dockRevision;
                return true;
            });
        strip.onWheel = [](WheelEvent& e) { e.stopPropagation(); };
        strip.onPointerDown = [this, group](PointerEvent& e) { press(e, group); };
        strip.onPointerMove = [this](PointerEvent& e) { drag(e); };
        strip.onPointerUp = [this](PointerEvent& e) { release(e); };
        strip.onPointerCancel = [this](PointerEvent&) { endDrag(); };
        return strip;
    }

    // Where a dragged panel would go.
    View makeMarker()
    {
        const auto box = [this]() -> std::optional<dock::Drop>
        {
            if (!state_.dockDrag.dragging)
                return std::nullopt;
            const dock::Drop d = drop();
            return d.target.kind == DockTarget::Kind::Float ? std::nullopt : std::optional(d);
        };
        View marker;
        marker.style.position = Position::Absolute;
        marker.style.zIndex = 80;
        marker.style.borderColor = Color{40, 140, 255};
        marker.style.borderWidth = 2.0f;
        marker.style.display = std::function<Display()>([box] { return box() ? Display::Flex : Display::None; });
        marker.style.left = std::function<float()>(
            [this, box]
            {
                const auto d = box();
                return d ? d->x - columnX_ : 0.0f;
            });
        marker.style.top = std::function<float()>(
            [box]
            {
                const auto d = box();
                return d ? d->y : 0.0f;
            });
        marker.style.width = std::function<Size()>(
            [box]
            {
                const auto d = box();
                return Size::pixel(d ? d->width : 0.0f);
            });
        marker.style.height = std::function<Size()>(
            [box]
            {
                const auto d = box();
                return Size::pixel(d ? d->height : 0.0f);
            });
        return marker;
    }

    void press(PointerEvent& e, std::size_t group)
    {
        e.stopPropagation();
        if (e.button != MouseButton::Left || state_.overlays().dialogOpen() || group >= state_.dock.groups().size())
            return;
        const DockGroup& g = state_.dock.groups()[group];
        const auto shown = state_.dock.shown(g);
        if (!shown)
            return;
        state_.releaseFocus();
        const auto hit = dock::hitHeader(state_.dock.tabs(g), e.x);
        if (hit.part == dock::HeaderHit::Part::Close)
            state_.dock.hide(*shown);
        else if (hit.part == dock::HeaderHit::Part::Collapse)
            state_.dock.toggleCollapsed(*shown);
        else
        {
            const bool tab = hit.part == dock::HeaderHit::Part::Tab;
            auto& d = state_.dockDrag;
            d = {};
            d.pressed = true;
            d.source = {tab ? hit.panel : *shown, !tab};
            d.startX = e.windowX;
            d.startY = e.windowY;
            d.grabX = e.x;
            d.grabY = e.y;
        }
        ++state_.dockRevision;
    }

    void drag(PointerEvent& e)
    {
        e.stopPropagation();
        auto& d = state_.dockDrag;
        if (!d.pressed || !e.held(MouseButton::Left))
            return;
        if (!d.dragging && std::hypot(e.windowX - d.startX, e.windowY - d.startY) < kDragStart)
            return;
        d.dragging = true;
        d.x = e.windowX;
        d.y = e.windowY - top_;
    }

    void release(PointerEvent& e)
    {
        auto& d = state_.dockDrag;
        if (!d.pressed || e.button != MouseButton::Left)
            return;
        if (d.dragging)
            state_.dock.move(d.source, drop().target);
        else if (!d.source.wholeGroup)
            state_.dock.show(d.source.panel); // a click on a tab
        endDrag();
    }

    void endDrag()
    {
        state_.dockDrag = {};
        ++state_.dockRevision;
    }
    AppState& state_;
    View column_;
    float columnX_ = 0, top_ = 0, areaW_ = 0, areaH_ = 0;
};
