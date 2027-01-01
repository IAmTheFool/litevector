#pragma once
#include <algorithm>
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
    Point origin{}; // the corner of the artboard they were copied from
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

inline Clipboard copy(const Drawing& d, const Selection& sel, std::size_t artboard = 0)
{
    const auto& boards = d.document().artboards;
    const Artboard& a = boards[artboardIndex(d.document(), artboard)];
    return Clipboard{selectedSubtrees(d, sel), Point{static_cast<double>(a.x), static_cast<double>(a.y)}};
}

inline void offsetTree(Subtree& t, Point offset)
{
    if (Shape* s = std::get_if<Shape>(&t.content))
        transformShape(*s, Affine::translation(offset));
    for (Subtree& c : t.children)
        offsetTree(c, offset);
}

// Puts copies of `items` on top inside `parent` (see Drawing::addSubtrees), moved by
// `offset`, as one step, and selects them. Groups are kept: what was a group is a
// new group, apart from the original's, and it is selected as one. Returns whether
// anything was added.
inline bool paste(Drawing& d, Selection& sel, const std::vector<Subtree>& items, Point offset, NodeId parent = 0)
{
    if (items.empty())
        return false;
    std::vector<Subtree> fresh = items;
    for (Subtree& t : fresh)
        offsetTree(t, offset);
    sel.set(d.addSubtrees(std::move(fresh), parent));
    return true;
}

// Paste in Front and Paste in Back: where they were copied from, just above the
// topmost selected thing or just below the bottom one. With nothing selected, at
// the top or bottom of `parent`.
inline bool pasteOrdered(Drawing& d, Selection& sel, const std::vector<Subtree>& items, bool front, NodeId parent)
{
    if (items.empty())
        return false;
    std::size_t index = 0;
    const std::vector<NodeId> chosen = orderedItems(d.document(), sel.ids());
    const Node* ref = chosen.empty() ? nullptr : findNode(d.document(), front ? chosen.back() : chosen.front());
    if (ref)
        parent = ref->parent;
    const Node* target = findNode(d.document(), parent);
    if (!target)
        return false;
    if (ref)
        index = static_cast<std::size_t>(std::ranges::find(target->children, ref->id) - target->children.begin()) + (front ? 1 : 0);
    else if (front)
        index = target->children.size();
    const std::vector<NodeId> added = d.insertSubtrees(items, parent, index);
    if (added.empty())
        return false;
    sel.set(added);
    return true;
}

// A copy on every artboard, in the same place on each, as one step.
inline bool pasteOnAllArtboards(Drawing& d, Selection& sel, const Clipboard& clip, NodeId parent)
{
    if (clip.empty())
        return false;
    std::vector<Subtree> all;
    for (const Artboard& a : d.document().artboards)
        for (Subtree t : clip.items)
        {
            offsetTree(t, Point{a.x - clip.origin.x, a.y - clip.origin.y});
            all.push_back(std::move(t));
        }
    sel.set(d.addSubtrees(std::move(all), parent));
    return true;
}

// Copies the selection and pastes it at once, moved by `offset`.
inline bool duplicate(Drawing& d, Selection& sel, Point offset, NodeId parent = 0)
{
    return paste(d, sel, selectedSubtrees(d, sel), offset, parent);
}
} // namespace clipops
