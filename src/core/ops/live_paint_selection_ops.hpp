#pragma once
#include <vector>
#include "core/document/drawing.hpp"
#include "core/document/live_paint_ops.hpp"
#include "core/document/selection.hpp"

// Live Paint on the selection.
namespace selops
{
inline bool hasLivePaint(const Drawing& d, const Selection& sel)
{
    for (NodeId id : structure::editableItems(d.document(), sel.ids()))
        if (structure::isLivePaint(d.document(), id))
            return true;
    return false;
}

inline bool makeLivePaint(Drawing& d, Selection& sel)
{
    NodeId group = 0;
    d.change(
        [&](const Document& doc, NodeId& next)
        {
            auto command = structure::makeLivePaint(doc, sel.ids(), next);
            if (command)
                group = next++;
            return command;
        });
    if (group == 0)
        return false;
    sel.only(group);
    return true;
}

inline void releaseLivePaint(Drawing& d, Selection& sel)
{
    std::vector<NodeId> groups;
    for (NodeId id : structure::editableItems(d.document(), sel.ids()))
        if (structure::isLivePaint(d.document(), id))
            groups.push_back(id);
    d.ungroup(groups);
}

inline bool expandLivePaint(Drawing& d, Selection& sel)
{
    std::vector<NodeId> made;
    d.change([&](const Document& doc, NodeId& next) { return structure::expandLivePaint(doc, sel.ids(), next, made); });
    if (made.empty())
        return false;
    sel.set(made);
    return true;
}

inline void setPaintGap(Drawing& d, const Selection& sel, float gap)
{
    d.change([&](const Document& doc, NodeId&) { return structure::setPaintGap(doc, sel.ids(), gap); });
}
} // namespace selops
