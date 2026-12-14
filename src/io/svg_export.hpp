#pragma once
#include <cstddef>
#include <ostream>
#include <sstream>
#include <string>
#include "core/document/drawing.hpp"
#include "io/litevector_read.hpp"
#include "io/text_numbers.hpp"

// SVG export: the page as the viewBox, each shape as one <path>, in drawing order.
// Colors are written as #rrggbb with separate fill-opacity and stroke-opacity (the
// shape's opacity times each color's alpha), which is how the canvas paints them.
// Shapes outside the page are written too; the viewBox crops them. Groups are not
// written (SVG groups would change nothing about how it looks). Numbers go through
// io/text_numbers.hpp, so the output is the same on every machine.
namespace svg
{
namespace detail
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

inline void putHex(std::ostream& out, const Rgba8& c)
{
    static constexpr char kDigits[] = "0123456789abcdef";
    out.put('#');
    for (const unsigned v : {c.r, c.g, c.b})
    {
        out.put(kDigits[v >> 4]);
        out.put(kDigits[v & 15]);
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

inline void putShape(std::ostream& out, const Shape& s)
{
    if (s.path.anchors.size() < 2)
        return; // a lone point draws nothing
    const ShapeStyle& st = s.style;
    out << "  <path d=\"";
    putPathData(out, s.path);
    out << "\" fill=\"";
    if (st.fill)
    {
        putHex(out, *st.fill);
        out << "\" fill-opacity=\"";
        putNumber(out, static_cast<float>(st.fill->a) / 255.0f * st.opacity);
    }
    else
        out << "none";
    out << "\" stroke=\"";
    if (st.stroke)
    {
        putHex(out, *st.stroke);
        out << "\" stroke-opacity=\"";
        putNumber(out, static_cast<float>(st.stroke->a) / 255.0f * st.opacity);
        out << "\" stroke-width=\"";
        putNumber(out, st.strokeWidth);
        out << "\" stroke-linecap=\"" << capName(st.cap) << "\" stroke-linejoin=\"" << joinName(st.join);
    }
    else
        out << "none";
    out << "\"/>\n";
}

inline void writeSvg(std::ostream& out, int width, int height, const std::vector<Shape>& shapes)
{
    out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << width << "\" height=\"" << height
        << "\" viewBox=\"0 0 " << width << ' ' << height << "\">\n";
    for (const Shape& s : shapes)
        putShape(out, s);
    out << "</svg>\n";
}
} // namespace detail

inline void write(std::ostream& out, const DrawingSnapshot& snap)
{
    detail::writeSvg(out, snap.page.width, snap.page.height, snap.page.shapes);
}
inline void write(std::ostream& out, const Drawing& d) { detail::writeSvg(out, d.width(), d.height(), d.shapes()); }

inline std::string toString(const Drawing& d)
{
    std::ostringstream out;
    write(out, d);
    return out.str();
}

// Writes the SVG atomically (temporary file, then rename). False on failure.
inline bool save(const DrawingSnapshot& snap, const std::string& path)
{
    return litevector::detail::saveAtomically(path, [&](std::ostream& out) { write(out, snap); });
}
} // namespace svg
