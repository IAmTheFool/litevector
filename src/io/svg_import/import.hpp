#pragma once
// SVG import: an SVG file as a LiteVector document, plus a report of what was
// left out or approximated. liteui has an SVG reader of its own, but it flattens
// the tree and drops gradients, and io/ may not include liteui; hence this one.

#include <algorithm>
#include <iterator>
#include <cmath>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "core/document/drawing_types.hpp"
#include "io/litevector_read.hpp"
#include "io/svg_import/walk.hpp"

namespace svgimport
{
struct Imported
{
    litevector::Loaded document;
    Report report;
};

inline constexpr std::size_t kMaxFileBytes = std::size_t{64} * 1024 * 1024;

namespace detail
{
inline bool isLayerElement(const XmlNode& n) { return n.name == "g" && n.attr("inkscape:groupmode") == "layer"; }

// Inkscape's layers become layers; anything outside them gets a layer of its own
// in the same place. A file without them is one layer.
inline Nodes layers(Context& ctx, const XmlNode& root, const Decls& style, const Affine& ctm)
{
    Nodes out;
    bool loose = false; // the last layer takes elements that are in no layer
    for (const XmlNode& child : root.children)
    {
        if (!isLayerElement(child))
        {
            Nodes made = convert(ctx, child, style, ctm, 2);
            if (made.empty())
                continue;
            if (!loose)
                out.push_back(Subtree{0, NodeInfo{"Layer " + std::to_string(out.size() + 1)}, Layer{}, {}});
            loose = true;
            std::move(made.begin(), made.end(), std::back_inserter(out.back().children));
            continue;
        }
        loose = false;
        const Decls own = ctx.sheet.resolve(child);
        const Decls inherited = inherit(style, own, ctx.report);
        const Affine at = ctm.after(parseTransform(prop(own, "transform")).value_or(Affine{}));
        Effects e = effectsOf(ctx, own);
        const bool effect = e.opacity < 1.0f || e.blend != BlendMode::Normal || e.clip;
        Nodes children;
        convertChildren(ctx, child, inherited, at, effect ? 3 : 2, children);
        NodeInfo info{nameOf(child), e.visible, child.attr("sodipodi:insensitive") == "true"};
        if (effect) // a layer has no opacity of its own: a group inside it has
        {
            e.visible = true;
            children = makeGroup(ctx, std::move(children), e, {}, inherited, at);
        }
        out.push_back(Subtree{0, std::move(info), Layer{}, std::move(children)});
    }
    return out;
}
} // namespace detail

// Nothing when the text is not a whole, well-formed SVG document, or is too big.
inline std::optional<Imported> parse(std::string_view text)
{
    const std::optional<XmlNode> root = XmlReader(text).read();
    if (!root || root->name != "svg")
        return std::nullopt;
    Context ctx;
    ctx.collectIds(*root);
    ctx.collectStyles(*root);

    const std::vector<double> box = numberList(root->attr("viewBox"));
    const bool boxed = box.size() == 4 && box[2] > 0 && box[3] > 0;
    // A percentage says nothing about the size of a file on its own.
    const auto side = [&](std::string_view name) -> std::optional<double>
    {
        const std::string_view v = root->attr(name);
        const auto n = v.find('%') == std::string_view::npos ? length(v) : std::nullopt;
        return n && *n > 0 ? n : std::nullopt;
    };
    std::optional<double> width = side("width"), height = side("height");
    if (boxed)
    {
        if (!width)
            width = height ? *height * box[2] / box[3] : box[2];
        if (!height)
            height = *width * box[3] / box[2];
    }
    ctx.width = boxed ? box[2] : width.value_or(ctx.width);
    ctx.height = boxed ? box[3] : height.value_or(ctx.height);
    Affine ctm = boxed ? viewBoxTransform(box, *width, *height, root->attr("preserveAspectRatio")) : Affine{};
    const double largest = std::max(width.value_or(0.0), height.value_or(0.0));
    if (largest > kMaxPageSize)
    {
        const double k = kMaxPageSize / largest;
        ctm = Affine::scaling({}, k, k).after(ctm);
        width = width.value_or(0.0) * k;
        height = height.value_or(0.0) * k;
        ctx.report.add("page shrunk to fit");
    }

    const Decls style = inherit({}, ctx.sheet.resolve(*root), ctx.report);
    Imported out;
    out.document.layers = detail::layers(ctx, *root, style, ctm);
    if (ctx.tooBig)
        return std::nullopt;

    if (!width || !height) // no size given: the page reaches to the artwork
    {
        std::vector<Path> all;
        for (const Subtree& layer : out.document.layers)
            shapeBounds(layer, all);
        const auto b = pathsBounds(all);
        width = width.value_or(b && b->x1 >= 1 ? b->x1 : kPageW);
        height = height.value_or(b && b->y1 >= 1 ? b->y1 : kPageH);
    }
    const auto whole = [](double v)
    { return static_cast<int>(std::clamp(std::ceil(v - 1e-6), double{kMinPageSize}, double{kMaxPageSize})); };
    out.document.artboards.push_back(Artboard{"Artboard 1", 0, 0, whole(*width), whole(*height)});
    if (out.document.layers.empty())
        out.document.layers.push_back(Subtree{0, NodeInfo{"Layer 1"}, Layer{}, {}});
    out.report = std::move(ctx.report);
    return out;
}

inline std::optional<Imported> loadFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return std::nullopt;
    std::string text;
    char buffer[1 << 16];
    while (in.read(buffer, sizeof buffer) || in.gcount() > 0)
    {
        text.append(buffer, static_cast<std::size_t>(in.gcount()));
        if (text.size() > kMaxFileBytes)
            return std::nullopt;
    }
    return parse(text);
}
} // namespace svgimport
