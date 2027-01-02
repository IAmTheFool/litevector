#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>
#include "core/geometry/curve_fit.hpp"
#include "core/geometry/cutting.hpp"
#include "core/geometry/path_simplify.hpp"

// The filled outline of a Blob Brush stroke.
namespace blob
{
struct Dab
{
    Point at;
    double radius;
};

// The area a round brush covers going through the dabs. A steady width follows
// a fitted curve; a changing one (pen pressure) is the union of a circle at
// each place and the taper between neighbours. Nothing if the engine fails.
inline std::optional<std::vector<Path>> area(const std::vector<Dab>& dabs, double tolerance, double span)
{
    if (dabs.empty())
        return std::nullopt;
    double thin = dabs.front().radius, wide = thin;
    for (const Dab& d : dabs)
        thin = std::min(thin, d.radius), wide = std::max(wide, d.radius);

    // Places crowded together add nothing but work.
    std::vector<Dab> kept{dabs.front()};
    for (const Dab& d : dabs)
        if (distance(kept.back().at, d.at) >= std::max(tolerance, d.radius * 0.25))
            kept.push_back(d);
    if (distance(kept.back().at, dabs.back().at) > 0)
        kept.push_back(dabs.back());

    const auto circle = [](const Dab& d) {
        return shape::ellipsePath(shape::makeBox(d.at - Point{d.radius, d.radius}, d.at + Point{d.radius, d.radius}, false, false));
    };
    if (kept.size() == 1)
        return std::vector<Path>{circle(kept.front())};
    if (wide - thin < 0.01 * wide)
    {
        std::vector<Point> points;
        for (const Dab& d : dabs)
            points.push_back(d.at);
        return cutting::swept(curvefit::fit(points, tolerance, span), 2 * wide);
    }

    BooleanOperand pieces;
    const double turn = selops::detail::winding(selops::detail::sampled(circle(kept.front())));
    for (std::size_t i = 0; i < kept.size(); ++i)
    {
        pieces.paths.push_back(circle(kept[i]));
        if (i + 1 == kept.size())
            break;
        const Dab &a = kept[i], &b = kept[i + 1];
        const double gap = distance(a.at, b.at), slope = gap > 0 ? (a.radius - b.radius) / gap : 1;
        if (std::abs(slope) >= 1) // one circle holds the other
            continue;
        const Point u = (b.at - a.at) * (1.0 / gap), n{-u.y, u.x};
        const double across = std::sqrt(1 - slope * slope);
        const Point left = u * slope + n * across, right = u * slope - n * across; // the tangent points
        Path quad;
        quad.closed = true;
        for (const Point p : {a.at + left * a.radius, b.at + left * b.radius, b.at + right * b.radius, a.at + right * a.radius})
            quad.anchors.push_back(Anchor{p, {}, {}, false});
        if ((selops::detail::winding(selops::detail::sampled(quad)) < 0) != (turn < 0))
            std::reverse(quad.anchors.begin(), quad.anchors.end()); // all one way round
        pieces.paths.push_back(std::move(quad));
    }
    auto out = boolean::compute(pieces, {}, BooleanOp::Unite);
    if (out)
        for (Path& p : *out)
            if (Path fewer = pathsimplify::simplify(p, tolerance * 0.5); fewer.anchors.size() >= 3)
                p = std::move(fewer);
    return out;
}
} // namespace blob
