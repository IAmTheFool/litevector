#pragma once
#include <vector>
#include "core/ops/repeat_transform.hpp"
#include "core/tools/tool.hpp"

// The move part of a drag by the Selection and Group Selection tools. With Alt the
// originals stay, outlines show where the copies will land, and the copies are made
// on release, as one undo step.
class MoveDrag
{
public:
    // Call with the edit session open on `ids`. `d` is how far the pointer has taken them.
    void to(ToolContext& ctx, const std::vector<NodeId>& ids, Point d, bool copy)
    {
        offset_ = d;
        copy_ = copy;
        moving_ = true;
        ghosts_.clear();
        for (const NodeId id : ids)
            if (const Shape* before = ctx.drawing.editStart(id))
            {
                Shape s = *before;
                transformShape(s, Affine::translation(d), ctx.scaleStrokes);
                if (copy)
                    ghosts_.insert(ghosts_.end(), s.subpaths.begin(), s.subpaths.end());
                ctx.drawing.editShape(copy ? *before : s);
            }
        ++rev_;
    }

    bool moving() const { return moving_; }
    bool copying() const { return moving_ && copy_; }

    // Ends the drag: makes the copies if asked to, and remembers the move for
    // Transform Again. Commits the edit session either way.
    void finish(ToolContext& ctx, bool cancelled)
    {
        const xform::Repeat done{Affine::translation(offset_), copy_};
        const bool moved = ctx.drawing.commitEdit(); // nothing to record while copying
        bool made = false;
        if (moving_ && copy_ && !cancelled)
            made = xform::perform(ctx.drawing, ctx.selection, done, ctx.insertParent(), ctx.scaleStrokes) == xform::Outcome::Done;
        if ((moved || made) && ctx.lastTransform)
            *ctx.lastTransform = done;
        reset();
    }

    void reset()
    {
        moving_ = copy_ = false;
        if (!ghosts_.empty())
            ++rev_;
        ghosts_.clear();
    }

    const std::vector<Path>& ghosts() const { return ghosts_; }
    unsigned revision() const { return rev_; }

private:
    Point offset_;
    bool moving_ = false, copy_ = false;
    std::vector<Path> ghosts_;
    unsigned rev_ = 0;
};
