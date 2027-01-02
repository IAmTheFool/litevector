#pragma once
#include <algorithm>
#include <cstddef>
#include <ostream>
#include <sstream>
#include <string>
#include "core/document/clip.hpp"
#include "core/document/drawing.hpp"
#include "core/document/shape_transform.hpp"
#include "io/litevector_read.hpp"
#include "io/text_numbers.hpp"

// SVG export: the page as the viewBox, each shape as one <path>, in drawing order.
// Colors are written as #rrggbb with separate fill-opacity and stroke-opacity (the
// shape's opacity times each color's alpha), which is how the canvas paints them.
// Shapes outside the page are written too; the viewBox crops them. Groups are not
// written, except as the <g> of a clipping mask, a see-through or a blended group. Numbers go through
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

// Whether any path of the shape has two anchors; a shape without one is left out,
// as the canvas draws nothing for it.
inline bool hasLine(const Shape& s)
{
    const DrawnPaths drawn = drawnPaths(s);
    const std::vector<Path>& paths = drawn.get();
    return std::any_of(paths.begin(), paths.end(), [](const Path& p) { return p.anchors.size() >= 2; });
}

// The path data of every path of the shape, one after the other.
inline void putShapeData(std::ostream& out, const Shape& s)
{
    bool first = true;
    for (const Path& path : drawnPaths(s))
    {
        if (path.anchors.empty())
            continue;
        if (!first)
            out.put(' ');
        putPathData(out, path);
        first = false;
    }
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

// The gradient as a <defs> entry called `id`, in document units.
inline void putGradient(std::ostream& out, const Gradient& g, const std::string& id, float opacity)
{
    const bool radial = g.kind == GradientKind::Radial;
    const char* tag = radial ? "radialGradient" : "linearGradient";
    out << "  <defs><" << tag << " id=\"" << id << "\" gradientUnits=\"userSpaceOnUse\"";
    auto attribute = [&out](const char* name, double v)
    {
        out << ' ' << name << "=\"";
        putNumber(out, v);
        out.put('"');
    };
    if (radial)
    {
        attribute("cx", g.start.x);
        attribute("cy", g.start.y);
        attribute("r", distance(g.start, g.end));
    }
    else
    {
        attribute("x1", g.start.x);
        attribute("y1", g.start.y);
        attribute("x2", g.end.x);
        attribute("y2", g.end.y);
    }
    out << '>';
    for (const GradientStop& s : g.stops)
    {
        out << "<stop offset=\"";
        putNumber(out, s.offset);
        out << "\" stop-color=\"";
        putHex(out, s.color);
        out << "\" stop-opacity=\"";
        putNumber(out, static_cast<float>(s.color.a) / 255.0f * opacity);
        out << "\"/>";
    }
    out << "</" << tag << "></defs>\n";
}

// `fill="..."` or `stroke="..."` with its opacity; the value is left open for the
// caller to close. A gradient has its opacity in its stops.
inline void putPaintAttribute(std::ostream& out, const char* name, const std::optional<Paint>& paint,
                              const std::string& gradientId, float opacity)
{
    out << name << "=\"";
    if (!paint)
        out << "none";
    else if (const Rgba8* c = paint->solid())
    {
        putHex(out, *c);
        out << "\" " << name << "-opacity=\"";
        putNumber(out, static_cast<float>(c->a) / 255.0f * opacity);
    }
    else
        out << "url(#" << gradientId << ')';
}

inline void putShape(std::ostream& out, const Shape& shape, std::size_t index)
{
    if (!hasLine(shape))
        return; // a lone point draws nothing
    Shape s = shape;
    fitGradients(s);
    const ShapeStyle& st = s.style;
    const std::string fillId = "fill" + std::to_string(index), strokeId = "stroke" + std::to_string(index);
    if (st.fill && st.fill->gradient())
        putGradient(out, *st.fill->gradient(), fillId, st.opacity);
    if (st.stroke && st.stroke->gradient())
        putGradient(out, *st.stroke->gradient(), strokeId, st.opacity);
    out << "  <path d=\"";
    putShapeData(out, s);
    out << "\"" << (drawnFillRule(s) == ShapeFillRule::EvenOdd ? " fill-rule=\"evenodd\"" : "") << ' ';
    putPaintAttribute(out, "fill", st.fill, fillId, st.opacity);
    out << "\" ";
    putPaintAttribute(out, "stroke", st.stroke, strokeId, st.opacity);
    if (st.stroke)
    {
        out << "\" stroke-width=\"";
        putNumber(out, st.strokeWidth);
        out << "\" stroke-linecap=\"" << capName(st.cap) << "\" stroke-linejoin=\"" << joinName(st.join);
        if (st.miterLimit != kDefaultMiterLimit)
        {
            out << "\" stroke-miterlimit=\"";
            putNumber(out, st.miterLimit);
        }
        if (st.dash > 0.0f)
        {
            out << "\" stroke-dasharray=\"";
            putNumber(out, st.dash);
            out.put(' ');
            putNumber(out, dashGapOf(st));
        }
    }
    if (st.blend != BlendMode::Normal)
        out << "\" style=\"mix-blend-mode:" << blendInfo(st.blend).css;
    out << "\"/>\n";
}

// Opens the group of a layer step: its opacity and blend mode. One with neither
// is there to keep what is in it from blending with what is outside.
inline void putLayerStart(std::ostream& out, const PaintStep& step)
{
    out << "  <g";
    if (step.opacity < 1.0f)
    {
        out << " opacity=\"";
        putNumber(out, step.opacity);
        out << '"';
    }
    if (step.blend != BlendMode::Normal)
        out << " style=\"mix-blend-mode:" << blendInfo(step.blend).css << '"';
    else if (step.opacity >= 1.0f)
        out << " style=\"isolation:isolate\"";
    out << ">\n";
}

// Opens a group that only shows what is inside the mask; "</g>" closes it.
inline void putClipStart(std::ostream& out, const Shape& mask, std::size_t index)
{
    const std::string id = "clip" + std::to_string(index);
    out << "  <defs><clipPath id=\"" << id << "\"><path d=\"";
    putShapeData(out, mask);
    out << '"' << (mask.fillRule == ShapeFillRule::EvenOdd ? " clip-rule=\"evenodd\"" : "") << "/></clipPath></defs>\n";
    out << "  <g clip-path=\"url(#" << id << ")\">\n";
}

// One artboard: its rectangle is the viewBox; art outside it is in the file
// but not shown.
inline void writeSvg(std::ostream& out, const Document& doc, std::size_t artboard)
{
    const Artboard& page = doc.artboards[artboardIndex(doc, artboard)];
    const int width = page.width, height = page.height;
    out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << width << "\" height=\"" << height
        << "\" viewBox=\"" << page.x << ' ' << page.y << ' ' << width << ' ' << height << "\">\n";
    std::size_t index = 0;
    for (const PaintStep& step : paintSteps(doc, PaintTarget::Export))
        if (step.kind == PaintStep::Kind::ClipBegin)
            putClipStart(out, *step.shape, index++);
        else if (step.kind == PaintStep::Kind::LayerBegin)
            putLayerStart(out, step);
        else if (step.kind == PaintStep::Kind::ClipEnd || step.kind == PaintStep::Kind::LayerEnd)
            out << "  </g>\n";
        else
            putShape(out, *step.shape, index++);
    out << "</svg>\n";
}
} // namespace detail

inline void write(std::ostream& out, const DrawingSnapshot& snap, std::size_t artboard = 0)
{
    detail::writeSvg(out, snap.document, artboard);
}
inline void write(std::ostream& out, const Drawing& d, std::size_t artboard = 0)
{
    detail::writeSvg(out, d.document(), artboard);
}

inline std::string toString(const Drawing& d)
{
    std::ostringstream out;
    write(out, d);
    return out.str();
}

// Writes the SVG atomically (temporary file, then rename). False on failure.
inline bool save(const DrawingSnapshot& snap, const std::string& path, std::size_t artboard = 0)
{
    return litevector::detail::saveAtomically(path, [&](std::ostream& out) { write(out, snap, artboard); });
}
} // namespace svg
