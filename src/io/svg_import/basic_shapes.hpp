#pragma once
// SVG's basic shapes as paths: ellipse, (rounded) rectangle, line and polygon.

#include <algorithm>
#include <cstddef>
#include <vector>
#include "io/svg_import/path_data.hpp"

namespace svgimport
{
inline std::vector<Path> ellipsePath(Point c, double rx, double ry)
{
    if (!(rx > 0) || !(ry > 0))
        return {};
    PathBuilder b;
    const double kx = rx * 0.5522847498307936, ky = ry * 0.5522847498307936;
    b.moveTo({c.x + rx, c.y});
    b.cubicTo({c.x + rx, c.y + ky}, {c.x + kx, c.y + ry}, {c.x, c.y + ry});
    b.cubicTo({c.x - kx, c.y + ry}, {c.x - rx, c.y + ky}, {c.x - rx, c.y});
    b.cubicTo({c.x - rx, c.y - ky}, {c.x - kx, c.y - ry}, {c.x, c.y - ry});
    b.cubicTo({c.x + kx, c.y - ry}, {c.x + rx, c.y - ky}, {c.x + rx, c.y});
    b.close();
    return b.take();
}

inline std::vector<Path> rectPath(double x, double y, double w, double h, double rx, double ry)
{
    if (!(w > 0) || !(h > 0))
        return {};
    rx = std::clamp(rx, 0.0, w / 2);
    ry = std::clamp(ry, 0.0, h / 2);
    PathBuilder b;
    if (rx <= 0 || ry <= 0)
    {
        b.moveTo({x, y});
        b.lineTo({x + w, y});
        b.lineTo({x + w, y + h});
        b.lineTo({x, y + h});
        b.close();
        return b.take();
    }
    b.moveTo({x + rx, y});
    auto side = [&](Point to) // skipped when the corners use up the whole side
    {
        if (distance(b.current(), to) > 1e-9)
            b.lineTo(to);
    };
    side({x + w - rx, y});
    b.arcTo(rx, ry, 0, false, true, {x + w, y + ry});
    side({x + w, y + h - ry});
    b.arcTo(rx, ry, 0, false, true, {x + w - rx, y + h});
    side({x + rx, y + h});
    b.arcTo(rx, ry, 0, false, true, {x, y + h - ry});
    side({x, y + ry});
    b.arcTo(rx, ry, 0, false, true, {x + rx, y});
    b.close();
    return b.take();
}

// <line>, <polyline> and <polygon>: a list of x y pairs. A lone last number is dropped.
inline std::vector<Path> polyPath(const std::vector<double>& xy, bool closed)
{
    PathBuilder b;
    for (std::size_t i = 0; i + 1 < xy.size(); i += 2)
    {
        const Point p{xy[i], xy[i + 1]};
        i == 0 ? b.moveTo(p) : b.lineTo(p);
    }
    if (closed)
        b.close();
    return b.take();
}
} // namespace svgimport
