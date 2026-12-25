#pragma once
#include <cstdint>
#include <optional>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/live_shape.hpp"
#include "core/document/node_id.hpp"
#include "core/document/path.hpp"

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

inline constexpr float kMinStrokeWidth = 0.5f; // document units
inline constexpr float kMaxStrokeWidth = 100.0f;
inline constexpr float kMinOpacity = 0.05f; // the maximum is 1

// The look of a shape: an optional fill, an optional stroke, and how the stroke
// is drawn. `opacity` scales the alpha of both. The colors themselves stay
// opaque in practice (the picker makes them so); the alpha is there for files.
struct ShapeStyle
{
    std::optional<Rgba8> fill = Rgba8{255, 255, 255, 255};
    std::optional<Rgba8> stroke = Rgba8{20, 20, 20, 255};
    float strokeWidth = 2.0f;
    StrokeCap cap = StrokeCap::Butt;
    StrokeJoin join = StrokeJoin::Miter;
    float opacity = 1.0f;

    friend constexpr bool operator==(const ShapeStyle&, const ShapeStyle&) = default;
};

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

    friend constexpr bool operator==(const Shape&, const Shape&) = default;
};
