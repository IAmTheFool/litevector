#pragma once
// The walk over the element tree. Each element becomes nothing, one node, or
// (past the depth limit) the nodes it would have held.

#include <algorithm>
#include <iterator>
#include <optional>
#include <string>
#include <vector>
#include "core/document/node.hpp"
#include "io/svg_import/clip_path.hpp"

namespace svgimport
{
using Nodes = std::vector<Subtree>;

// `depth` is the depth the new node would have; a layer has 1.
Nodes convert(Context& ctx, const XmlNode& node, const Decls& parent, const Affine& ctm, int depth, bool used = false);

// The label an editor gave the element, else its id; cut to a valid name.
inline std::string nameOf(const XmlNode& node)
{
    std::string_view name = node.attr("inkscape:label");
    if (name.empty())
        name = node.attr("data-name");
    if (name.empty())
        name = node.attr("id");
    std::string out;
    for (const char c : name)
        if (static_cast<unsigned char>(c) >= 0x20 && c != 0x7f)
            out += c;
    if (out.size() > kMaxNameBytes)
    {
        std::size_t cut = kMaxNameBytes;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80)
            --cut; // not inside a UTF-8 character
        out.resize(cut);
    }
    return out;
}

// How an element (not inherited) is shown.
struct Effects
{
    float opacity = 1.0f;
    BlendMode blend = BlendMode::Normal;
    bool visible = true;
    const XmlNode* clip = nullptr;
};

inline Effects effectsOf(Context& ctx, const Decls& d)
{
    Effects e;
    e.opacity = static_cast<float>(opacityOf(prop(d, "opacity", "1")));
    e.visible = prop(d, "display") != "none";
    const std::string_view blend = prop(d, "mix-blend-mode", "normal");
    bool known = blend == "normal";
    for (int i = 0; i < kBlendModeCount; ++i)
        if (blend == kBlendModes[i].css)
            e.blend = static_cast<BlendMode>(i), known = true;
    if (!known)
        ctx.report.add("blend mode");
    if (const std::string_view ref = urlTarget(prop(d, "clip-path")); !ref.empty())
    {
        const XmlNode* target = ctx.byId(ref);
        if (target && target->name == "clipPath")
            e.clip = target;
        else
            ctx.report.add("missing clip path");
    }
    for (const std::string_view key : {"filter", "mask", "marker", "marker-start", "marker-mid", "marker-end"})
        if (const std::string_view v = prop(d, key, "none"); v != "none")
            ctx.report.add(key.starts_with("marker") ? std::string("marker") : std::string(key));
    return e;
}

inline void convertChildren(Context& ctx, const XmlNode& node, const Decls& style, const Affine& ctm, int depth,
                            Nodes& out)
{
    for (const XmlNode& child : node.children)
    {
        Nodes made = convert(ctx, child, style, ctm, depth);
        std::move(made.begin(), made.end(), std::back_inserter(out));
    }
}

inline void shapeBounds(const Subtree& t, std::vector<Path>& out)
{
    if (const Shape* s = std::get_if<Shape>(&t.content))
        out.insert(out.end(), s->subpaths.begin(), s->subpaths.end());
    for (const Subtree& c : t.children)
        shapeBounds(c, out);
}

// Puts `children` in a group carrying the effects. An empty group is nothing.
inline Nodes makeGroup(Context& ctx, Nodes children, const Effects& e, std::string name, const Decls& style,
                       const Affine& ctm)
{
    if (children.empty())
        return {};
    Subtree group{0, NodeInfo{std::move(name), e.visible, false}, Group{e.opacity, e.blend}, std::move(children)};
    if (e.clip)
    {
        std::vector<Path> paths;
        shapeBounds(group, paths);
        if (const auto back = ctm.inverse())
            paths = transformed(paths, *back);
        Shape mask = makeMask(ctx, *e.clip, style, ctm, pathsBounds(paths).value_or(Bounds{}));
        if (mask.subpaths.empty())
            return {};
        group.children.push_back(Subtree{0, {}, std::move(mask), {}}); // on top
    }
    Nodes out;
    out.push_back(std::move(group));
    return out;
}

inline Nodes convertShape(Context& ctx, const XmlNode& node, const Decls& style, const Effects& e, const Affine& ctm,
                          int depth)
{
    std::optional<Shape> shape = makeShape(ctx, node, style, ctm);
    if (!shape)
        return {};
    shape->style.opacity = e.opacity;
    shape->style.blend = e.blend;
    const std::string_view visibility = prop(style, "visibility", "visible");
    const bool shown = e.visible && visibility != "hidden" && visibility != "collapse";

    std::optional<Shape> mask;
    if (e.clip)
    {
        const auto box = pathsBounds(elementPaths(ctx, node, style));
        mask = makeMask(ctx, *e.clip, style, ctm, box.value_or(Bounds{}));
        if (mask->subpaths.empty())
            return {};
        if (depth >= kMaxDepth)
            ctx.report.add("too deeply nested clip"), mask.reset();
    }
    Nodes out;
    out.push_back(Subtree{0, NodeInfo{nameOf(node), shown, false}, std::move(*shape), {}});
    if (!mask)
        return out;
    out.push_back(Subtree{0, {}, std::move(*mask), {}});
    Nodes wrapped;
    wrapped.push_back(Subtree{0, {}, Group{}, std::move(out)});
    return wrapped;
}

