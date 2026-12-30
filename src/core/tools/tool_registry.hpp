#pragma once
#include <array>
#include <cstddef>
#include <memory>
#include "core/tools/artboard_tool.hpp"
#include "core/tools/anchor_point_tool.hpp"
#include "core/tools/box_tools.hpp"
#include "core/tools/direct_select_tool.hpp"
#include "core/tools/eyedropper_tool.hpp"
#include "core/tools/gradient_tool.hpp"
#include "core/tools/hand_tool.hpp"
#include "core/tools/pen_tool.hpp"
#include "core/tools/pencil_tool.hpp"
#include "core/tools/scissors_tool.hpp"
#include "core/tools/select_tool.hpp"
#include "core/tools/shape_builder_tool.hpp"
#include "core/tools/text_tool.hpp"
#include "core/tools/tool.hpp"
#include "core/tools/transform_tools.hpp"

// Everything the app knows about each tool, in one table. To add a tool: write
// the class, add its id to ToolId (before Count), and add ONE row below, in the
// same order. The tool strip needs its icon in ui/panels/tool_strip.hpp; the
// compiler stops you if a row or an icon is missing, out of order, or reuses a
// letter.

struct ToolInfo
{
    ToolId id;
    const char* name; // in the tooltip
    char key;         // the letter that selects the tool: upper case A-Z, no modifier
    std::unique_ptr<Tool> (*make)(); // makes the one instance the ToolSet keeps
};

template <class T>
std::unique_ptr<Tool> makeTool()
{
    return std::make_unique<T>();
}

// One row per tool, in ToolId order (which is toolbox order).
inline constexpr std::array<ToolInfo, kToolCount> kToolInfos{{
    {ToolId::Select, "Selection", 'V', makeTool<SelectTool>},
    {ToolId::DirectSelect, "Direct Selection", 'A', makeTool<DirectSelectTool>},
    {ToolId::Pen, "Pen", 'P', makeTool<PenTool>},
    {ToolId::Pencil, "Pencil", 'N', makeTool<PencilTool>},
    {ToolId::Rect, "Rectangle", 'R', makeTool<RectTool>},
    {ToolId::Ellipse, "Ellipse", 'E', makeTool<EllipseTool>},
    {ToolId::Line, "Line", 'L', makeTool<LineTool>},
    {ToolId::Polygon, "Polygon", 'G', makeTool<PolygonTool>},
    {ToolId::Star, "Star", 'S', makeTool<StarTool>},
    {ToolId::Rotate, "Rotate", 'Q', makeTool<RotateTool>},
    {ToolId::Scale, "Scale", 'W', makeTool<ScaleTool>},
    {ToolId::Reflect, "Reflect", 'O', makeTool<ReflectTool>},
    {ToolId::Shear, "Shear", 'K', makeTool<ShearTool>},
    {ToolId::Gradient, "Gradient", 'M', makeTool<GradientTool>},
    {ToolId::Eyedropper, "Eyedropper", 'I', makeTool<EyedropperTool>},
    {ToolId::AnchorPoint, "Anchor Point", 'D', makeTool<AnchorPointTool>},
    {ToolId::Scissors, "Scissors", 'C', makeTool<ScissorsTool>},
    {ToolId::ShapeBuilder, "Shape Builder", 'B', makeTool<ShapeBuilderTool>},
    {ToolId::Text, "Text", 'T', makeTool<TextTool>},
    {ToolId::Artboard, "Artboard", 'F', makeTool<ArtboardTool>},
    {ToolId::Hand, "Hand", 'H', makeTool<HandTool>},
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
constexpr bool keysValidAndUnique()
{
    for (std::size_t i = 0; i < kToolCount; ++i)
    {
        const char k = kToolInfos[i].key;
        if (k < 'A' || k > 'Z')
            return false;
        for (std::size_t j = i + 1; j < kToolCount; ++j)
            if (kToolInfos[j].key == k)
                return false;
    }
    return true;
}
} // namespace tool_detail

static_assert(tool_detail::rowsInOrder(),
              "kToolInfos needs exactly one row per ToolId, in the same order as the enum");
static_assert(tool_detail::rowsComplete(), "every kToolInfos row needs a name");
static_assert(tool_detail::keysValidAndUnique(), "tool keys must be distinct upper-case letters A-Z");

// The tool's name for tooltips, or "" for a value that is not a tool.
inline const char* toolName(ToolId id)
{
    const std::size_t i = static_cast<std::size_t>(id);
    return i < kToolCount ? kToolInfos[i].name : "";
}

// The letter that selects the tool (upper case; the shortcut has no modifier),
// or '\0' for a value that is not a tool.
inline char toolKey(ToolId id)
{
    const std::size_t i = static_cast<std::size_t>(id);
    return i < kToolCount ? kToolInfos[i].key : '\0';
}
