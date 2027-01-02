#pragma once
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/live_shape.hpp"
#include "core/document/node_id.hpp"
#include "core/document/paint.hpp"
#include "core/document/path.hpp"
#include "core/document/text_object.hpp"
#include "core/geometry/live_corners.hpp"
#include "core/geometry/width_profile.hpp"

// How the ends and the corners of a stroke look. The numbers are part of the
// .litevector format (version 1): never renumber.
enum class StrokeCap : std::uint8_t
{
    Butt = 0,
    Round = 1,
    Square = 2,
};
enum class StrokeJoin : std::uint8_t
{
    Miter = 0,
    Round = 1,
    Bevel = 2,
};
// Where the stroke lies on a closed path. An open path is always centred.
enum class StrokeAlign : std::uint8_t
{
    Center = 0,
    Inside = 1,
    Outside = 2,
};

// The head at an end of an open path. The numbers are part of the file format.
enum class Arrowhead : std::uint8_t
{
    None = 0,
    Triangle = 1,
    Barbed = 2,
    Open = 3,
    Circle = 4,
    Square = 5,
    Diamond = 6,
    Bar = 7,
};
inline constexpr int kArrowheadCount = 8;
inline constexpr const char* kArrowheadNames[kArrowheadCount] = {"None",   "Triangle", "Barbed",  "Open",
                                                                 "Circle", "Square",   "Diamond", "Bar"};
// Where an arrowhead sits: its tip on the end of the path (the line is shortened
// to meet it), or added beyond the end.
enum class ArrowTip : std::uint8_t
{
    AtEnd = 0,
    Beyond = 1,
};
inline constexpr float kMinArrowScale = 0.25f; // times the size that goes with the stroke width
inline constexpr float kMaxArrowScale = 10.0f;

inline constexpr float kMinStrokeWidth = 0.5f; // document units
inline constexpr float kMaxStrokeWidth = 100.0f;
inline constexpr float kMinOpacity = 0.05f; // the maximum is 1
inline constexpr float kDefaultMiterLimit = 4.0f; // SVG's default
inline constexpr float kMinMiterLimit = 1.0f;
inline constexpr float kMaxMiterLimit = 20.0f;
inline constexpr float kMaxDash = 100.0f; // a dash or a gap, in document units
inline constexpr float kMaxDashOffset = 6 * kMaxDash; // the longest pattern

// The look of a shape: an optional fill, an optional stroke, and how the stroke
// is drawn. Each color has its own alpha (see-through colors), and `opacity`
// scales the alpha of both. A miter corner longer than `miterLimit` times the
// width is bevelled. The stroke is dashed when `dash` is above 0, with up to two
// more dash and gap pairs after the first (a pair whose dash is 0 is left out).
// How a shape or group mixes with what is under it: the separable modes of CSS
// and SVG. The order is that of liteui's LayerBlend and of the file format.
enum class BlendMode : std::uint8_t
{
    Normal,
    Multiply,
    Screen,
    Overlay,
    Darken,
    Lighten,
    ColorDodge,
    ColorBurn,
    HardLight,
    SoftLight,
    Difference,
    Exclusion,
};
struct BlendModeInfo
{
    const char* label; // in the Blend menu
    const char* css;   // in SVG
};
inline constexpr BlendModeInfo kBlendModes[] = {
    {"Normal", "normal"},           {"Multiply", "multiply"},     {"Screen", "screen"},
    {"Overlay", "overlay"},         {"Darken", "darken"},         {"Lighten", "lighten"},
    {"Color Dodge", "color-dodge"}, {"Color Burn", "color-burn"}, {"Hard Light", "hard-light"},
    {"Soft Light", "soft-light"},   {"Difference", "difference"}, {"Exclusion", "exclusion"},
};
inline constexpr int kBlendModeCount = 12;
static_assert(std::size(kBlendModes) == kBlendModeCount);
inline const BlendModeInfo& blendInfo(BlendMode b) { return kBlendModes[static_cast<int>(b)]; }

