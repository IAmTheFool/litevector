#pragma once
#include <array>
#include <cstddef>
#include <string_view>
#include "core/tools/tool_registry.hpp"

// The mouse cursor of every tool, as data: one row per ToolId, in the same
// order. cursor_image.hpp turns a row into pixels.
//
// `strokes` are polylines separated by spaces; a point is two hex digits (x, y)
// on a grid of 0..f.

enum class CursorKind
{
    Arrow,       // the system's arrow
    Text,        // the system's I-beam
    Hand,        // the system's open hand
    HollowArrow, // the white arrow
    Cross,       // a crosshair with the strokes as a small badge beside it
    Tip,         // the strokes alone; the first point is the hot spot
};

struct CursorArt
{
    ToolId id;
    CursorKind kind;
    std::string_view strokes;
};

inline constexpr std::array<CursorArt, kToolCount> kCursorArt{{
    {ToolId::Select, CursorKind::Arrow, ""},
    {ToolId::DirectSelect, CursorKind::HollowArrow, ""},
    {ToolId::GroupSelect, CursorKind::HollowArrow, "808f 08f8"},
    {ToolId::Lasso, CursorKind::Cross, "61b1e3e6b969363361 495a5c4f"},
    {ToolId::MagicWand, CursorKind::Tip, "3330 3336 3303 3363 55ee"},
    {ToolId::Pen, CursorKind::Tip, "00c4ea8e4c00 0077"},
    {ToolId::Pencil, CursorKind::Tip, "0062fbbf2600 6226"},
    {ToolId::Rect, CursorKind::Cross, "13d3dc1c13"},
    {ToolId::Ellipse, CursorKind::Cross, "51a1e5eaae5e1a1551"},
    {ToolId::Line, CursorKind::Cross, "2dd2"},
    {ToolId::Arc, CursorKind::Cross, "2d2936639 6d2"},
    {ToolId::Spiral, CursorKind::Cross, "8889a9a66656 6b bbb4 44 4d"},
    {ToolId::RectGrid, CursorKind::Cross, "11e1ee1e11 616e a1ae 161 1a ea"},
    {ToolId::PolarGrid, CursorKind::Cross, "51a1e5eaae5e1a1551 818e 18e8"},
    {ToolId::Polygon, CursorKind::Cross, "81e6bd5d2681"},
    {ToolId::Star, CursorKind::Cross, "80a5f6b9cf8b4f79066580"},
    {ToolId::Rotate, CursorKind::Cross, "d7c4a2724427 2a4c7dadcb d7d3 d793"},
    {ToolId::Scale, CursorKind::Cross, "19797f1f19 4ce1 a1e1e5"},
    {ToolId::Reflect, CursorKind::Cross, "8083 8689 8cff 535d1d53 b3bdfdb3"},
    {ToolId::Shear, CursorKind::Cross, "43f3cc0c43"},
    {ToolId::Gradient, CursorKind::Cross, "13d3dc1c13 535c 939c"},
    {ToolId::Eyedropper, CursorKind::Tip, "0031a8 00138a 6cc6 9bcefefcecb9"},
    {ToolId::AnchorPoint, CursorKind::Tip, "00a600 006a"},
    {ToolId::Scissors, CursorKind::Cross, "11cc 1cc1"},
    {ToolId::ShapeBuilder, CursorKind::Cross, "11a1aa1a11 55e5ee5e55"},
    {ToolId::Text, CursorKind::Text, ""},
    {ToolId::Artboard, CursorKind::Cross, "404f b0bf 04f4 0bfb"},
    {ToolId::Hand, CursorKind::Hand, ""},
    {ToolId::Curvature, CursorKind::Tip, "00c4ea8e4c00 7acf"},
    {ToolId::Smooth, CursorKind::Tip, "0062fbbf2600 8bdb"},
    {ToolId::Shaper, CursorKind::Tip, "0062fbbf2600 9dfd9"},
    {ToolId::Eraser, CursorKind::Cross, "11e1e818 11"},
    {ToolId::PathEraser, CursorKind::Tip, "0062fbbf2600 8afd"},
    {ToolId::Knife, CursorKind::Tip, "00e8b700 99"},
    {ToolId::BlobBrush, CursorKind::Tip, "0062fbbf2600 9bdd"},
    {ToolId::LivePaint, CursorKind::Tip, "007a70 7a4e 4e00 bdef"},
    {ToolId::Width, CursorKind::Cross, "11f1f1 515f"},
}};

namespace cursor_detail
{
constexpr bool artInOrder()
{
    for (std::size_t i = 0; i < kToolCount; ++i)
        if (static_cast<std::size_t>(kCursorArt[i].id) != i) // (a missing row has the wrong id for its place)
            return false;
    return true;
}
} // namespace cursor_detail
static_assert(cursor_detail::artInOrder(), "kCursorArt needs exactly one row per ToolId, in the same order as the enum");

inline constexpr const CursorArt& cursorArt(ToolId id) { return kCursorArt[static_cast<std::size_t>(id)]; }

// Whether the app draws this cursor itself (the others are the system's).
inline constexpr bool isDrawnCursor(CursorKind kind)
{
    return kind == CursorKind::HollowArrow || kind == CursorKind::Cross || kind == CursorKind::Tip;
}
