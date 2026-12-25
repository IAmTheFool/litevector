#pragma once
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/scope.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/affine.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/document/path_geometry.hpp"

// What Copy and Cut keep: the selected shapes and groups, as they were drawn (without
// ids), apart from shapes that are hidden or locked. It is the app's own clipboard
// (shapes, not text), so it works across New and Open, and it is not the system
// clipboard.
struct Clipboard
{
    std::vector<Subtree> items;
    bool empty() const { return items.empty(); }
};

namespace clipops
{
// How far a paste or a duplicate lands from the original, so it can be seen.
inline constexpr double kPasteOffset = 12.0;

// What the selection stands for, bottom first: each selected shape or group, with
// what is in it (what cannot be edited left out).
inline std::vector<Subtree> selectedSubtrees(const Drawing& d, const Selection& sel)
{
    std::vector<Subtree> out;
    for (NodeId item : orderedItems(d.document(), sel.ids()))
        if (auto t = toEditableSubtree(d.document(), item))
            out.push_back(std::move(*t));
    return out;
}

inline Clipboard copy(const Drawing& d, const Selection& sel) { return Clipboard{selectedSubtrees(d, sel)}; }

// Puts copies of `items` on top inside `parent` (see Drawing::addSubtrees), moved by
// `offset`, as one step, and selects them. Groups are kept: what was a group is a
// new group, apart from the original's, and it is selected as one. Returns whether
// anything was added.
inline bool paste(Drawing& d, Selection& sel, const std::vector<Subtree>& items, Point offset, NodeId parent = 0)
{
    if (items.empty())
        return false;
    std::vector<Subtree> fresh = items;
    auto move = [&](auto&& self, Subtree& t) -> void
    {
        if (Shape* s = std::get_if<Shape>(&t.content))
            transformShape(*s, Affine::translation(offset));
        for (Subtree& c : t.children)
            self(self, c);
    };
    for (Subtree& t : fresh)
        move(move, t);
    sel.set(d.addSubtrees(std::move(fresh), parent));
    return true;
}

// Copies the selection and pastes it at once, moved by `offset`.
inline bool duplicate(Drawing& d, Selection& sel, Point offset, NodeId parent = 0)
{
    return paste(d, sel, selectedSubtrees(d, sel), offset, parent);
}
} // namespace clipops
