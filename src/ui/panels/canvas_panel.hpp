#pragma once
#include <cstdint>
#include <tuple>
#include "liteui.hpp"
#include "state/text_commands.hpp"
#include "core/perf/pan_sweep.hpp"
#include "core/tools/tool.hpp"
#include "state/app_state.hpp"
#include "state/file_jobs.hpp"
#include "state/isolation_commands.hpp"
#include "ui/panels/artwork_repaint.hpp"
#include "ui/panels/guide_pointer.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/canvas_paint.hpp"
#include "ui/panels/canvas_pointer.hpp"
#include "ui/paint_log.hpp"
#include "ui/tool_cursors.hpp"

// The canvas: fills everything under the toolbars, right of the tool strip. It
// sets up the view, paints it and accepts dropped files; the picture, the
// selection and the view live in AppState, and pointer handling is in
// canvas_pointer.hpp. Pinned in memory, because the callbacks capture `this`.
//
// The wheel zooms about the pointer.
//
// Two canvases, one over the other: the artwork below, and above it everything
// else, which also gets the input. Each is repainted when its own revisions
// move (checked once per frame), so selecting or hovering does not repaint the
// artwork.
class CanvasPanel
{
public:
    CanvasPanel(AppState& state, DamagePoller& damage) : state_(state), pointer_(state), guides_(state)
    {
        canvas_.isCanvas = true;
        // Sits in a row next to the tool strip: it takes the width that is
        // left, and stretches to the row's height.
        layers_.style.width = Size::fit();
        layers_.style.height = Size::fit();
        layers_.style.flexGrow = 1;
        artwork_.isCanvas = true;
        fillParent(artwork_);
        fillParent(canvas_);
        canvas_.style.cursor = [this]
        {
            if (state_.viewport.drag() == ViewDrag::Pan)
                return Cursor::Grabbing;
            if (pointer_.panWithLeft())
                return Cursor::Grab;
            return cursors_[static_cast<std::size_t>(state_.activeTool)];
        };

        // Space held pans with the left button. Key-up events only reach the
        // focused view, so this works while the canvas has focus (a click on it
        // gives it focus); the Hand tool and the middle/right buttons do not
        // depend on focus.
        canvas_.focusable = true;
        canvas_.onKeyDown = [this](KeyEvent e)
        {
            if (e.key == Key::Space)
                pointer_.setSpaceHeld(true);
        };
        canvas_.onKeyUp = [this](KeyEvent e)
        {
            if (e.key == Key::Space)
                pointer_.setSpaceHeld(false);
        };
        canvas_.onBlur = [this] { pointer_.setSpaceHeld(false); }; // a key-up can no longer arrive

        artwork_.onPaint = [this](CanvasContext& ctx)
        {
            const auto began = PaintLog::Clock::now();
            // The display scale is only known here, not in onLayout.
            state_.viewport.setDpr(ctx.devicePixelRatio());
            const ToolOverlay none;
            const PageGeometry& pg = repaint_.geometry(state_.viewport, ctx.isFullRepaint());
            paintArtwork(ctx, pg, state_.drawing, cache_, extras(none));
            if (ctx.isFullRepaint())
                repaint_.fullRepaintTook(std::chrono::duration<double, std::milli>(PaintLog::Clock::now() - began).count());
            if (PaintLog::enabled())
                paintLog_.painted(began);
        };
        artwork_.canvasRetained = true; // keeps its pixels: an edit repaints its area only
        artwork_.canvasDamage = damage.track([this](CanvasDamage& d) { reportArtwork(d); });
        canvas_.onPaint = [this](CanvasContext& ctx)
        {
            state_.viewport.setDpr(ctx.devicePixelRatio());
            seen_ = stamp();
            ToolOverlay overlay;
            pointer_.shownTool().overlay(overlay);
            paintChrome(ctx, state_.viewport, state_.drawing, extras(overlay));
        };
        canvas_.canvasDamage = damage.watch([this] { return !seen_ || *seen_ != stamp(); });
        // Fires on every relayout (window resize included) with the final size.
        canvas_.onLayout = [this](float, float, float w, float h) { state_.viewport.setViewSize(w, h); };

        // stopPropagation() also suppresses the built-in overflow scrolling,
        // which would otherwise pan as well.
        canvas_.onWheel = [this](WheelEvent& e)
        {
            state_.viewport.zoomWithWheel(e.dy, e.precise, e.x, e.y);
            e.stopPropagation();
        };

        // The press captures the pointer, so the moves and the release keep
        // arriving here in canvas-local coordinates, even outside the canvas.
        canvas_.onPointerDown = [this](PointerEvent& e)
        {
            if (guides_.down(e, pointer_.panWithLeft()))
            {
                e.stopPropagation();
                return;
            }
            const float inset = rulerInset(state_);
            if (const Crumb* c = crumbAt(crumbs_, e.x, e.y, inset); c && e.button == MouseButton::Left)
            {
                isocmd::goTo(state_, c->id);
                e.stopPropagation();
                return;
            }
            if (e.y >= inset && e.y < inset + kCrumbBar && state_.scope.isolation(state_.drawing.document()) != 0)
            {
                e.stopPropagation(); // the strip is not part of the drawing
                return;
            }
            pointer_.down(e);
        };
        // A double-click on a group with the Selection tool works inside it.
        canvas_.onDoubleClick = [this](PointerEvent& e)
        {
            if (state_.activeTool != ToolId::Select || e.button != MouseButton::Left || e.y < rulerInset(state_) + kCrumbBar)
                return;
            const Point p = state_.viewport.toDoc(e.x, e.y);
            if (!textcmd::editAt(state_, p))
                isocmd::enterAt(state_, p);
        };
        canvas_.onPointerMove = [this](PointerEvent& e)
        {
            if (!guides_.move(e))
                pointer_.move(e);
        };
        canvas_.onPointerLeave = [this](PointerEvent&) { state_.clearHover(); };
        canvas_.onPointerUp = [this](PointerEvent& e)
        {
            if (!guides_.up(e))
                pointer_.up(e);
        };
        canvas_.onPointerCancel = [this](PointerEvent& e)
        {
            if (!guides_.cancel())
                pointer_.cancel(e);
        };

        // File drop onto the canvas: highlight while a file is over it, open on drop.
        canvas_.onDragEnter = [this](DropEvent& e) { setDropHover(e.hasFiles); };
        canvas_.onDragLeave = [this](DropEvent&) { setDropHover(false); };
        canvas_.onDrop = [this](DropEvent& e)
        {
            setDropHover(false);
            openDroppedGuarded(state_, e.paths);
        };
        layers_.addChild(artwork_);
        layers_.addChild(canvas_);
    }
    CanvasPanel(const CanvasPanel&) = delete;
    CanvasPanel& operator=(const CanvasPanel&) = delete;

