#pragma once
#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include "core/tools/artboard_tool.hpp"
#include "core/tools/anchor_point_tool.hpp"
#include "core/tools/box_tools.hpp"
#include "core/tools/line_tools.hpp"
#include "core/tools/direct_select_tool.hpp"
#include "core/tools/eyedropper_tool.hpp"
#include "core/tools/gradient_tool.hpp"
#include "core/tools/group_select_tool.hpp"
#include "core/tools/hand_tool.hpp"
#include "core/tools/lasso_tool.hpp"
#include "core/tools/live_paint_tool.hpp"
#include "core/tools/magic_wand_tool.hpp"
#include "core/tools/pen_tool.hpp"
#include "core/tools/curvature_tool.hpp"
#include "core/tools/pencil_tool.hpp"
#include "core/tools/smooth_tool.hpp"
#include "core/tools/shaper_tool.hpp"
#include "core/tools/cut_tools.hpp"
#include "core/tools/blob_tool.hpp"
#include "core/tools/scissors_tool.hpp"
#include "core/tools/select_tool.hpp"
#include "core/tools/shape_builder_tool.hpp"
#include "core/tools/text_tool.hpp"
#include "core/tools/tool.hpp"
#include "core/tools/transform_tools.hpp"
#include "core/tools/width_tool.hpp"

// Everything the app knows about each tool, in one table. To add a tool: write
// the class, add its id to ToolId (before Count), and add ONE row below, in the
// same order, naming the group it shares a slot with. The tool strip needs its icon in ui/panels/tool_strip.hpp; the
// compiler stops you if a row or an icon is missing, out of order, or reuses a
// shortcut (the same letter with and without Shift counts as two).

// The tools that share one slot of the tool strip. A slot shows the tool of its
// group that was used last; the others are in its flyout. A new tool that joins
// a group makes the strip no taller.
enum class ToolGroup
{
    Select,
    DirectSelect,
    Pick,
    Pen,
    Pencil,
    Line,
    Shape,
    Rotate,
    Scale,
    Gradient,
    Eyedropper,
    Scissors,
    ShapeBuilder,
    Text,
    Artboard,
    Hand,
    Count, // not a group: how many there are
};

inline constexpr std::size_t kToolGroupCount = static_cast<std::size_t>(ToolGroup::Count);

struct ToolInfo
{
    ToolId id;
    const char* name; // in the tooltip
    char key;         // the letter that selects the tool: upper case A-Z
    std::unique_ptr<Tool> (*make)(); // makes the one instance the ToolSet keeps
    ToolGroup group;
    bool shift = false; // the letter is pressed with Shift
};

template <class T>
std::unique_ptr<Tool> makeTool()
{
    return std::make_unique<T>();
}

// One row per tool, in ToolId order (which is toolbox order).
inline constexpr std::array<ToolInfo, kToolCount> kToolInfos{{
    {ToolId::Select, "Selection", 'V', makeTool<SelectTool>, ToolGroup::Select},
    {ToolId::DirectSelect, "Direct Selection", 'A', makeTool<DirectSelectTool>, ToolGroup::DirectSelect},
    {ToolId::GroupSelect, "Group Selection", 'A', makeTool<GroupSelectTool>, ToolGroup::DirectSelect, true},
    {ToolId::Lasso, "Lasso", 'J', makeTool<LassoTool>, ToolGroup::Pick},
    {ToolId::MagicWand, "Magic Wand", 'Y', makeTool<MagicWandTool>, ToolGroup::Pick},
    {ToolId::Pen, "Pen", 'P', makeTool<PenTool>, ToolGroup::Pen},
    {ToolId::Pencil, "Pencil", 'N', makeTool<PencilTool>, ToolGroup::Pencil},
    {ToolId::Rect, "Rectangle", 'R', makeTool<RectTool>, ToolGroup::Shape},
    {ToolId::Ellipse, "Ellipse", 'E', makeTool<EllipseTool>, ToolGroup::Shape},
    {ToolId::Line, "Line", 'L', makeTool<LineTool>, ToolGroup::Line},
    {ToolId::Arc, "Arc", 'L', makeTool<ArcTool>, ToolGroup::Line, true},
    {ToolId::Spiral, "Spiral", 'S', makeTool<SpiralTool>, ToolGroup::Line, true},
    {ToolId::RectGrid, "Rectangular Grid", 'R', makeTool<RectGridTool>, ToolGroup::Line, true},
    {ToolId::PolarGrid, "Polar Grid", 'E', makeTool<PolarGridTool>, ToolGroup::Line, true},
    {ToolId::Polygon, "Polygon", 'G', makeTool<PolygonTool>, ToolGroup::Shape},
    {ToolId::Star, "Star", 'S', makeTool<StarTool>, ToolGroup::Shape},
    {ToolId::Rotate, "Rotate", 'Q', makeTool<RotateTool>, ToolGroup::Rotate},
    {ToolId::Scale, "Scale", 'W', makeTool<ScaleTool>, ToolGroup::Scale},
    {ToolId::Reflect, "Reflect", 'O', makeTool<ReflectTool>, ToolGroup::Rotate},
    {ToolId::Shear, "Shear", 'K', makeTool<ShearTool>, ToolGroup::Scale},
    {ToolId::Gradient, "Gradient", 'M', makeTool<GradientTool>, ToolGroup::Gradient},
    {ToolId::Eyedropper, "Eyedropper", 'I', makeTool<EyedropperTool>, ToolGroup::Eyedropper},
    {ToolId::AnchorPoint, "Anchor Point", 'D', makeTool<AnchorPointTool>, ToolGroup::Pen},
    {ToolId::Scissors, "Scissors", 'C', makeTool<ScissorsTool>, ToolGroup::Scissors},
    {ToolId::ShapeBuilder, "Shape Builder", 'B', makeTool<ShapeBuilderTool>, ToolGroup::ShapeBuilder},
    {ToolId::Text, "Text", 'T', makeTool<TextTool>, ToolGroup::Text},
    {ToolId::Artboard, "Artboard", 'F', makeTool<ArtboardTool>, ToolGroup::Artboard},
    {ToolId::Hand, "Hand", 'H', makeTool<HandTool>, ToolGroup::Hand},
    {ToolId::Curvature, "Curvature", 'P', makeTool<CurvatureTool>, ToolGroup::Pen, true},
    {ToolId::Smooth, "Smooth", 'M', makeTool<SmoothTool>, ToolGroup::Pencil, true},
    {ToolId::Shaper, "Shaper", 'N', makeTool<ShaperTool>, ToolGroup::Pencil, true},
    {ToolId::Eraser, "Eraser", 'U', makeTool<EraserTool>, ToolGroup::Scissors},
    {ToolId::PathEraser, "Path Eraser", 'U', makeTool<PathEraserTool>, ToolGroup::Pencil, true},
    {ToolId::Knife, "Knife", 'K', makeTool<KnifeTool>, ToolGroup::Scissors, true},
    {ToolId::BlobBrush, "Blob Brush", 'B', makeTool<BlobBrushTool>, ToolGroup::Pencil, true},
    {ToolId::LivePaint, "Live Paint Bucket", 'F', makeTool<LivePaintTool>, ToolGroup::ShapeBuilder, true},
    {ToolId::Width, "Width", 'W', makeTool<WidthTool>, ToolGroup::Gradient, true},
}};

