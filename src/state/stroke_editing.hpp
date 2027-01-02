#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include "core/tools/tool.hpp"
#include "state/style_editing.hpp"

// The Stroke controls beyond width, cap, join and the first dash and gap. Like
// the rest of styleedit, each changes new shapes and the selection.
namespace styleedit
{
// A variable width is drawn centred, so it takes the alignment with it.
inline void setWidthProfile(DocumentSession& doc, ToolState& tools, const WidthProfile& widths)
{
    apply(doc, tools, [&widths](ShapeStyle& s)
    {
        s.widths = widths;
        if (!widths.empty())
            s.align = StrokeAlign::Center;
    });
}

inline constexpr std::size_t kMaxSavedProfiles = 20;

// The profile's name: a preset's, "Saved <n>", or "Custom".
inline std::string profileName(const ToolState& tools, const WidthProfile& widths)
{
    for (const width::Preset& p : width::presets())
        if (p.profile == widths)
            return p.name;
    for (std::size_t i = 0; i < tools.savedProfiles.size(); ++i)
        if (tools.savedProfiles[i] == widths)
            return "Saved " + std::to_string(i + 1);
    return "Custom";
}

// The profile after this one: the presets, then the saved ones, then round again.
inline WidthProfile nextProfile(const ToolState& tools, const WidthProfile& widths)
{
    std::vector<WidthProfile> all;
    for (const width::Preset& p : width::presets())
        all.push_back(p.profile);
    all.insert(all.end(), tools.savedProfiles.begin(), tools.savedProfiles.end());
    const auto it = std::find(all.begin(), all.end(), widths);
    return it == all.end() || it + 1 == all.end() ? all.front() : *(it + 1);
}

// Keeps the shown profile, or forgets it when it is a saved one already.
inline void toggleSavedProfile(ToolState& tools)
{
    const WidthProfile shown = tools.style.widths;
    if (std::erase(tools.savedProfiles, shown) > 0)
        return;
    if (profileName(tools, shown) == "Custom" && tools.savedProfiles.size() < kMaxSavedProfiles)
        tools.savedProfiles.push_back(shown);
}

// Runs the shown profile the other way along the path.
inline void flipProfile(DocumentSession& doc, ToolState& tools)
{
    WidthProfile flipped = tools.style.widths;
    std::reverse(flipped.begin(), flipped.end());
    for (WidthPoint& w : flipped)
        w.at = 1 - w.at;
    setWidthProfile(doc, tools, flipped);
}

// Whether the profile controls are worth showing.
inline bool offersWidths(const DocumentSession& doc, const ToolState& tools)
{
    if (tools.activeTool == ToolId::Width || tools.activeTool == ToolId::Pencil)
        return true;
    for (const NodeId id : doc.selection.shapeIds(doc.drawing.document()))
        if (const Shape* s = doc.drawing.find(id); s && s->style.stroke)
            return true;
    return false;
}

// Dash and gap by position: 0 is the first dash, 1 the first gap, up to 5.
inline float& dashSlot(ShapeStyle& s, int i)
{
    float* const slots[] = {&s.dash, &s.gap, &s.dash2, &s.gap2, &s.dash3, &s.gap3};
    return *slots[std::clamp(i, 0, 5)];
}

inline void setDashSlot(DocumentSession& doc, ToolState& tools, int i, float v)
{
    apply(doc, tools, [i, v](ShapeStyle& s) { dashSlot(s, i) = clampDash(v); });
}
inline void setDashOffset(DocumentSession& doc, ToolState& tools, float v)
{
    apply(doc, tools, [v](ShapeStyle& s) { s.dashOffset = std::clamp(v, 0.0f, kMaxDashOffset); });
}
inline void setAlign(DocumentSession& doc, ToolState& tools, StrokeAlign a)
{
    apply(doc, tools, [a](ShapeStyle& s) { s.align = a; });
}
inline void setFitDashes(DocumentSession& doc, ToolState& tools, bool fit)
{
    apply(doc, tools, [fit](ShapeStyle& s) { s.fitDashes = fit; });
}
// `start` picks the end: the path's first anchor or its last.
inline void setArrow(DocumentSession& doc, ToolState& tools, bool start, Arrowhead a)
{
    apply(doc, tools, [start, a](ShapeStyle& s) { (start ? s.startArrow : s.endArrow) = a; });
}
inline void setArrowScale(DocumentSession& doc, ToolState& tools, bool start, float v)
{
    apply(doc, tools, [start, v](ShapeStyle& s)
          { (start ? s.startArrowScale : s.endArrowScale) = std::clamp(v, kMinArrowScale, kMaxArrowScale); });
}
inline void setArrowTip(DocumentSession& doc, ToolState& tools, ArrowTip tip)
{
    apply(doc, tools, [tip](ShapeStyle& s) { s.arrowTip = tip; });
}
inline void swapArrows(DocumentSession& doc, ToolState& tools)
{
    // From the values shown, so that every selected shape ends up the same.
    const ShapeStyle shown = tools.style;
    apply(doc, tools, [shown](ShapeStyle& s)
    {
        s.startArrow = shown.endArrow;
        s.endArrow = shown.startArrow;
        s.startArrowScale = shown.endArrowScale;
        s.endArrowScale = shown.startArrowScale;
    });
}
// Whether the arrowhead controls are worth showing: the tool draws open paths,
// or an open path is selected.
inline bool offersArrows(const DocumentSession& doc, ToolId tool)
{
    for (const ToolId open : {ToolId::Line, ToolId::Arc, ToolId::Spiral, ToolId::Pen, ToolId::Pencil, ToolId::Curvature})
        if (tool == open)
            return true;
    if (doc.selection.empty())
        return false;
    for (const NodeId id : doc.selection.shapeIds(doc.drawing.document()))
        if (const Shape* s = doc.drawing.find(id))
            for (const Path& p : s->subpaths)
                if (!p.closed && p.segmentCount() > 0)
                    return true;
    return false;
}
} // namespace styleedit
