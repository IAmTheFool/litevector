#pragma once
#include <optional>
#include <vector>
#include "core/geometry/boolean/rebuild.hpp"
#include "core/geometry/boolean/split.hpp"

// The boolean engine. This is the only header a caller needs.
namespace boolean
{
// The closed paths of `a` and `b` combined: none when the result is empty.
// Nothing is returned when the engine could not do it, and the caller must then
// leave the shapes as they were.
inline std::optional<std::vector<Path>> compute(const BooleanOperand& a, const BooleanOperand& b, BooleanOp op)
{
    const std::optional<Graph> graph = buildGraph(a, b);
    if (!graph)
        return std::nullopt;
    return rebuild(*graph, boundary(*graph, op, a.fillRule, b.fillRule));
}
} // namespace boolean
