#pragma once
#include <vector>
#include "state/document_session.hpp"
#include "state/tool_state.hpp"

namespace styleedit
{
// The selected groups, when nothing but groups is selected: the Opacity slider
// then fades each as one picture instead of each shape in it.
inline std::vector<NodeId> selectedGroups(const DocumentSession& doc)
{
    std::vector<NodeId> groups;
    for (NodeId id : doc.selection.ids())
    {
        const Node* n = findNode(doc.drawing.document(), id);
        if (!n || !isGroup(n->content))
            return {};
        groups.push_back(id);
    }
    return groups;
}

// What the Opacity slider shows.
inline float shownOpacity(const DocumentSession& doc, const ToolState& tools)
{
    const auto groups = selectedGroups(doc);
    if (groups.empty())
        return tools.style.opacity;
    return std::get<Group>(findNode(doc.drawing.document(), groups.front())->content).opacity;
}

// The mode the Blend menu ticks.
inline BlendMode shownBlend(const DocumentSession& doc, const ToolState& tools)
{
    const auto groups = selectedGroups(doc);
    if (groups.empty())
        return tools.style.blend;
    return std::get<Group>(findNode(doc.drawing.document(), groups.front())->content).blend;
}
} // namespace styleedit