    View& view() { return layers_; }

    // The cursor of every tool (ui/tool_cursors.hpp).
    void setCursors(const ToolCursors& cursors) { cursors_ = cursors; }
    void setContextMenu(std::function<void(float, float)> open) { pointer_.onContextMenu = std::move(open); }

private:
    // Everything whose change needs a repaint, as one comparable value.
    using Stamp = std::tuple<unsigned, unsigned, unsigned, unsigned, ToolId, bool, bool, NodeId, unsigned, ColorTarget, std::size_t>;
    Stamp stamp() const
    {
        return Stamp{state_.drawing.revision(),        state_.selection.revision(), state_.viewport.revision(),
                     state_.tools.previewRevision(), state_.activeTool,          state_.outlineMode,
                     dropHover_,                 state_.scope.isolationRoot, state_.viewAidsStamp(), state_.target,
                     state_.activeArtboard()};
    }

    // Once per frame: what changed since the last one, for ArtworkRepaint to act on.
    void reportArtwork(CanvasDamage& damage)
    {
        paintLog_.endFrame(state_.drawing.shapes().size(), state_.viewport.zoom());
        const int pan = PaintLog::panPercent();
        if (pan)
            panSweep_.step(state_.viewport, pan);
        ArtworkCache::Damage edit;
        if (editsSeen_ != state_.drawing.revision())
        {
            editsSeen_ = state_.drawing.revision();
            edit = cache_.update(state_.drawing.document());
        }
        const ViewStamp look = viewStamp();
        // Timing full repaints repaints every frame; timing a pan must not.
        const bool all = (PaintLog::enabled() && !pan) || lookSeen_ != look || (edit.area && state_.outlineMode);
        lookSeen_ = look;
        repaint_.report(damage, state_.viewport, edit, all);
    }

    // How the artwork is looked at, besides where. All of it is in stamp() too.
    using ViewStamp = std::tuple<bool, NodeId, bool, double>;
    ViewStamp viewStamp() const
    {
        return ViewStamp{state_.outlineMode, state_.scope.isolation(state_.drawing.document()), state_.showGrid,
                         static_cast<double>(state_.gridSpacing)};
    }

    CanvasExtras extras(const ToolOverlay& overlay)
    {
        return CanvasExtras{state_.selection, state_.activeTool, overlay, state_.outlineMode, dropHover_,
                            state_.scope.isolation(state_.drawing.document()), &crumbs_, &state_,
                            state_.target == ColorTarget::Stroke, state_.activeArtboard()};
    }

    // Both layers cover the panel. zIndex -1 keeps them under menus and popups.
    static void fillParent(View& v)
    {
        v.style.position = Position::Absolute;
        v.style.left = 0.0f;
        v.style.top = 0.0f;
        v.style.right = 0.0f;
        v.style.bottom = 0.0f;
        v.style.width = Size::fit();
        v.style.height = Size::fit();
        v.style.zIndex = -1;
    }

    void setDropHover(bool on) { dropHover_ = on; }

    AppState& state_;
    CanvasPointer pointer_;
    GuidePointer guides_;
    ToolCursors cursors_{};
    View layers_;  // holds the two canvases
    View artwork_; // below
    View canvas_;  // above: the rest of the picture, and all input

    std::vector<Crumb> crumbs_; // as last painted
    bool dropHover_ = false;
    std::optional<Stamp> seen_; // what the upper layer last showed
    ArtworkCache cache_;
    std::optional<unsigned> editsSeen_; // the revision in cache_
    std::optional<ViewStamp> lookSeen_;
    ArtworkRepaint repaint_;
    PaintLog paintLog_;
    perf::PanSweep panSweep_;
};
