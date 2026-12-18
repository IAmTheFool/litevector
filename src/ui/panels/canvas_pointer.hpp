#pragma once
#include <cstdint>
#include "liteui.hpp"
#include "core/tools/tool.hpp"
#include "state/app_state.hpp"

// Pointer and Space-key handling for the canvas: decides whether a press pans,
// drags a scrollbar or goes to the active tool, and follows it until release.
//
//   left button           scrollbar, otherwise the active tool
//                         (pans instead with the Hand tool, or while Space is held)
//   middle / right button pan
class CanvasPointer
{
public:
    explicit CanvasPointer(AppState& state) : state_(state) {}

    void setSpaceHeld(bool held) { spaceHeld_ = held; }

    // The tool whose preview is shown: the one that owns the gesture in progress,
    // otherwise the active one.
    Tool& shownTool() { return state_.tools.get(gesture_ ? gestureTool_ : state_.activeTool); }

    // A left-button drag moves the view: the Hand tool, or Space held.
    bool panWithLeft() { return spaceHeld_ || state_.currentTool().pansView(); }

    void down(PointerEvent& e)
    {
        if (state_.viewport.drag() != ViewDrag::None || gesture_)
            return; // one interaction at a time: ignore extra fingers/buttons
        if (e.button == MouseButton::Left)
        {
            if (!state_.viewport.pressScrollbar(e.x, e.y))
            {
                if (panWithLeft())
                {
                    state_.viewport.beginPan(e.x, e.y);
                    panButton_ = MouseButton::Left;
                }
                else
                {
                    beginGesture(e);
                }
            }
            e.stopPropagation(); // claim the press: this view becomes the capture target
        }
        else if (e.button == MouseButton::Middle || e.button == MouseButton::Right)
        {
            state_.viewport.beginPan(e.x, e.y);
            panButton_ = e.button;
            e.stopPropagation();
        }
    }

    void move(PointerEvent& e)
    {
        // Moves also arrive for plain hover (buttons == 0). The position goes to
        // the status bar; it is not part of any revision, so it repaints nothing.
        state_.setHover(e.x, e.y);
        Viewport& vp = state_.viewport;
        if (vp.drag() != ViewDrag::None)
        {
            const MouseButton held = vp.drag() == ViewDrag::Pan ? panButton_ : MouseButton::Left;
            if (!e.held(held)) // missed a release
            {
                vp.endDrag();
                return;
            }
            vp.dragTo(e.x, e.y);
            return;
        }
        if (!gesture_)
        {
            // No button down: the active tool may show where the next click lands
            // (the Pen's line to the pointer).
            if (!e.held(MouseButton::Left) && !panWithLeft())
            {
                ToolContext ctx = state_.toolContext();
                state_.currentTool().hover(ctx, vp.toDoc(e.x, e.y), toInfo(e));
            }
            return;
        }
        if (e.pointerId != activePointer_)
            return;
        if (!e.held(MouseButton::Left)) // missed a release: end the gesture
        {
            endGesture(e);
            return;
        }
        // Handlers run once per frame, but the pointer may have reported several
        // positions since the last one. Consume them all so a fast drag stays smooth.
        ToolContext ctx = state_.toolContext();
        Tool& tool = gestureTool();
        const PointerInfo info = toInfo(e);
        if (e.coalesced.empty())
        {
            tool.pointerMove(ctx, vp.toDoc(e.x, e.y), info);
        }
        else
        {
            for (const PointerSample& smp : e.coalesced)
            {
                const PointerSample local = e.toLocal(smp); // window -> this view's coords
                tool.pointerMove(ctx, vp.toDoc(local.x, local.y), info);
            }
        }
    }

    void up(PointerEvent& e)
    {
        Viewport& vp = state_.viewport;
        if (vp.drag() == ViewDrag::Pan)
        {
            if (e.button == panButton_)
                vp.endDrag();
            return;
        }
        if (vp.drag() != ViewDrag::None)
        {
            if (e.button == MouseButton::Left)
                vp.endDrag();
            return;
        }
        if (gesture_ && e.pointerId == activePointer_ && e.button == MouseButton::Left)
            endGesture(e);
    }

    // The OS took the pointer (alt-tab, system dialog, ...): keep what was done
    // so far, just stop extending it.
    void cancel(PointerEvent& e)
    {
        state_.viewport.endDrag();
        if (gesture_ && e.pointerId == activePointer_)
            cancelGesture();
    }

private:
    static PointerButton toButton(MouseButton b)
    {
        switch (b)
        {
        case MouseButton::Left:
            return PointerButton::Left;
        case MouseButton::Middle:
            return PointerButton::Middle;
        case MouseButton::Right:
            return PointerButton::Right;
        case MouseButton::None:
            break;
        }
        return PointerButton::None;
    }

    static PointerInfo toInfo(const PointerEvent& e)
    {
        PointerInfo info;
        info.button = toButton(e.button);
        info.pressure = e.pressure;
        info.mods = PointerMods{e.mods.shift, e.mods.ctrl, e.mods.alt};
        info.pointerId = e.pointerId;
        return info;
    }

    // The whole gesture goes to the tool that got the press, even if the
    // selected tool changes in the middle (a shortcut, say).
    Tool& gestureTool() { return state_.tools.get(gestureTool_); }

    void beginGesture(const PointerEvent& e)
    {
        gesture_ = true;
        activePointer_ = e.pointerId;
        gestureTool_ = state_.activeTool;
        ToolContext ctx = state_.toolContext();
        gestureTool().pointerDown(ctx, state_.viewport.toDoc(e.x, e.y), toInfo(e));
    }

    void endGesture(const PointerEvent& e)
    {
        ToolContext ctx = state_.toolContext();
        gestureTool().pointerUp(ctx, state_.viewport.toDoc(e.x, e.y), toInfo(e));
        gesture_ = false;
        activePointer_ = 0;
    }

    void cancelGesture()
    {
        ToolContext ctx = state_.toolContext();
        gestureTool().cancel(ctx);
        gesture_ = false;
        activePointer_ = 0;
    }

    AppState& state_;
    bool spaceHeld_ = false;
    bool gesture_ = false; // a tool gesture is in progress, started by activePointer_
    ToolId gestureTool_ = ToolId::Select;
    uint32_t activePointer_ = 0;
    MouseButton panButton_ = MouseButton::None;
};