struct ShapeStyle
{
    std::optional<Paint> fill = Paint{Rgba8{255, 255, 255, 255}};
    std::optional<Paint> stroke = Paint{Rgba8{20, 20, 20, 255}};
    float strokeWidth = 2.0f;
    StrokeCap cap = StrokeCap::Butt;
    StrokeJoin join = StrokeJoin::Miter;
    float miterLimit = kDefaultMiterLimit;
    float dash = 0.0f; // length of a dash, document units; 0 is a solid line
    float gap = 0.0f;  // space between dashes; 0 means the same as `dash`
    float opacity = 1.0f;
    BlendMode blend = BlendMode::Normal;
    StrokeAlign align = StrokeAlign::Center;
    float dash2 = 0.0f, gap2 = 0.0f; // a gap of 0 means the same as its dash
    float dash3 = 0.0f, gap3 = 0.0f;
    float dashOffset = 0.0f; // how far into the pattern a path starts
    // Stretches the pattern so that a dash is centred on every corner and path
    // end. The offset is not used then.
    bool fitDashes = false;
    // Heads on the ends of open paths, painted like the stroke and sized by its
    // width. "Start" is the path's first anchor.
    Arrowhead startArrow = Arrowhead::None, endArrow = Arrowhead::None;
    float startArrowScale = 1.0f, endArrowScale = 1.0f;
    ArrowTip arrowTip = ArrowTip::AtEnd;
    // A width that varies along each path (width_profile.hpp). Such a stroke is
    // centred, and its dashes are not fitted to corners.
    WidthProfile widths{};

    friend bool operator==(const ShapeStyle&, const ShapeStyle&) = default;
};

// The gap a dashed stroke is drawn with.
inline float dashGapOf(const ShapeStyle& s) { return s.gap > 0.0f ? s.gap : s.dash; }

// Dash, gap, dash, gap... as it is drawn; empty for a solid line.
inline std::vector<float> dashPatternOf(const ShapeStyle& s)
{
    if (!(s.dash > 0.0f))
        return {};
    std::vector<float> out{s.dash, dashGapOf(s)};
    for (const auto& [dash, gap] : {std::pair{s.dash2, s.gap2}, std::pair{s.dash3, s.gap3}})
        if (dash > 0.0f)
            out.insert(out.end(), {dash, gap > 0.0f ? gap : dash});
    return out;
}

// One drawn object: one or more paths (a compound path: a donut is two) and its
// look. The paths are filled together by `fillRule`; each is stroked on its own.
// `id` is the id of the node that holds the shape; the document sets it when the
// shape is put in, and validateDocument() checks that the two agree. Groups are
// nodes of their own (node.hpp), not a field of the shape.
struct Shape
{
    NodeId id = 0;
    std::vector<Path> subpaths;
    ShapeFillRule fillRule = ShapeFillRule::NonZero;
    ShapeStyle style;
    // What the shape was drawn as, so its tool options can still change (see
    // live_shape.hpp). Only meaningful while isLive(shape) (shape_transform.hpp).
    std::optional<LiveShape> live;
    bool clipping = false; // the mask of its group (clip.hpp)
    // The text these paths were made from (text_object.hpp). Only meaningful
    // while isText(shape).
    std::optional<TextObject> text;

    friend bool operator==(const Shape&, const Shape&) = default;
};

// Whether the shape is a frame with text in or along it.
inline bool isFrameText(const Shape& s) { return s.text.has_value() && s.text->flow != TextFlow::Point; }

// A shape's drawn paths: either its own (borrowed, no copy) or ones derived from
// them. Keep it in a local while using get().
class DrawnPaths
{
public:
    explicit DrawnPaths(const std::vector<Path>& source) : borrowed_(&source) {}
    explicit DrawnPaths(std::vector<Path>&& derived) : owned_(std::move(derived)) {}
    const std::vector<Path>& get() const& { return borrowed_ ? *borrowed_ : owned_; }
    const std::vector<Path>& get() const&& = delete; // would dangle
    // For passing straight to a function: valid until the end of the full expression.
    const std::vector<Path>& inExpression() const { return get(); }
    auto begin() const { return get().begin(); }
    auto end() const { return get().end(); }
    bool empty() const { return get().empty(); }

private:
    const std::vector<Path>* borrowed_ = nullptr;
    std::vector<Path> owned_;
};

// The shape's own paths with their live corners applied. For a frame text this is
// the frame, not the letters.
inline DrawnPaths outlinePaths(const Shape& s)
{
    if (!livecorner::any(s.subpaths))
        return DrawnPaths(s.subpaths);
    return DrawnPaths(livecorner::rounded(s.subpaths));
}

// What is painted, exported and clicked: the letters of a frame text, else the
// shape's own paths with their live corners applied.
inline DrawnPaths drawnPaths(const Shape& s)
{
    if (s.text.has_value() && s.text->flow != TextFlow::Point)
        return DrawnPaths(s.text->glyphs);
    return outlinePaths(s);
}

inline ShapeFillRule drawnFillRule(const Shape& s) { return isFrameText(s) ? ShapeFillRule::NonZero : s.fillRule; }
