#pragma once
#include <cstdint>
#include <tuple>
#include "liteui.hpp"
#include "state/text_commands.hpp"
#include "core/tools/tool.hpp"
#include "state/app_state.hpp"
#include "state/file_jobs.hpp"
#include "state/isolation_commands.hpp"
#include "ui/panels/guide_pointer.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/canvas_paint.hpp"
#include "ui/panels/canvas_pointer.hpp"
#include "ui/paint_log.hpp"

// The canvas: fills everything under the toolbars, right of the tool strip. It
// sets up the view, paints it and accepts dropped files; the picture, the
// selection and the view live in AppState, and pointer handling is in
// canvas_pointer.hpp. Pinned in memory, because the callbacks capture `this`.
//
// The wheel zooms about the pointer.
//
// Repaint is by comparing revisions once per frame (the picture, the selection, the
// view, the tool's preview): the whole canvas is redrawn when any of them moved.
class CanvasPanel
{
public:
    CanvasPanel(AppState& state, DamagePoller& damage) : state_(state), pointer_(state), guides_(state)
    {
        canvas_.isCanvas = true;
        // Sits in a row next to the tool strip: it takes the width that is
        // left, and stretches to the row's height.
        canvas_.style.width = Size::fit();
        canvas_.style.height = Size::fit();
        canvas_.style.flexGrow = 1;
        canvas_.style.cursor = [this]
        {
            if (state_.viewport.drag() == ViewDrag::Pan)
                return Cursor::Grabbing;
            if (pointer_.panWithLeft())
                return Cursor::Grab;
            const ToolId t = state_.activeTool;
            return t == ToolId::Select || t == ToolId::DirectSelect ? Cursor::Default : Cursor::Crosshair;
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

        canvas_.onPaint = [this](CanvasContext& ctx)
        {
            const auto began = PaintLog::Clock::now();
            // The display scale is only known here, not in onLayout.
            state_.viewport.setDpr(ctx.devicePixelRatio());
            seen_ = stamp();
            ToolOverlay overlay;
            pointer_.shownTool().overlay(overlay);
            paintCanvas(ctx, state_.viewport, state_.drawing,
                        CanvasExtras{state_.selection, state_.activeTool, overlay, state_.outlineMode, dropHover_,
                                     state_.scope.isolation(state_.drawing.document()), &crumbs_, &state_, state_.target == ColorTarget::Stroke,
                                     state_.activeArtboard()});
            if (PaintLog::enabled())
                paintLog_.painted(began, state_.drawing.shapes().size(), state_.viewport.zoom());
        };
        canvas_.canvasDamage = damage.watch([this] { return PaintLog::enabled() || !seen_ || *seen_ != stamp(); });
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
    }
    CanvasPanel(const CanvasPanel&) = delete;
    CanvasPanel& operator=(const CanvasPanel&) = delete;

    View& view() { return canvas_; }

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

    void setDropHover(bool on) { dropHover_ = on; }

    AppState& state_;
    CanvasPointer pointer_;
    GuidePointer guides_;
    View canvas_;

    std::vector<Crumb> crumbs_; // as last painted
    bool dropHover_ = false;
    std::optional<Stamp> seen_; // what the last paint showed
    PaintLog paintLog_;
};
