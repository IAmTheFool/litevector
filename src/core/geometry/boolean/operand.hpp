#pragma once
#include <cstdint>
#include <vector>
#include "core/document/path.hpp"

// What a boolean operation works on: two operands, each a set of paths read
// with its own fill rule.
enum class BooleanOp : std::uint8_t
{
    Unite,
    Subtract, // the first without the second
    Intersect,
    Exclude, // in one of them, not in both
};

struct BooleanOperand
{
    std::vector<Path> paths;
    ShapeFillRule fillRule = ShapeFillRule::NonZero;
};

namespace boolean
{
// Whether a winding number is inside under a fill rule.
constexpr bool filled(int winding, ShapeFillRule rule)
{
    return rule == ShapeFillRule::EvenOdd ? winding % 2 != 0 : winding != 0;
}

// Whether a point is in the result, from whether it is in each operand.
constexpr bool combine(BooleanOp op, bool a, bool b)
{
    switch (op)
    {
    case BooleanOp::Unite: return a || b;
    case BooleanOp::Subtract: return a && !b;
    case BooleanOp::Intersect: return a && b;
    case BooleanOp::Exclude: return a != b;
    }
    return false;
}
} // namespace boolean
