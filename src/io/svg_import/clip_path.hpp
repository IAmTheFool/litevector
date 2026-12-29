#pragma once
// An SVG clipPath as a LiteVector clipping mask: one shape, holding the paths
// of everything in the clipPath.

#include <optional>
#include <string_view>
#include "io/svg_import/shape_element.hpp"

namespace svgimport
{
// `ctm` is that of the clipped element, `box` its box in its own coordinates.
// A mask with no paths clips everything away.
inline Shape makeMask(Context& ctx, const XmlNode& clip, const Decls& element, const Affine& ctm, const Bounds& box)
{
    Affine m = ctm;
    if (clip.attr("clipPathUnits") == "objectBoundingBox")
        m = m.after(Affine{box.width(), 0, 0, box.height(), box.x0, box.y0});
    m = m.after(parseTransform(clip.attr("transform")).value_or(Affine{}));
    const Decls own = ctx.sheet.resolve(clip);
    if (!urlTarget(prop(own, "clip-path")).empty())
        ctx.report.add("nested clip path");
    const Decls inherited = inherit(element, own, ctx.report);

    Shape mask;
    mask.clipping = true;
    mask.style.fill.reset();
    mask.style.stroke.reset();
    int pieces = 0;
    for (const XmlNode& child : clip.children)
    {
        const XmlNode* shape = &child;
        Decls d = ctx.sheet.resolve(child);
        Affine at = m.after(parseTransform(prop(d, "transform")).value_or(Affine{}));
        if (child.name == "use")
        {
            std::string_view href = child.attr("href");
            if (href.empty())
                href = child.attr("xlink:href");
            shape = href.starts_with('#') ? ctx.byId(href.substr(1)) : nullptr;
            if (!shape)
                continue;
            at = at.after(Affine::translation({length(child.attr("x"), ctx.width).value_or(0.0),
                                               length(child.attr("y"), ctx.height).value_or(0.0)}));
            d = ctx.sheet.resolve(*shape);
            at = at.after(parseTransform(prop(d, "transform")).value_or(Affine{}));
        }
        if (!isShapeElement(shape->name))
        {
            if (shape->name == "text")
                ctx.report.add("text");
            continue;
        }
        if (prop(d, "display") == "none")
            continue;
        const std::vector<Path> paths = transformed(elementPaths(ctx, *shape, d), at);
        if (paths.empty() || !inRange(paths))
            continue;
        if (prop(inherit(inherited, d, ctx.report), "clip-rule") == "evenodd")
            mask.fillRule = ShapeFillRule::EvenOdd;
        mask.subpaths.insert(mask.subpaths.end(), paths.begin(), paths.end());
        ++pieces;
    }
    if (pieces > 1)
        ctx.report.add("clip path of several shapes"); // joined; overlaps may differ
    return mask;
}
} // namespace svgimport
