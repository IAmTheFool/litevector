#pragma once
#include <cmath>
#include <cstdint>
#include <functional>
#include "liteui.hpp"
#include "core/tools/tool.hpp"
#include "state/app_state.hpp"
#include "state/context_commands.hpp"

// Pointer and Space-key handling for the canvas: decides whether a press pans,
// drags a scrollbar or goes to the active tool, and follows it until release.
//
//   left button           scrollbar, otherwise the active tool
//                         (pans instead with the Hand tool, or while Space is held)
//   middle button         pan
//   right button          a drag pans; a click opens the context menu
class CanvasPointer
{
public:
    explicit CanvasPointer(AppState& state) : state_(state) {}

    void setSpaceHeld(bool held) { spaceHeld_ = held; }

    // Opens the context menu at a point of the window.
    std::function<void(float x, float y)> onContextMenu;

    // The tool whose preview is shown: the one that owns the gesture in progress,
    // otherwise the active one.
    Tool& shownTool() { return state_.tools.get(gesture_ ? gestureTool_ : state_.activeTool); }

    // A left-button drag moves the view: the Hand tool, or Space held.
    bool panWithLeft() { return spaceHeld_ || state_.currentTool().pansView(); }

    void down(PointerEvent& e)
    {
        if (state_.viewport.drag() != ViewDrag::None || gesture_ || rightHeld_)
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
        else if (e.button == MouseButton::Right)
        {
            // A click or the start of a pan: move() decides which.
            rightHeld_ = true;
            rightX_ = e.x;
            rightY_ = e.y;
            e.stopPropagation();
        }
        else if (e.button == MouseButton::Middle)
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
        if (rightHeld_)
        {
            if (!e.held(MouseButton::Right)) // missed a release
            {
                rightHeld_ = false;
                return;
            }
            if (std::hypot(e.x - rightX_, e.y - rightY_) < kClickSlack)
                return;
            rightHeld_ = false;
            vp.beginPan(rightX_, rightY_);
            panButton_ = MouseButton::Right;
        }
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
                PointerInfo each = info;
                if (e.type == PointerType::Pen)
                    each.pressure = smp.pressure;
                tool.pointerMove(ctx, vp.toDoc(local.x, local.y), each);
            }
        }
    }

    void up(PointerEvent& e)
    {
        Viewport& vp = state_.viewport;
        if (rightHeld_)
        {
            if (e.button == MouseButton::Right)
            {
                rightHeld_ = false;
                contextcmd::prepare(state_, vp.toDoc(e.x, e.y));
                if (onContextMenu)
                    onContextMenu(e.windowX, e.windowY);
            }
            return;
        }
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
        rightHeld_ = false;
        state_.viewport.endDrag();
        if (gesture_ && e.pointerId == activePointer_)
            cancelGesture();
    }

private:
    static constexpr float kClickSlack = 4; // how far a right click may move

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
    bool rightHeld_ = false; // the right button is down and has not moved yet
    float rightX_ = 0, rightY_ = 0;
};
