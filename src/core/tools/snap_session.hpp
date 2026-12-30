#pragma once
#include <vector>
#include "core/document/snap_targets.hpp"
#include "core/tools/tool.hpp"

// How near (screen units) counts as "on" something to snap to.
inline constexpr double kSnapTolerance = 8.0;

// The snapping of one gesture. A tool calls begin() at the press, which gathers what
// there is to snap to once (see snap_targets.hpp), then point() or moved() for every
// position. The lines it snapped to are in marks(), for the tool to hand to its overlay
// as temporary alignment lines; revision() changes when they do. Does nothing when
// snapping is off.
class SnapSession
{
public:
    // `exclude`: shapes that are being moved and must not be snapped to.
    void begin(const ToolContext& ctx, const std::vector<NodeId>& exclude = {},
               std::size_t skipArtboard = kNoArtboard)
    {
        on_ = ctx.snap.enabled;
        tol_ = ctx.docDistance(kSnapTolerance);
        targets_ = on_ ? gatherSnapTargets(ctx.drawing.document(), exclude, ctx.snap, skipArtboard) : SnapTargets{};
        setMarks({});
    }

    // A place of the tool's own to snap to (the Pen's anchors, which are not in the
    // document yet).
    void addPoint(Point p)
    {
        if (!on_)
            return;
        targets_.points.push_back(p);
        targets_.xs.insert(std::upper_bound(targets_.xs.begin(), targets_.xs.end(), p.x), p.x);
        targets_.ys.insert(std::upper_bound(targets_.ys.begin(), targets_.ys.end(), p.y), p.y);
    }

    Point point(Point p)
    {
        if (!on_)
            return p;
        SnapResult r = snapPoint(p, targets_, tol_);
        setMarks(std::move(r.marks));
        return r.p;
    }

    // `delta` is how far the box at `box` is being moved: gives the delta that lines
    // its edges up with something, or `delta` itself when nothing is near. An axis
    // listed false is left alone (a move held to one direction).
    Point moved(const Bounds& box, Point delta, bool snapX = true, bool snapY = true)
    {
        if (!on_)
            return delta;
        const Bounds at{box.x0 + delta.x, box.y0 + delta.y, box.x1 + delta.x, box.y1 + delta.y};
        BoxSnap s = snapBox(at, targets_, tol_);
        if (!snapX || !snapY)
            std::erase_if(s.marks, [&](const SnapMark& m) { return m.vertical ? !snapX : !snapY; });
        setMarks(std::move(s.marks));
        return {delta.x + (snapX ? s.delta.x : 0.0), delta.y + (snapY ? s.delta.y : 0.0)};
    }

    void end() { setMarks({}); }
    const std::vector<SnapMark>& marks() const { return marks_; }
    unsigned revision() const { return rev_; }

private:
    void setMarks(std::vector<SnapMark> m)
    {
        if (m != marks_)
        {
            marks_ = std::move(m);
            ++rev_;
        }
    }

    bool on_ = false;
    double tol_ = 0;
    SnapTargets targets_;
    std::vector<SnapMark> marks_;
    unsigned rev_ = 0;
};
