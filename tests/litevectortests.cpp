// Tests cover core/, workers/, io/ and state/ only: none of them include
// liteui.hpp, so no window is needed. One .inc file per domain in cases/.
#include <numbers>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include "test_optional.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <locale>
#include <map>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <typeinfo>
#include <vector>

#include "state/context_commands.hpp"
#include "core/workspace/popup_place.hpp"
#include "core/tools/cursor_image.hpp"
#include "core/text/number_input.hpp"
#include "core/document/commands.hpp"
#include "core/document/document_check.hpp"
#include "core/document/drawing.hpp"
#include "core/document/drawing_types.hpp"
#include "core/document/edit_scope.hpp"
#include "core/document/hit_test.hpp"
#include "core/document/history.hpp"
#include "core/document/document.hpp"
#include "core/document/page_size.hpp"
#include "core/document/path.hpp"
#include "core/document/path_geometry.hpp"
#include "core/document/scope.hpp"
#include "core/document/selection.hpp"
#include "core/document/shape.hpp"
#include "core/geometry/affine.hpp"
#include "core/workspace/dock_layout.hpp"
#include "core/workspace/dock_place.hpp"
#include "core/perf/frame_times.hpp"
#include "core/perf/pan_sweep.hpp"
#include "core/perf/timing_stats.hpp"
#include "core/viewport/pan_reuse.hpp"
#include "perf/big_document.hpp"
#include "boolean_graph_check.hpp"
#include "boolean_oracle.hpp"
#include "core/geometry/bezier.hpp"
#include "core/geometry/boolean/boolean.hpp"
#include "core/geometry/stroke_outline.hpp"
#include "state/pathfinder_grid.hpp"
#include "core/geometry/boolean/intersect.hpp"
#include "core/geometry/boolean/operand.hpp"
#include "core/geometry/roots.hpp"
#include "core/geometry/bounds.hpp"
#include "core/geometry/point.hpp"
#include "core/geometry/shape_geometry.hpp"
#include "core/ops/align_ops.hpp"
#include "core/ops/anchor_ops.hpp"
#include "core/tools/anchor_point_tool.hpp"
#include "core/geometry/curve_fit.hpp"
#include "core/ops/outline_ops.hpp"
#include "core/tools/pencil_tool.hpp"
#include "core/tools/smooth_tool.hpp"
#include "core/tools/shaper_tool.hpp"
#include "core/ops/cut_ops.hpp"
#include "core/ops/pathfinder_ops.hpp"
#include "pathfinder_check.hpp"
#include "core/tools/blob_tool.hpp"
#include "core/ops/tidy_ops.hpp"
#include <random>
#include "core/geometry/redraw.hpp"
#include "state/path_commands.hpp"
#include "core/tools/scissors_tool.hpp"
#include "core/ops/clipboard_ops.hpp"
#include "core/ops/join_ops.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/style/style_defaults.hpp"
#include "core/tools/box_tools.hpp"
#include "core/tools/direct_select_tool.hpp"
#include "core/tools/hand_tool.hpp"
#include "core/tools/pen_tool.hpp"
#include "core/tools/curvature_tool.hpp"
#include "core/tools/select_handles.hpp"
#include "core/tools/select_tool.hpp"
#include "core/tools/shape_tool.hpp"
#include "core/tools/tool.hpp"
#include "core/tools/tool_registry.hpp"
#include "core/tools/tool_set.hpp"
#include "core/color/color_picker.hpp"
#include "core/color/hsv.hpp"
#include "core/color/recent_colors.hpp"
#include "core/notice/notice.hpp"
#include "core/viewport/view_geometry.hpp"
#include "core/viewport/viewport.hpp"
#include "io/file_name.hpp"
#include "io/litevector_file.hpp"
#include "io/litevector_read.hpp"
#include "io/svg_export.hpp"
#include "io/document_load.hpp"
#include "state/png_export.hpp"
#include "io/text_numbers.hpp"
#include "workers/worker_pool.hpp"
#include "state/app_state.hpp"
#include "state/background_state.hpp"
#include "state/document_session.hpp"
#include "state/edit_commands.hpp"
#include "state/file_jobs.hpp"
#include "state/layer_commands.hpp"
#include "state/layer_drag.hpp"
#include "core/raster/thumbnail.hpp"
#include "state/guide_commands.hpp"
#include "core/viewport/ruler.hpp"
#include "core/tools/transform_tools.hpp"
#include "core/text/outline_builder.hpp"
#include "state/text_commands.hpp"
#include "state/transform_commands.hpp"
#include "state/transform_dialog_commands.hpp"
#include "state/option_editing.hpp"
#include "state/isolation_commands.hpp"
#include "state/overlays.hpp"
#include "state/pending_action.hpp"
#include "state/status_text.hpp"
#include "state/swatch_commands.hpp"
#include "state/swatch_grid.hpp"
#include "state/style_editing.hpp"
#include "state/tool_state.hpp"
#include "state/ui_state.hpp"

