#pragma once
// PDF export: one page per artboard, everything as paths. The walk is
// paintSteps, the same as the canvas, the SVG export and the PNG rasterizer.
// The artwork is written once, as a form that every page places at its own
// artboard, so all numbers in it are document units. A unit is a CSS pixel
// (1/96 inch) and a PDF point 1/72 inch, hence the 0.75. Text is already
// outlines in the document, so no fonts are written. No page color is painted.

#include <algorithm>
#include <cstddef>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>
#include "core/document/clip.hpp"
#include "core/document/drawing.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/stroke_geometry.hpp"
#include "io/litevector_read.hpp"
#include "io/pdf/paint.hpp"

namespace pdf
{
inline constexpr double kPointsPerUnit = 0.75;

namespace detail
{
inline std::string point(Point p) { return num(p.x) + ' ' + num(p.y); }

// Adds every path that draws something (two anchors or more). False if none.
inline bool putPaths(Content& c, const std::vector<Path>& paths)
{
    bool any = false;
    for (const Path& path : paths)
    {
        if (path.anchors.size() < 2)
            continue;
        any = true;
        c.op(point(path.anchors[0].pos) + " m");
        for (std::size_t i = 0; i < path.segmentCount(); ++i)
        {
            const Cubic s = path.segment(i);
            c.op(s.isStraight() ? point(s.p3) + " l" : point(s.p1) + ' ' + point(s.p2) + ' ' + point(s.p3) + " c");
        }
        if (path.closed)
            c.op("h");
    }
    return any;
}

// Width, join and dashes of one part of a stroke, with the shape's cap and miter.
inline void putStrokeStyle(Content& c, const ShapeStyle& st, const StrokePart& part)
{
    const int cap = st.cap == StrokeCap::Round ? 1 : (st.cap == StrokeCap::Square ? 2 : 0);
    const int join = part.join == StrokeJoin::Round ? 1 : (part.join == StrokeJoin::Bevel ? 2 : 0);
    c.op(num(part.width) + " w " + std::to_string(cap) + " J " + std::to_string(join) + " j " + num(st.miterLimit) +
         " M");
    std::string dashes;
    for (const float v : part.dashes)
        dashes += (dashes.empty() ? "" : " ") + num(v);
    if (!dashes.empty())
        c.op('[' + dashes + "] " + num(part.dashOffset) + " d");
}

// Fill and stroke are painted one after the other, each with its own alpha, as
// on the canvas (PDF's "fill and stroke" operator composites them differently).
inline void putShape(Painter& painter, Content& out, const Shape& shape)
{
    const DrawnPaths held = drawnPaths(shape);
    const std::vector<Path>& drawn = held.get();
    if (std::none_of(drawn.begin(), drawn.end(), [](const Path& p) { return p.anchors.size() >= 2; }))
        return;
    Shape s = shape;
    fitGradients(s);
    const ShapeStyle& st = s.style;
    const bool blended = st.blend != BlendMode::Normal; // fill and stroke mix as one picture
    Content group;
    Content& c = blended ? group : out;
    const DrawnPaths geometry = drawnPaths(s);
    if (st.fill)
    {
        c.op("q");
        painter.set(c, *st.fill, st.opacity, false);
        putPaths(c, geometry.get());
        c.op(drawnFillRule(s) == ShapeFillRule::EvenOdd ? "f*" : "f");
        c.op("Q");
    }
    if (st.stroke && st.strokeWidth > 0.0f)
    {
        c.op("q");
        painter.set(c, *st.stroke, st.opacity, true);
        for (StrokePart& part : strokeParts(s))
        {
            joinStartDashes(part);
            putStrokeStyle(c, st, part);
            if (putPaths(c, part.paths.get()))
                c.op("S");
        }
        if (const std::vector<Path> heads = arrows::heads(s); !heads.empty())
        {
            painter.set(c, *st.stroke, st.opacity, false);
            if (putPaths(c, heads))
                c.op("f");
        }
        c.op("Q");
    }
    if (blended)
    {
        out.op("q");
        painter.state(out, std::string(" /BM /") + blendName(st.blend));
        Painter::draw(out, painter.form(group, "DeviceRGB"));
        out.op("Q");
    }
}

// The whole picture in document units, as the number of its form.
inline std::size_t putArtwork(Painter& painter, const Document& doc)
{
    std::vector<Content> stack(1); // the top is what is being painted into
    std::vector<PaintStep> layers; // the open ones
    for (const PaintStep& step : paintSteps(doc, PaintTarget::Print))
        switch (step.kind)
        {
        case PaintStep::Kind::Shape: putShape(painter, stack.back(), *step.shape); break;
        case PaintStep::Kind::ClipBegin:
        {
            Content& c = stack.back();
            c.op("q");
            const DrawnPaths mask = drawnPaths(*step.shape);
            if (!putPaths(c, mask.get()))
                c.op("0 0 0 0 re"); // an empty mask hides everything
            c.op(step.shape->fillRule == ShapeFillRule::EvenOdd ? "W* n" : "W n");
            break;
        }
        case PaintStep::Kind::ClipEnd: stack.back().op("Q"); break;
        case PaintStep::Kind::LayerBegin:
            layers.push_back(step);
            stack.emplace_back();
            break;
        case PaintStep::Kind::LayerEnd:
        {
            const std::size_t form = painter.form(stack.back(), "DeviceRGB");
            stack.pop_back();
            const PaintStep layer = layers.back();
            layers.pop_back();
            Content& c = stack.back();
            c.op("q");
            const std::string alpha = num(std::clamp(static_cast<double>(layer.opacity), 0.0, 1.0));
            painter.state(c, " /ca " + alpha + " /CA " + alpha + " /BM /" + blendName(layer.blend));
            Painter::draw(c, form);
            c.op("Q");
            break;
        }
        }
    return painter.form(stack.front(), "");
}

// The smallest box around all artboards: nothing outside it is ever shown.
inline std::string boxAround(const std::vector<Artboard>& boards)
{
    double x0 = boards.front().x, y0 = boards.front().y, x1 = x0, y1 = y0;
    for (const Artboard& a : boards)
    {
        x0 = std::min(x0, static_cast<double>(a.x));
        y0 = std::min(y0, static_cast<double>(a.y));
        x1 = std::max(x1, static_cast<double>(a.x) + a.width);
        y1 = std::max(y1, static_cast<double>(a.y) + a.height);
    }
    return '[' + num(x0) + ' ' + num(y0) + ' ' + num(x1) + ' ' + num(y1) + ']';
}
} // namespace detail

// Every artboard as a page, in their order, or only the one given.
inline void write(std::ostream& out, const Document& doc, std::optional<std::size_t> artboard = std::nullopt)
{
    Objects objects;
    const std::size_t catalog = objects.reserve(), tree = objects.reserve();
    Painter painter(objects, detail::boxAround(doc.artboards));
    const std::size_t art = detail::putArtwork(painter, doc);

    const std::size_t first = artboard ? artboardIndex(doc, *artboard) : 0;
    const std::size_t last = artboard ? first + 1 : doc.artboards.size();
    std::string kids;
    for (std::size_t i = first; i < last; ++i)
    {
        const Artboard& a = doc.artboards[i];
        Content page;
        // Flips y (PDF's grows upwards) and puts the artboard's corner at the top left.
        page.op(num(kPointsPerUnit) + " 0 0 " + num(-kPointsPerUnit) + ' ' + num(-kPointsPerUnit * a.x) + ' ' +
                num(kPointsPerUnit * (static_cast<double>(a.y) + a.height)) + " cm");
        Painter::draw(page, art);
        const std::size_t contents = objects.add(Objects::stream("", page.ops));
        const std::size_t id = objects.add(
            "<< /Type /Page /Parent " + ref(tree) + " /MediaBox [0 0 " + num(kPointsPerUnit * a.width) + ' ' +
            num(kPointsPerUnit * a.height) + "] /Group << /S /Transparency /CS /DeviceRGB >> /Resources " +
            page.resources() + " /Contents " + ref(contents) + " >>");
        kids += ref(id) + ' ';
    }
    objects.set(tree, "<< /Type /Pages /Count " + std::to_string(last - first) + " /Kids [" + kids + "] >>");
    objects.set(catalog, "<< /Type /Catalog /Pages " + ref(tree) + " >>");
    objects.write(out, catalog);
}

inline std::string toString(const Document& doc, std::optional<std::size_t> artboard = std::nullopt)
{
    std::ostringstream out;
    write(out, doc, artboard);
    return out.str();
}

// Writes the PDF atomically (temporary file, then rename). False on failure.
inline bool save(const DrawingSnapshot& snap, const std::string& path, std::optional<std::size_t> artboard = std::nullopt)
{
    return litevector::detail::saveAtomically(path, [&](std::ostream& out) { write(out, snap.document, artboard); });
}
} // namespace pdf
