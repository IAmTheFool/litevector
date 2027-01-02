#pragma once
#include <cstddef>
#include <ostream>
#include <vector>
#include "core/document/stroke_geometry.hpp"
#include "io/text_numbers.hpp"

// The parts of the SVG export (svg_export.hpp) that write path data and how a
// stroke is drawn.
namespace svg::detail
{
template <std::floating_point T>
void putNumber(std::ostream& out, T v)
{
    textnum::putReal(out, v);
}

inline void putPoint(std::ostream& out, Point p)
{
    putNumber(out, p.x);
    out.put(' ');
    putNumber(out, p.y);
}

// "M x y" then one L or C per segment, and Z for a closed path.
inline void putPathData(std::ostream& out, const Path& path)
{
    if (path.anchors.empty())
        return;
    out << 'M';
    putPoint(out, path.anchors[0].pos);
    for (std::size_t i = 0; i < path.segmentCount(); ++i)
    {
        const Cubic c = path.segment(i);
        if (c.isStraight())
        {
            out << " L";
            putPoint(out, c.p3);
        }
        else
        {
            out << " C";
            putPoint(out, c.p1);
            out.put(' ');
            putPoint(out, c.p2);
            out.put(' ');
            putPoint(out, c.p3);
        }
    }
    if (path.closed)
        out << " Z";
}

// Every path that has anchors, one after the other.
inline void putPathList(std::ostream& out, const std::vector<Path>& paths)
{
    bool first = true;
    for (const Path& path : paths)
    {
        if (path.anchors.empty())
            continue;
        if (!first)
            out.put(' ');
        putPathData(out, path);
        first = false;
    }
}

inline const char* capName(StrokeCap c)
{
    return c == StrokeCap::Round ? "round" : (c == StrokeCap::Square ? "square" : "butt");
}
inline const char* joinName(StrokeJoin j)
{
    return j == StrokeJoin::Round ? "round" : (j == StrokeJoin::Bevel ? "bevel" : "miter");
}

// The stroke-* attributes of one part, after `stroke="...`; the last value is
// left open for the caller to close.
inline void putStrokeAttributes(std::ostream& out, const ShapeStyle& st, const StrokePart& part)
{
    out << "\" stroke-width=\"";
    putNumber(out, part.width);
    out << "\" stroke-linecap=\"" << capName(st.cap) << "\" stroke-linejoin=\"" << joinName(part.join);
    if (st.miterLimit != kDefaultMiterLimit)
    {
        out << "\" stroke-miterlimit=\"";
        putNumber(out, st.miterLimit);
    }
    if (part.dashes.empty())
        return;
    out << "\" stroke-dasharray=\"";
    for (std::size_t i = 0; i < part.dashes.size(); ++i)
    {
        if (i > 0)
            out.put(' ');
        putNumber(out, part.dashes[i]);
    }
    if (part.dashOffset > 0.0f)
    {
        out << "\" stroke-dashoffset=\"";
        putNumber(out, part.dashOffset);
    }
}
} // namespace svg::detail
