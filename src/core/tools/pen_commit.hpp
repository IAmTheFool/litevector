#pragma once
#include <optional>
#include <vector>
#include "core/ops/path_ops.hpp"
#include "core/tools/tool.hpp"

// How the Pen's finished path goes into the document.
namespace pencommit
{
// An end of an open path as it was when the Pen took hold of it.
struct Source
{
    PathEnd end;
    Path path;
};

inline bool unchanged(const ToolContext& ctx, const Source& s)
{
    const Path* now = openPath(ctx.drawing, s.end);
    return now && *now == s.path && ctx.pickable(s.end.shape);
}

inline void addAsShape(ToolContext& ctx, const Path& path_)
{
    if (path_.anchors.size() < 2)
        return;
    Shape s;
    s.subpaths = {path_};
    s.style = ctx.style;
    if (const NodeId parent = ctx.insertParent(); parent != 0) // 0: hidden or locked place
        ctx.selection.only(ctx.drawing.addShape(std::move(s), parent));
}

inline void finishContinued(ToolContext& ctx, const Path& path_, const Source& from, const std::optional<Source>& into)
{
    const PathEnd end = from.end;
    if (!ctx.drawing.find(end.shape))
        return;
    if (!unchanged(ctx, from) || (into && !unchanged(ctx, *into)))
    {
        addAsShape(ctx, path_);
        return;
    }
    Shape s = *ctx.drawing.find(end.shape);
    Path done = end.atEnd ? path_ : pathops::reversed(path_); // keeps its direction
    if (done == from.path)
        return; // nothing was added
    s.subpaths[end.subpath] = std::move(done);
    s.live.reset();
    std::vector<Shape> changed;
    std::vector<NodeId> gone;
    if (into) // the path joined to leaves its shape
    {
        const auto at = static_cast<std::ptrdiff_t>(into->end.subpath);
        if (into->end.shape == s.id)
            s.subpaths.erase(s.subpaths.begin() + at);
        else
        {
            Shape other = *ctx.drawing.find(into->end.shape);
            other.subpaths.erase(other.subpaths.begin() + at);
            other.live.reset();
            if (other.subpaths.empty())
                gone.push_back(other.id);
            else
                changed.push_back(std::move(other));
        }
    }
    changed.push_back(std::move(s));
    ctx.drawing.modifyAndRemove(changed, gone);
    ctx.selection.only(end.shape);
}

// A new path that ends on another one becomes part of that one's shape.
inline void finishJoined(ToolContext& ctx, const Path& path_, const Source& into)
{
    if (!unchanged(ctx, into))
    {
        addAsShape(ctx, path_);
        return;
    }
    Shape s = *ctx.drawing.find(into.end.shape);
    s.subpaths[into.end.subpath] = into.end.atEnd ? pathops::reversed(path_) : path_;
    s.live.reset();
    ctx.drawing.replaceShapes({s});
    ctx.selection.only(s.id);
}
} // namespace pencommit
