#pragma once
// A fill or stroke value as a LiteVector paint. SVG gradients are placed in the
// shape's own coordinates or in fractions of its box; ours are in document
// units, so both are mapped there. Radial gradients stay circles (no focal
// point, no ellipse), and only "pad" spreading exists.

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>
#include "core/document/paint.hpp"
#include "core/geometry/bounds.hpp"
#include "io/svg_import/context.hpp"

namespace svgimport
{
namespace detail
{
inline Rgba8 faded(Rgba8 c, double alpha)
{
    c.a = toByte(static_cast<double>(c.a) * alpha);
    return c;
}

// Same scale in both directions and no shear.
inline bool isSimilarity(const Affine& m)
{
    const double x = m.a * m.a + m.b * m.b, y = m.c * m.c + m.d * m.d;
    const double tol = 1e-6 * std::max(x, y);
    return std::fabs(x - y) <= tol && std::fabs(m.a * m.c + m.b * m.d) <= tol;
}

// The gradient and what it refers to by href, nearest first.
inline std::vector<const XmlNode*> gradientChain(const Context& ctx, const XmlNode& first)
{
    std::vector<const XmlNode*> chain{&first};
    while (chain.size() < 16)
    {
        std::string_view href = chain.back()->attr("href");
        if (href.empty())
            href = chain.back()->attr("xlink:href");
        const XmlNode* next = href.starts_with('#') ? ctx.byId(href.substr(1)) : nullptr;
        if (!next || std::find(chain.begin(), chain.end(), next) != chain.end())
            break;
        chain.push_back(next);
    }
    return chain;
}

inline std::vector<GradientStop> gradientStops(Context& ctx, const std::vector<const XmlNode*>& chain,
                                               const Decls& element, double alpha)
{
    std::vector<GradientStop> stops;
    for (const XmlNode* g : chain)
    {
        float last = 0.0f;
        for (const XmlNode& child : g->children)
        {
            if (child.name != "stop")
                continue;
            const Decls d = ctx.sheet.resolve(child);
            std::string_view value = prop(d, "stop-color", "black");
            if (value == "currentColor" || value == "inherit")
                value = prop(element, "color", "black");
            const Rgba8 color = parseColor(value).value_or(Rgba8{0, 0, 0, 255});
            const auto at = length(prop(d, "offset", "0"), 1.0);
            last = std::max(last, static_cast<float>(std::clamp(at.value_or(0.0), 0.0, 1.0)));
            stops.push_back({last, faded(color, opacityOf(prop(d, "stop-opacity", "1")) * alpha)});
        }
        if (!stops.empty())
            break; // stops are inherited as a whole
    }
    if (stops.size() > kMaxStops)
    {
        ctx.report.add("gradient with too many stops");
        stops.erase(stops.begin() + static_cast<std::ptrdiff_t>(kMaxStops - 1), stops.end() - 1);
    }
    return stops;
}

inline std::optional<Paint> gradientPaint(Context& ctx, const XmlNode& node, const Decls& element,
                                          const Bounds& box, const Affine& ctm, double alpha)
{
    const std::vector<const XmlNode*> chain = gradientChain(ctx, node);
    const auto attr = [&](std::string_view name)
    {
        for (const XmlNode* n : chain)
            if (const std::string_view v = n->attr(name); !v.empty())
                return v;
        return std::string_view{};
    };
    Gradient g;
    g.stops = gradientStops(ctx, chain, element, alpha);
    if (g.stops.empty())
        return std::nullopt;
    const Paint flat{g.stops.back().color};
    if (g.stops.size() < kMinStops)
        return flat;

    const bool radial = node.name == "radialGradient";
    const bool inBox = attr("gradientUnits") != "userSpaceOnUse";
    const auto value = [&](std::string_view name, std::string_view otherwise, double whole)
    {
        std::string_view v = attr(name);
        if (v.empty())
            v = otherwise;
        return length(v, inBox ? 1.0 : whole).value_or(0.0);
    };
    Affine m = ctm;
    if (inBox)
    {
        if (box.width() < 1e-9 || box.height() < 1e-9)
            return flat;
        m = m.after(Affine{box.width(), 0, 0, box.height(), box.x0, box.y0});
    }
    if (const std::string_view t = attr("gradientTransform"); !t.empty())
        m = m.after(parseTransform(t).value_or(Affine{}));
    if (const std::string_view spread = attr("spreadMethod"); !spread.empty() && spread != "pad")
        ctx.report.add("gradient spread method");
    const double det = std::fabs(m.a * m.d - m.b * m.c);
    if (det < 1e-18)
        return flat;

    if (!radial)
    {
        g.start = {value("x1", "0%", ctx.width), value("y1", "0%", ctx.height)};
        g.end = {value("x2", "100%", ctx.width), value("y2", "0%", ctx.height)};
        if (!g.placed())
            return flat;
        transformGradient(g, m);
    }
    else
    {
        g.kind = GradientKind::Radial;
        const Point c{value("cx", "50%", ctx.width), value("cy", "50%", ctx.height)};
        const double r = value("r", "50%", ctx.diagonal());
        if (!(r > 0))
            return flat;
        const bool focal = (!attr("fx").empty() && std::fabs(value("fx", "0", ctx.width) - c.x) > 1e-6) ||
                           (!attr("fy").empty() && std::fabs(value("fy", "0", ctx.height) - c.y) > 1e-6);
        if (focal)
            ctx.report.add("off-center radial gradient");
        g.start = m.apply(c);
        if (isSimilarity(m))
            g.end = m.apply({c.x + r, c.y});
        else
        {
            ctx.report.add("elliptical radial gradient");
            g.end = {g.start.x + r * std::sqrt(det), g.start.y};
        }
    }
    if (!std::isfinite(g.start.x + g.start.y + g.end.x + g.end.y))
        return flat;
    return Paint{std::move(g)};
}
} // namespace detail

// `property` is "fill" or "stroke". `box` is the shape's box before `ctm`.
inline std::optional<Paint> makePaint(Context& ctx, const Decls& style, std::string_view property,
                                      std::string_view otherwise, const Bounds& box, const Affine& ctm)
{
    std::string_view value = prop(style, property, otherwise);
    const double alpha = opacityOf(prop(style, std::string(property) + "-opacity", "1"));
    if (value.starts_with("url("))
    {
        const XmlNode* target = ctx.byId(urlTarget(value));
        if (target && (target->name == "linearGradient" || target->name == "radialGradient"))
            return detail::gradientPaint(ctx, *target, style, box, ctm, alpha);
        ctx.report.add(target && target->name == "pattern" ? "pattern fill" : "missing paint reference");
        value = trimmed(value.substr(std::min(value.find(')') + 1, value.size()))); // the fallback
    }
    if (value.empty() || value == "none")
        return std::nullopt;
    if (value == "currentColor")
        value = prop(style, "color", "black");
    const auto color = parseColor(value);
    return color ? std::optional<Paint>(Paint{detail::faded(*color, alpha)}) : std::nullopt;
}
} // namespace svgimport
