#pragma once
// One SVG shape element as a LiteVector shape. Transforms are baked into the
// points; a stroke is scaled by the transform's average scale.

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>
#include <vector>
#include "core/document/path_geometry.hpp"
#include "core/document/shape.hpp"
#include "io/svg_import/paint.hpp"
#include "io/svg_import/basic_shapes.hpp"

namespace svgimport
{
inline bool isShapeElement(std::string_view name)
{
    return name == "path" || name == "rect" || name == "circle" || name == "ellipse" || name == "line" ||
           name == "polyline" || name == "polygon";
}

// The element's paths in its own coordinates.
inline std::vector<Path> elementPaths(Context& ctx, const XmlNode& node, const Decls& d)
{
    // Geometry may be given by CSS too, so it is read from the resolved values.
    const auto x = [&](std::string_view k) { return length(prop(d, k, "0"), ctx.width).value_or(0.0); };
    const auto y = [&](std::string_view k) { return length(prop(d, k, "0"), ctx.height).value_or(0.0); };
    if (node.name == "path")
    {
        bool complete = true;
        std::vector<Path> paths = parsePathData(node.attr("d"), complete);
        if (!complete)
            ctx.report.add("damaged path data");
        return paths;
    }
    if (node.name == "rect")
    {
        const auto rx = length(prop(d, "rx"), ctx.width), ry = length(prop(d, "ry"), ctx.height);
        return rectPath(x("x"), y("y"), x("width"), y("height"), rx ? *rx : ry.value_or(0.0),
                        ry ? *ry : rx.value_or(0.0));
    }
    if (node.name == "circle")
    {
        const double r = length(prop(d, "r", "0"), ctx.diagonal()).value_or(0.0);
        return ellipsePath({x("cx"), y("cy")}, r, r);
    }
    if (node.name == "ellipse")
        return ellipsePath({x("cx"), y("cy")}, x("rx"), y("ry"));
    if (node.name == "line")
        return polyPath({x("x1"), y("y1"), x("x2"), y("y2")}, false);
    return polyPath(numberList(node.attr("points")), node.name == "polygon");
}

inline bool inRange(const std::vector<Path>& paths)
{
    const auto ok = [](Point p) { return std::fabs(p.x) <= 1e9 && std::fabs(p.y) <= 1e9; }; // false for NaN
    return std::all_of(paths.begin(), paths.end(),
                       [&](const Path& path)
                       {
                           return std::all_of(path.anchors.begin(), path.anchors.end(), [&](const Anchor& a)
                                              { return ok(a.pos) && ok(a.in) && ok(a.out); });
                       });
}

namespace detail
{
inline void strokeStyle(Context& ctx, const Decls& d, const Affine& ctm, ShapeStyle& st)
{
    const bool fixed = prop(d, "vector-effect") == "non-scaling-stroke";
    const double scale = fixed ? 1.0 : std::sqrt(std::fabs(ctm.a * ctm.d - ctm.b * ctm.c));
    const double width = length(prop(d, "stroke-width", "1"), ctx.diagonal()).value_or(1.0) * scale;
    if (!(width > 0))
    {
        st.stroke.reset();
        return;
    }
    if (!fixed && !isSimilarity(ctm))
        ctx.report.add("unevenly scaled stroke");
    st.strokeWidth = static_cast<float>(std::min(width, 1e6));
    const std::string_view cap = prop(d, "stroke-linecap"), join = prop(d, "stroke-linejoin");
    st.cap = cap == "round" ? StrokeCap::Round : (cap == "square" ? StrokeCap::Square : StrokeCap::Butt);
    st.join = join == "round" ? StrokeJoin::Round : (join == "bevel" ? StrokeJoin::Bevel : StrokeJoin::Miter);
    const double miter = length(prop(d, "stroke-miterlimit", "4")).value_or(4.0);
    st.miterLimit = std::clamp(static_cast<float>(miter), kMinMiterLimit, kMaxMiterLimit);

    std::vector<double> dashes = numberList(prop(d, "stroke-dasharray"));
    const bool any = std::any_of(dashes.begin(), dashes.end(), [](double v) { return v > 0; });
    if (!any || std::any_of(dashes.begin(), dashes.end(), [](double v) { return v < 0; }))
        return; // solid
    if (dashes.size() % 2 != 0)
        dashes.insert(dashes.end(), dashes.begin(), dashes.end()); // as SVG repeats an odd list
    for (std::size_t i = 2; i < dashes.size(); ++i)
        if (dashes[i] != dashes[i % 2])
        {
            ctx.report.add("dash pattern"); // only one dash and gap exist
            break;
        }
    if (dashes[1] <= 0)
        return; // no gaps: solid
    // A dash of 0 means solid here, so SVG's dots (0 long) get a very short one.
    st.dash = static_cast<float>(std::clamp(dashes[0] * scale, 0.01, 1e6));
    st.gap = static_cast<float>(std::min(dashes[1] * scale, 1e6));
    if (length(prop(d, "stroke-dashoffset", "0")).value_or(0.0) != 0.0)
        ctx.report.add("dash offset");
}
} // namespace detail

// Nothing when the element draws nothing (no size, scaled away, out of range).
inline std::optional<Shape> makeShape(Context& ctx, const XmlNode& node, const Decls& d, const Affine& ctm)
{
    const std::vector<Path> local = elementPaths(ctx, node, d);
    const auto box = pathsBounds(local);
    if (!box || std::fabs(ctm.a * ctm.d - ctm.b * ctm.c) < 1e-18)
        return std::nullopt;
    Shape s;
    s.subpaths = transformed(local, ctm);
    if (!inRange(s.subpaths))
    {
        ctx.report.add("shape too far away");
        return std::nullopt;
    }
    for (const Path& p : s.subpaths)
        ctx.anchors += p.anchors.size();
    ctx.tooBig = ctx.tooBig || ctx.anchors > kMaxAnchors;
    s.fillRule = prop(d, "fill-rule") == "evenodd" ? ShapeFillRule::EvenOdd : ShapeFillRule::NonZero;
    s.style.fill = makePaint(ctx, d, "fill", "black", *box, ctm); // SVG's defaults
    s.style.stroke = makePaint(ctx, d, "stroke", "none", *box, ctm);
    s.style.strokeWidth = 1.0f;
    if (s.style.stroke)
        detail::strokeStyle(ctx, d, ctm, s.style);
    return s;
}
} // namespace svgimport
