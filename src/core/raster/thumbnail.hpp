#pragma once
// A small picture of one layer, group or shape, for its row in the Layers panel.

#include <algorithm>
#include <optional>
#include "core/document/object_bounds.hpp"
#include "core/raster/render.hpp"

namespace raster
{
// Beyond this many shapes a row gets no picture: drawing it would stall the panel.
inline constexpr std::size_t kMaxThumbnailShapes = 500;

// `side` x `side` opaque pixels: what is under `id`, fitted and centred on white.
// It shows even when the node itself is hidden, or is a template. Nothing when
// there is nothing to draw, or too much.
inline std::optional<Image> thumbnail(const Document& doc, NodeId id, int side)
{
    const Node* n = findNode(doc, id);
    if (!n || side < 1)
        return std::nullopt;
    const std::vector<const Shape*> shapes = shapesUnder(doc, id);
    if (shapes.empty() || shapes.size() > kMaxThumbnailShapes)
        return std::nullopt;
    std::optional<Bounds> box;
    for (const Shape* s : shapes)
        if (const auto b = shapeBounds(*s, true))
            box = box ? Bounds{std::min(box->x0, b->x0), std::min(box->y0, b->y0), std::max(box->x1, b->x1),
                               std::max(box->y1, b->y1)}
                      : *b;
    if (!box)
        return std::nullopt;

    // The subtree alone, in a document of its own, as a shown and ordinary node.
    Document one = makeDocument(1, 1);
    Subtree t = toSubtree(doc, id, false);
    t.info.visible = true;
    if (isLayer(t.content))
        t.content = Layer{};
    NodeId next = 3; // 1 and 2 are the root and its layer
    auto give = [&](auto&& self, Subtree& s) -> void
    {
        s.id = next++;
        for (Subtree& c : s.children)
            self(self, c);
    };
    give(give, t);
    attachSubtree(one, 2, 0, t);

    const double longest = std::max({box->width(), box->height(), 1e-6});
    const double scale = static_cast<double>(side) / longest;
    const Point origin{box->center().x - longest / 2, box->center().y - longest / 2};
    detail::Band band(side, 0, side);
    for (const Step& step : buildScene(one, scale, origin))
        band.run(step);
    Image image{side, side, {}};
    image.rgba.reserve(static_cast<std::size_t>(side) * static_cast<std::size_t>(side) * 4);
    for (const Pixel& p : band.pixels())
    {
        const float paper = 1.0f - p.a; // premultiplied over white
        for (float v : {p.r + paper, p.g + paper, p.b + paper, 1.0f})
            image.rgba.push_back(detail::byteOf(v));
    }
    return image;
}
} // namespace raster
