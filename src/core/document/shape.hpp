#pragma once
#include <cstdint>
#include <optional>
#include <vector>
#include "core/color/rgba.hpp"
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

// A shape has an id that is unique in its document and does not change when the
// shape moves in the drawing order, so selections and history can name it.
using ShapeId = std::uint32_t;

// One drawn object: one or more paths (a compound path: a donut is two) and its
// look. The paths are filled together by `fillRule`; each is stroked on its own.
// `group` is 0 for a shape on its own; shapes with the same non-zero group are
// selected and moved together.
struct Shape
{
    ShapeId id = 0;
    std::vector<Path> subpaths;
    ShapeFillRule fillRule = ShapeFillRule::NonZero;
    ShapeStyle style;
    std::uint32_t group = 0;

    friend constexpr bool operator==(const Shape&, const Shape&) = default;
};
