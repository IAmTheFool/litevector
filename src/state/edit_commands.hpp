#pragma once
#include "core/ops/compound_shape_selection_ops.hpp"
#include "core/ops/live_paint_selection_ops.hpp"
#include "core/ops/create_outlines_ops.hpp"
#include "core/ops/boolean_selection_ops.hpp"
#include "core/ops/clipboard_ops.hpp"
#include "core/ops/compound_selection_ops.hpp"
#include "core/ops/join_ops.hpp"
#include "core/ops/outline_stroke_ops.hpp"
#include "core/ops/pathfinder_ops.hpp"
#include "core/ops/selection_ops.hpp"
#include "state/artboard_commands.hpp"
#include "state/align_commands.hpp"
#include "state/app_state.hpp"
#include "state/style_editing.hpp"
#include "state/system_clipboard.hpp"

// The Edit and Object menu commands as functions of the state, so the menus, the
// shortcuts and the tests all run the same code. Each command is one undo step
// (or none, when it has nothing to do). `can...` say whether a command has
// anything to work on; the menus use them for the grey look and to guard the key.
namespace editcmd
{
inline bool hasSelection(const AppState& s) { return !s.selection.empty(); }
// Two or more things (a group counts as one) can be put in a group.
inline bool canGroup(const AppState& s) { return s.selection.count() >= 2; }
inline bool canPaste(const AppState& s) { return !s.clipboard.empty() || static_cast<bool>(s.readSystemClipboard); }
inline bool canDelete(const AppState& s)
{
    return s.activeTool == ToolId::Artboard ? artboardcmd::canRemove(s) : hasSelection(s);
}

inline void selectAll(AppState& s) { selops::selectAll(s.drawing, s.selection, s.scope.isolation(s.drawing.document())); }
inline void deselect(AppState& s) { s.selection.clear(); }

// Delete: the selected anchors when a tool that shows anchors has some selected,
// otherwise the selected shapes (and groups). A group that loses its last shape can
// be the isolation root, so the scope is pruned too.
inline void deleteSelection(AppState& s)
{
    if (s.activeTool == ToolId::Artboard)
        artboardcmd::remove(s);
    else if (toolShowsAnchors(s.activeTool) && !s.selection.anchors().empty())
        selops::deleteAnchors(s.drawing, s.selection);
    else
        selops::deleteShapes(s.drawing, s.selection);
    s.pruneToDocument();
}

inline void copy(AppState& s)
{
    if (hasSelection(s))
    {
        s.clipboard = clipops::copy(s.drawing, s.selection, s.activeArtboard());
        sysclip::publish(s);
    }
}
inline void cut(AppState& s)
{
    copy(s);
    selops::deleteShapes(s.drawing, s.selection);
    s.pruneToDocument();
}
// Paste and Duplicate put the copies where new shapes go (the isolation root or the
// active layer). Nothing happens when that place is hidden or locked.
inline void pasteAt(AppState& s, Point offset)
{
    if (const NodeId parent = s.scope.insertParent(s.drawing.document()); parent != 0)
    {
        if (!sysclip::pasteForeign(s, parent))
            clipops::paste(s.drawing, s.selection, s.clipboard.items, offset, parent);
    }
}
inline void paste(AppState& s) { pasteAt(s, Point{clipops::kPasteOffset, clipops::kPasteOffset}); }
inline void pasteInPlace(AppState& s) { pasteAt(s, Point{}); }
// The ordered pastes put shapes where they were copied from, which SVG from
// another program does not have, so they say so instead of pasting something old.
template <class Put>
void pasteOwn(AppState& s, Put put)
{
    const NodeId parent = s.scope.insertParent(s.drawing.document());
    if (parent == 0)
        return;
    if (sysclip::holdsForeignSvg(s))
        s.notice.set("Use Paste for SVG from another program");
    else
        put(parent);
}
inline void pasteInFront(AppState& s)
{
    pasteOwn(s, [&s](NodeId p) { clipops::pasteOrdered(s.drawing, s.selection, s.clipboard.items, true, p); });
}
inline void pasteInBack(AppState& s)
{
    pasteOwn(s, [&s](NodeId p) { clipops::pasteOrdered(s.drawing, s.selection, s.clipboard.items, false, p); });
}
inline void pasteOnAllArtboards(AppState& s)
{
    pasteOwn(s, [&s](NodeId p) { clipops::pasteOnAllArtboards(s.drawing, s.selection, s.clipboard, p); });
}
inline void duplicate(AppState& s)
{
    if (const NodeId parent = s.scope.insertParent(s.drawing.document()); parent != 0)
        clipops::duplicate(s.drawing, s.selection, Point{clipops::kPasteOffset, clipops::kPasteOffset}, parent);
}

// The arrow keys: moves the selection by (dx, dy) document units.
inline void transformAndRemember(AppState& s, const std::optional<Affine>& m)
{
    if (m && selops::transform(s.drawing, s.selection, *m))
        s.lastTransform = xform::Repeat{*m, false};
}
inline void nudge(AppState& s, double dx, double dy) { transformAndRemember(s, Affine::translation(Point{dx, dy})); }
// The arrow keys: `dx`, `dy` count steps of the preferred distance.
inline void nudgeSteps(AppState& s, double dx, double dy) { nudge(s, dx * s.nudgeDistance, dy * s.nudgeDistance); }

inline void arrange(AppState& s, ZMove m) { selops::arrange(s.drawing, s.selection, m); }
inline void group(AppState& s) { selops::group(s.drawing, s.selection); }
inline void ungroup(AppState& s)
{
    selops::ungroup(s.drawing, s.selection);
    s.pruneToDocument();
}
inline void makeClip(AppState& s)
{
    if (selops::makeClip(s.drawing, s.selection) == 0 && canGroup(s))
        s.notice.set("The top object must be a path to clip with");
}
inline bool canReleaseClip(const AppState& s) { return selops::canReleaseClip(s.drawing, s.selection); }
inline void releaseClip(AppState& s) { s.drawing.releaseClip(s.selection.ids()); }
inline bool canMakeCompound(const AppState& s) { return selops::canMakeCompound(s.drawing, s.selection); }
inline bool canReleaseCompound(const AppState& s) { return selops::canReleaseCompound(s.drawing, s.selection); }
inline void makeCompound(AppState& s) { selops::makeCompound(s.drawing, s.selection); }
inline void releaseCompound(AppState& s) { selops::releaseCompound(s.drawing, s.selection); }
inline bool canCompoundShape(const AppState& s) { return selops::canCompoundShape(s.drawing, s.selection); }
inline bool canExpandCompoundShape(const AppState& s) { return selops::canExpandCompoundShape(s.drawing, s.selection); }
inline void compoundShape(AppState& s, BooleanOp op)
{
    if (!selops::compoundShape(s.drawing, s.selection, op))
        s.notice.set("A compound shape needs closed paths and no clipping mask");
}
inline void expandCompoundShape(AppState& s)
{
    if (!selops::expandCompoundShape(s.drawing, s.selection))
        s.notice.set("Nothing to expand: the result is empty");
    s.pruneToDocument();
}
inline void releaseCompoundShape(AppState& s)
{
    selops::releaseCompoundShape(s.drawing, s.selection);
    s.pruneToDocument();
}
inline bool hasLivePaint(const AppState& s) { return selops::hasLivePaint(s.drawing, s.selection); }
inline void makeLivePaint(AppState& s)
{
    if (!selops::makeLivePaint(s.drawing, s.selection))
        s.notice.set("Live Paint needs paths without clipping masks or compounds");
}
inline void releaseLivePaint(AppState& s)
{
    selops::releaseLivePaint(s.drawing, s.selection);
    s.pruneToDocument();
}
inline void expandLivePaint(AppState& s)
{
    if (!selops::expandLivePaint(s.drawing, s.selection))
        s.notice.set("Nothing to expand");
    s.pruneToDocument();
}
inline void setPaintGap(AppState& s, float gap) { selops::setPaintGap(s.drawing, s.selection, gap); }
// Unite, Subtract, Intersect, Exclude. The status bar says why when nothing
// happens.
inline void report(AppState& s, selops::CombineOutcome outcome)
{
    switch (outcome)
    {
    case selops::CombineOutcome::Done: s.pruneToDocument(); break;
    case selops::CombineOutcome::TooFew: break;
    case selops::CombineOutcome::OpenPath: s.notice.set("Close the paths first: an open path has no inside"); break;
    case selops::CombineOutcome::ClippingMask: s.notice.set("Release the clipping mask first"); break;
    case selops::CombineOutcome::Nothing: s.notice.set("That would leave nothing, so the shapes are kept"); break;
    case selops::CombineOutcome::Failed: s.notice.set("These shapes could not be combined"); break;
    }
}
inline void combine(AppState& s, BooleanOp op) { report(s, selops::combineShapes(s.drawing, s.selection, op)); }
// Divide, Trim, Merge, Crop, Outline and Minus Back.
inline void pathfind(AppState& s, PathfinderOp op) { report(s, selops::pathfind(s.drawing, s.selection, op)); }
inline bool canOutlineStroke(const AppState& s) { return selops::canOutlineStroke(s.drawing, s.selection); }
inline void outlineStroke(AppState& s)
{
    switch (selops::outlineStrokes(s.drawing, s.selection))
    {
    case selops::OutlineOutcome::Done: break;
    case selops::OutlineOutcome::NoStroke: s.notice.set("Nothing selected has a stroke"); break;
    case selops::OutlineOutcome::Failed: s.notice.set("This stroke could not be outlined"); break;
    }
}
inline bool canCreateOutlines(const AppState& s) { return selops::canCreateOutlines(s.drawing, s.selection); }
inline void createOutlines(AppState& s)
{
    s.finishTool(); // a text still being typed is done
    selops::createOutlines(s.drawing, s.selection, s.fonts);
}
inline void align(AppState& s, Alignment a) { aligncmd::align(s, a); }
inline void flip(AppState& s, bool horizontal) { transformAndRemember(s, selops::flipMatrix(s.drawing, s.selection, horizontal)); }
inline void rotate90(AppState& s, bool clockwise) { transformAndRemember(s, selops::quarterTurnMatrix(s.drawing, s.selection, clockwise)); }
inline void join(AppState& s)
{
    selops::join(s.drawing, s.selection, toolShowsAnchors(s.activeTool));
    s.pruneToDocument();
}
} // namespace editcmd
