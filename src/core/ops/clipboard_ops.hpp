#pragma once
#include <map>
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"
#include "core/geometry/affine.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/document/path_geometry.hpp"

// What Copy and Cut keep. It is the app's own clipboard (shapes, not text), so
// it works across New and Open, and it is not the system clipboard.
struct Clipboard
{
    std::vector<Shape> shapes;
    bool empty() const { return shapes.empty(); }
};

namespace clipops
{
// How far a paste or a duplicate lands from the original, so it can be seen.
inline constexpr double kPasteOffset = 12.0;

inline Clipboard copy(const Drawing& d, const Selection& sel) { return Clipboard{selops::selectedShapes(d, sel)}; }

// Puts copies of `shapes` on top, moved by `offset`, as one step, and selects them.
// Groups are kept: shapes that were in one group are in one new group, apart from
// the original's. Returns whether anything was added.
inline bool paste(Drawing& d, Selection& sel, const std::vector<Shape>& shapes, Point offset)
{
    if (shapes.empty())
        return false;
    std::map<std::uint32_t, std::uint32_t> regroup;
    std::vector<Shape> fresh = shapes;
    for (Shape& s : fresh)
    {
        s.subpaths = transformed(s.subpaths, Affine::translation(offset));
        if (s.group != 0)
        {
            auto [it, isNew] = regroup.try_emplace(s.group, 0);
            if (isNew)
                it->second = d.newGroupId();
            s.group = it->second;
        }
    }
    sel.set(d.addShapes(std::move(fresh)));
    return true;
}

// Copies the selection and pastes it at once, moved by `offset`.
inline bool duplicate(Drawing& d, Selection& sel, Point offset)
{
    return paste(d, sel, selops::selectedShapes(d, sel), offset);
}
} // namespace clipops