// <use>: a copy of what it points to, moved to x, y.
inline Nodes convertUse(Context& ctx, const XmlNode& node, const Decls& style, const Effects& e, const Affine& ctm,
                        int depth)
{
    std::string_view href = node.attr("href");
    if (href.empty())
        href = node.attr("xlink:href");
    const XmlNode* target = href.starts_with('#') ? ctx.byId(href.substr(1)) : nullptr;
    if (!target || ctx.useStack.size() >= 32 ||
        std::find(ctx.useStack.begin(), ctx.useStack.end(), target) != ctx.useStack.end())
    {
        ctx.report.add("unresolved <use>"); // elsewhere, missing or in a circle
        return {};
    }
    const Affine at = ctm.after(Affine::translation(
        {length(node.attr("x"), ctx.width).value_or(0.0), length(node.attr("y"), ctx.height).value_or(0.0)}));
    const bool plain = e.visible && e.opacity >= 1.0f && e.blend == BlendMode::Normal && !e.clip;
    ctx.useStack.push_back(target);
    ctx.useWidth = node.attr("width");
    ctx.useHeight = node.attr("height");
    Nodes made = convert(ctx, *target, style, at, plain ? depth : depth + 1, true);
    ctx.useStack.pop_back();
    return plain ? made : makeGroup(ctx, std::move(made), e, nameOf(node), style, ctm);
}

// The matrix that fits a viewBox into a width x height area (preserveAspectRatio).
inline Affine viewBoxTransform(const std::vector<double>& box, double width, double height, std::string_view aspect)
{
    if (box.size() != 4 || !(box[2] > 0) || !(box[3] > 0))
        return {};
    double sx = width / box[2], sy = height / box[3];
    if (aspect.find("none") == std::string_view::npos)
        sx = sy = aspect.find("slice") != std::string_view::npos ? std::max(sx, sy) : std::min(sx, sy);
    const auto part = [&](std::string_view min, std::string_view max)
    { return aspect.find(min) != std::string_view::npos ? 0.0 : (aspect.find(max) != std::string_view::npos ? 1.0 : 0.5); };
    const double dx = (width - box[2] * sx) * part("xMin", "xMax");
    const double dy = (height - box[3] * sy) * part("YMin", "YMax");
    return {sx, 0, 0, sy, dx - box[0] * sx, dy - box[1] * sy};
}

inline Nodes convert(Context& ctx, const XmlNode& node, const Decls& parent, const Affine& ctm, int depth, bool used)
{
    if (++ctx.visits > kMaxVisits)
        ctx.tooBig = true;
    if (ctx.tooBig)
        return {};
    const std::string& tag = node.name;
    // Definitions, descriptions and other programs' own data draw nothing.
    if (tag == "defs" || tag == "title" || tag == "desc" || tag == "metadata" || tag == "style" || tag == "clipPath" ||
        tag == "linearGradient" || tag == "radialGradient" || tag == "filter" || tag == "mask" || tag == "marker" ||
        tag == "pattern" || tag.find(':') != std::string::npos || (tag == "symbol" && !used))
        return {};
    const bool container = tag == "g" || tag == "a" || tag == "svg" || tag == "symbol" || tag == "switch";
    if (!container && tag != "use" && !isShapeElement(tag))
    {
        ctx.report.add(tag);
        return {};
    }
    const Decls own = ctx.sheet.resolve(node);
    const Decls style = inherit(parent, own, ctx.report);
    Affine at = ctm;
    if (const std::string_view t = prop(own, "transform"); !t.empty())
    {
        if (const auto m = parseTransform(t))
            at = ctm.after(*m);
        else
            ctx.report.add("unreadable transform");
    }
    // Effects are the element's alone: taken from its own declarations.
    const Effects e = effectsOf(ctx, own);
    if (isShapeElement(tag))
        return convertShape(ctx, node, computed(own, style), e, at, depth);
    if (tag == "use")
        return convertUse(ctx, node, style, e, at, depth);
    if (tag == "svg" || tag == "symbol")
    {
        const std::vector<double> box = numberList(node.attr("viewBox"));
        const auto size = [&](std::string_view fromUse, std::string_view key, double whole, std::size_t i)
        {
            const std::string_view v = used && !fromUse.empty() ? fromUse : node.attr(key);
            return length(v, whole).value_or(box.size() == 4 ? box[i] : whole);
        };
        const double w = size(ctx.useWidth, "width", ctx.width, 2);
        const double h = size(ctx.useHeight, "height", ctx.height, 3);
        ctx.useWidth = ctx.useHeight = {};
        at = at.after(Affine::translation({length(node.attr("x"), ctx.width).value_or(0.0),
                                           length(node.attr("y"), ctx.height).value_or(0.0)}))
                 .after(viewBoxTransform(box, w, h, node.attr("preserveAspectRatio")));
    }

    const bool grouped = depth < kMaxDepth;
    if (!grouped)
        ctx.report.add("too deeply nested group");
    const int inside = grouped ? depth + 1 : depth;
    Nodes children;
    if (tag == "switch") // the first child that needs no extension
    {
        for (const XmlNode& child : node.children)
            if (child.name != "foreignObject" && child.attr("requiredExtensions").empty())
            {
                children = convert(ctx, child, style, at, inside);
                break;
            }
    }
    else
        convertChildren(ctx, node, style, at, inside, children);
    return grouped ? makeGroup(ctx, std::move(children), e, nameOf(node), style, at) : children;
}
} // namespace svgimport
