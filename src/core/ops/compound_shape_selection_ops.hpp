#pragma once
#include <utility>
#include <vector>
#include "core/document/compound_shape_ops.hpp"
#include "core/document/drawing.hpp"
#include "core/document/selection.hpp"

// Compound shapes on the selection.
namespace selops
{
inline bool canCompoundShape(const Drawing& d, const Selection& sel)
{
    return !structure::compoundMembers(d.document(), sel.ids()).empty() ||
           structure::editableItems(d.document(), sel.ids()).size() >= 2;
}

inline bool canExpandCompoundShape(const Drawing& d, const Selection& sel)
{
    for (NodeId id : structure::editableItems(d.document(), sel.ids()))
        if (structure::isCompoundGroup(d.document(), id))
            return true;
    return false;
}

// With a compound (or some of its members) selected, changes the operation;
// else makes a compound of the selection. False when neither could be done.
inline bool compoundShape(Drawing& d, Selection& sel, BooleanOp op)
{
    if (!structure::compoundMembers(d.document(), sel.ids()).empty())
    {
        d.change([&](const Document& doc, NodeId&) { return structure::setCompoundOp(doc, sel.ids(), op); });
        return true;
    }
    NodeId group = 0;
    d.change(
        [&](const Document& doc, NodeId& next)
        {
            auto command = structure::makeCompoundShape(doc, sel.ids(), next, op);
            if (command)
                group = next++;
            return command;
        });
    if (group == 0)
        return false;
    sel.only(group);
    return true;
}

inline bool expandCompoundShape(Drawing& d, Selection& sel)
{
    std::vector<NodeId> made;
    d.change([&](const Document& doc, NodeId& next) { return structure::expandCompounds(doc, sel.ids(), next, made); });
    if (made.empty())
        return false;
    sel.set(made);
    return true;
}

// Release: the groups go and the members stay.
inline void releaseCompoundShape(Drawing& d, Selection& sel)
{
    std::vector<NodeId> groups;
    for (NodeId id : structure::editableItems(d.document(), sel.ids()))
        if (structure::isCompoundGroup(d.document(), id))
            groups.push_back(id);
    d.ungroup(groups);
}
} // namespace selops
