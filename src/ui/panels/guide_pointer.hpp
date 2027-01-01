#pragma once
#include "liteui.hpp"
#include "state/guide_commands.hpp"
#include "ui/panels/aids_paint.hpp"

// The canvas pointer for guides: a press on a ruler pulls a guide out of it, a press
// on a guide (with a selection tool, and no shape under it) takes hold of it. The
// guide follows the pointer and is put in place, or taken away over a ruler, when the
// button is let go (see state/guide_commands.hpp). Checked before the tools see a press.
class GuidePointer
{
public:
    explicit GuidePointer(AppState& state) : state_(state) {}

    bool active() const { return state_.guideDrag.active; }

    // True when this press is a guide's: the canvas then leaves it to us.
    bool down(const PointerEvent& e, bool panning)
    {
        if (e.button != MouseButton::Left || panning || state_.overlays().dialogOpen())
            return false;
        const float inset = rulerInset(state_);
        const Point p = state_.viewport.toDoc(e.x, e.y);
        if (state_.showRulers && e.y < inset && e.x >= inset)
            guidecmd::begin(state_, false, -1, p.y); // from the top ruler: a horizontal guide
        else if (state_.showRulers && e.x < inset && e.y >= inset)
            guidecmd::begin(state_, true, -1, p.x); // from the left ruler: a vertical one
        else if (state_.showRulers && (e.x < inset || e.y < inset))
            return true; // the corner: nothing
        else if (state_.activeTool == ToolId::Select || state_.activeTool == ToolId::DirectSelect ||
                 state_.activeTool == ToolId::GroupSelect)
        {
            const double px = 1.0 / state_.viewport.pxScale();
            const auto index = guidecmd::guideAt(state_, p, px);
            if (!index || state_.toolContext().hit(p))
                return false; // a shape in the way wins
            const Guide& g = state_.drawing.document().guides[static_cast<std::size_t>(*index)];
            guidecmd::begin(state_, g.vertical, *index, g.pos);
        }
        else
            return false;
        pointerId_ = e.pointerId;
        return true;
    }

    // Moves and releases of a guide being dragged; false when none is.
    bool move(const PointerEvent& e)
    {
        if (!active() || e.pointerId != pointerId_)
            return false;
        if (!e.held(MouseButton::Left)) // missed a release
        {
            guidecmd::end(state_);
            return true;
        }
        follow(e);
        return true;
    }

    bool up(const PointerEvent& e)
    {
        if (!active() || e.pointerId != pointerId_ || e.button != MouseButton::Left)
            return false;
        follow(e);
        guidecmd::end(state_);
        return true;
    }

    bool cancel() { return active() ? (guidecmd::cancel(state_), true) : false; }

private:
    void follow(const PointerEvent& e)
    {
        const float inset = rulerInset(state_);
        const Point p = state_.viewport.toDoc(e.x, e.y);
        const bool vertical = state_.guideDrag.vertical;
        const bool onRuler = state_.showRulers && (vertical ? e.x < inset : e.y < inset);
        guidecmd::move(state_, vertical ? p.x : p.y, onRuler);
    }

    AppState& state_;
    uint32_t pointerId_ = 0;
};