namespace tool_detail
{
constexpr bool rowsInOrder()
{
    for (std::size_t i = 0; i < kToolCount; ++i)
        if (static_cast<std::size_t>(kToolInfos[i].id) != i)
            return false;
    return true;
}
// (A function pointer is not compared with nullptr here: GCC cannot evaluate that
// at compile time under -fsanitize=undefined. A row that was left out has the
// wrong id for its place, and rowsInOrder catches that.)
constexpr bool rowsComplete()
{
    for (const ToolInfo& t : kToolInfos)
        if (t.name == nullptr || t.name[0] == '\0')
            return false;
    return true;
}
template <std::size_t N>
constexpr bool keysValidAndUnique(const std::array<ToolInfo, N>& rows)
{
    for (std::size_t i = 0; i < N; ++i)
    {
        const char k = rows[i].key;
        if (k < 'A' || k > 'Z')
            return false;
        for (std::size_t j = i + 1; j < N; ++j)
            if (rows[j].key == k && rows[j].shift == rows[i].shift)
                return false;
    }
    return true;
}
} // namespace tool_detail

static_assert(tool_detail::rowsInOrder(),
              "kToolInfos needs exactly one row per ToolId, in the same order as the enum");
static_assert(tool_detail::rowsComplete(), "every kToolInfos row needs a name");
static_assert(tool_detail::keysValidAndUnique(kToolInfos), "tool shortcuts must be distinct: A-Z, or Shift with A-Z");

// The tool's name for tooltips, or "" for a value that is not a tool.
inline const char* toolName(ToolId id)
{
    const std::size_t i = static_cast<std::size_t>(id);
    return i < kToolCount ? kToolInfos[i].name : "";
}

// The group the tool shares a slot with. `id` must be a tool.
inline ToolGroup toolGroup(ToolId id) { return kToolInfos[static_cast<std::size_t>(id)].group; }

// The tools of a group, in table order.
inline std::vector<ToolId> groupTools(ToolGroup group)
{
    std::vector<ToolId> out;
    for (const ToolInfo& t : kToolInfos)
        if (t.group == group)
            out.push_back(t.id);
    return out;
}

// The shortcut as text ("P", "Shift+C"), or "" for a value that is not a tool.
inline std::string toolShortcut(ToolId id)
{
    const std::size_t i = static_cast<std::size_t>(id);
    if (i >= kToolCount)
        return {};
    return (kToolInfos[i].shift ? std::string("Shift+") : std::string()) + kToolInfos[i].key;
}

// The letter that selects the tool (upper case; see ToolInfo::shift),
// or '\0' for a value that is not a tool.
inline char toolKey(ToolId id)
{
    const std::size_t i = static_cast<std::size_t>(id);
    return i < kToolCount ? kToolInfos[i].key : '\0';
}