namespace
{
bool near(double a, double b, double eps = 0.01) { return std::fabs(a - b) <= eps; }

// The value of an optional that a test expects to hold one. An empty one fails the
// test (Catch2 reports the exception) instead of being dereferenced; clang-tidy
// cannot see that a REQUIRE(x.has_value()) guards the access after it.
template <class T>
const T& must(const std::optional<T>& o)
{
    if (!o)
        throw std::logic_error("expected a value, got an empty optional");
    return *o;
}
// A temporary is returned by value, so the result never refers to it after the statement.
template <class T>
T must(std::optional<T>&& o)
{
    if (!o)
        throw std::logic_error("expected a value, got an empty optional");
    return std::move(*o);
}

// A closed rectangle shape in the default style.
Shape testRect(double x0, double y0, double x1, double y1)
{
    Shape s;
    s.subpaths = {shape::rectPath(Bounds{x0, y0, x1, y1})};
    return s;
}

// The parent of a node (0 when there is none), and whether it is a group.
NodeId parentOf(const Drawing& d, NodeId id)
{
    const Node* n = findNode(d.document(), id);
    return n ? n->parent : 0;
}
bool inGroup(const Drawing& d, NodeId id)
{
    const Node* p = findNode(d.document(), parentOf(d, id));
    return p && isGroup(p->content);
}
// What is wrong with the tree, or "" when it is sound: REQUIRE(treeProblem(d) == "")
// shows the problem when it fails.
std::string treeProblem(const Drawing& d) { return validateDocument(d.document()).value_or(""); }

// A compound shape: an outer rectangle and an inner one, both running the same way
// (so only the even-odd rule cuts the hole; non-zero fills it).
Shape testDonut(const Bounds& outer, const Bounds& inner, ShapeFillRule rule = ShapeFillRule::EvenOdd)
{
    Shape s;
    s.subpaths = {shape::rectPath(outer), shape::rectPath(inner)};
    s.fillRule = rule;
    return s;
}

// Everything a tool needs, owned in one place. Zoom 1: a screen unit is a document unit.
struct ToolRig
{
    Drawing drawing;
    Selection selection;
    ShapeStyle style;
    EditScope scope;
    double px = 1.0;
    bool outline = false; // outline view on
    ToolOptions options;
    SnapSettings snap; // off unless a test turns it on
    ToolContext ctx() { return ToolContext{drawing, selection, style, scope, px, outline, options, snap}; }
};

PointerInfo withMods(bool shift = false, bool alt = false)
{
    PointerInfo info;
    info.mods.shift = shift;
    info.mods.alt = alt;
    return info;
}

// A whole press-drag-release with a tool.
void dragWith(Tool& tool, ToolRig& rig, Point from, Point to, PointerInfo info = {})
{
    ToolContext c = rig.ctx();
    tool.pointerDown(c, from, info);
    tool.pointerMove(c, to, info);
    tool.pointerUp(c, to, info);
}

// A press and release in place.
void clickWith(Tool& tool, ToolRig& rig, Point at, PointerInfo info = {})
{
    ToolContext c = rig.ctx();
    tool.pointerDown(c, at, info);
    tool.pointerUp(c, at, info);
}

// A path in the temp directory for a test file.
std::string tempLitevector(const char* name)
{
    return (std::filesystem::temp_directory_path() / name).string();
}

// The shapes' paths and looks, without the ids (which a reload gives anew). Takes
// any two lists of shapes: a vector, a ShapeList.
template <class A, class B>
bool sameShapes(const A& a, const B& b)
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (!(a[i].subpaths == b[i].subpaths) || a[i].fillRule != b[i].fillRule || !(a[i].style == b[i].style))
            return false;
    return true;
}
} // namespace

#include "cases/geometry.inc"
#include "cases/boolean_foundations.inc"
#include "cases/boolean_intersect.inc"
#include "cases/boolean_graph.inc"
#include "cases/boolean_classify.inc"
#include "cases/boolean_rebuild.inc"
#include "cases/boolean_regressions.inc"
#include "cases/path.inc"
#include "cases/shapes.inc"
#include "cases/drawing.inc"
#include "cases/history.inc"
#include "cases/selection.inc"
#include "cases/hit_test.inc"
#include "cases/number_input.inc"
#include "cases/ops.inc"
#include "cases/tools.inc"
#include "cases/select_tools.inc"
#include "cases/pen_tool.inc"
#include "cases/curvature_tool.inc"
#include "cases/style.inc"
#include "cases/litevector_file.inc"
#include "cases/litevector_robust.inc"
#include "cases/svg.inc"
#include "cases/svg_import.inc"
#include "cases/png_export.inc"
#include "cases/artboards.inc"
#include "cases/compound_shape.inc"
#include "cases/live_paint.inc"
#include "cases/gradient.inc"
#include "cases/compound.inc"
#include "cases/document_tree.inc"
#include "cases/app_state.inc"
#include "cases/edit_commands.inc"
#include "cases/scope.inc"
#include "cases/state.inc"
#include "cases/overlays.inc"
#include "cases/viewport.inc"
#include "cases/view_geometry.inc"
#include "cases/text_numbers.inc"
#include "cases/page.inc"
#include "cases/hsv.inc"
#include "cases/layers.inc"
#include "cases/isolation.inc"
#include "cases/compound_make.inc"
#include "cases/tool_options.inc"
#include "cases/live_shapes.inc"
#include "cases/shape_tools.inc"
#include "cases/live_corners.inc"
#include "cases/boolean_commands.inc"
#include "cases/outline_stroke.inc"
#include "cases/shape_builder.inc"
#include "cases/transform_fields.inc"
#include "cases/guides.inc"
#include "cases/snapping.inc"
#include "cases/transform_tools.inc"
#include "cases/transform_again.inc"
#include "cases/anchor_point_tool.inc"
#include "cases/path_editing.inc"
#include "cases/pencil_tool.inc"
#include "cases/redraw.inc"
#include "cases/cutting.inc"
#include "cases/blob.inc"
#include "cases/pathfinder.inc"
#include "cases/outline.inc"
#include "cases/swatches.inc"
#include "cases/clip.inc"
#include "cases/layering.inc"
#include "cases/workers.inc"
#include "cases/file_jobs.inc"
#include "cases/pdf_export.inc"
#include "cases/perf.inc"
#include "cases/text_outlines.inc"
#include "cases/text_tool.inc"
#include "cases/text_frame.inc"
#include "cases/text_create_outlines.inc"
#include "core/document/artwork_cache.hpp"
#include "cases/artwork_cache.inc"
#include "state/autosave.hpp"
#include "cases/autosave.inc"
#include "state/preferences.hpp"
#include "cases/preferences.inc"
#include "state/system_clipboard.hpp"
#include "cases/system_clipboard.inc"
#include "cases/dock.inc"
#include "cases/tool_groups.inc"
#include "cases/selection_tools.inc"
#include "state/select_commands.hpp"
#include "cases/select_same.inc"
#include "cases/align.inc"
#include "io/pdf/export.hpp"
#include "state/transform_commands.hpp"
#include "state/transform_dialog_commands.hpp"
#include "cases/units.inc"
#include "core/input/key_map.hpp"
#include "state/shortcut_editing.hpp"
#include "cases/shortcuts.inc"
#include "cases/bounds_paste.inc"
#include "cases/sublayers.inc"
#include "cases/layer_arrange.inc"
#include "cases/stroke.inc"
#include "cases/arrowheads.inc"
#include "cases/width_profile.inc"
