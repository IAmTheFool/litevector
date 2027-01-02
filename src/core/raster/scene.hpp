#pragma once
// A document as a list of things to paint at one scale: the same steps, in the
// same order, as the canvas and the SVG export walk (paintSteps), with every
// shape already turned into pixel polygons and its paint.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/clip.hpp"
#include "core/document/shape_transform.hpp"
#include "core/document/stroke_geometry.hpp"
#include "core/raster/blend.hpp"
#include "core/raster/stroker.hpp"

namespace raster
{
inline constexpr double kMaxDashCount = 1e6;

// What color a pixel of an area gets.
class Source
{
public:
    Source() = default;
    Source(const Paint& paint, float opacity, double scale)
    {
        if (const Rgba8* c = paint.solid())
        {
            solid_ = premultiplied(*c, opacity);
            return;
        }
        const Gradient& g = *paint.gradient();
        radial_ = g.kind == GradientKind::Radial;
        start_ = g.start * scale;
        span_ = g.end * scale - start_;
        const double len2 = dot(span_, span_);
        inverse_ = len2 > 0 ? 1.0 / (radial_ ? std::sqrt(len2) : len2) : 0.0;
        table_.reserve(kSteps);
        for (int i = 0; i < kSteps; ++i)
            table_.push_back(premultiplied(colorAt(g, static_cast<float>(i) / (kSteps - 1)), opacity));
    }

    Pixel at(int x, int y) const
    {
        if (table_.empty())
            return solid_;
        const Point p = Point{x + 0.5, y + 0.5} - start_;
        const double t = radial_ ? length(p) * inverse_ : dot(p, span_) * inverse_;
        const auto i = std::lround(std::clamp(t, 0.0, 1.0) * (kSteps - 1));
        return table_[static_cast<std::size_t>(i)];
    }

private:
    static constexpr int kSteps = 1024;
    static Pixel premultiplied(const Rgba8& c, float opacity)
    {
        const float a = static_cast<float>(c.a) / 255.0f * std::clamp(opacity, 0.0f, 1.0f);
        return scaled({static_cast<float>(c.r) / 255.0f, static_cast<float>(c.g) / 255.0f,
                       static_cast<float>(c.b) / 255.0f, 1.0f},
                      a);
    }

    Pixel solid_;
    std::vector<Pixel> table_;
    Point start_, span_;
    double inverse_ = 0;
    bool radial_ = false;
};

struct Step
{
    enum class Kind
    {
        Paint,
        ClipBegin,
        ClipEnd,
        LayerBegin,
        LayerEnd,
    };
    Kind kind = Kind::Paint;
    Area area;
    Source source;
    float opacity = 1.0f;
    BlendMode blend = BlendMode::Normal;
};

namespace detail
{
inline Area fillArea(const std::vector<Path>& paths, ShapeFillRule rule, double scale)
{
    Area area;
    area.rule = rule;
    std::vector<Point> points;
    for (const Path& path : paths)
    {
        points.clear();
        for (const Vertex& v : flattened(path, scale).points)
            points.push_back(v.at);
        if (points.size() > 2)
            area.add(points);
    }
    area.seal();
    return area;
}

// `origin` is taken from the shape's paths; `s` must already have its gradients
// fitted.
inline Area strokeArea(const Shape& s, double scale, Point origin)
{
    Area area;
    const Affine place = Affine::translation(origin * -1.0);
    for (const StrokePart& part : strokeParts(s))
    {
        const double width = static_cast<double>(part.width) * scale;
        if (!(width > 0))
            continue;
        ShapeStyle pen = s.style;
        pen.join = part.join;
        Stroker stroker(area, pen, width);
        for (const Path& path : transformed(part.paths.get(), place))
        {
            std::optional<std::vector<Path>> dashes;
            if (!part.dashes.empty())
                dashes = dashing::cut(path, part.dashes, static_cast<double>(part.dashOffset), false, kMaxDashCount);
            if (dashes)
                for (const Path& dash : *dashes)
                    stroker.add(flattened(dash, scale));
            else // solid, or too fine to see
                stroker.add(flattened(path, scale));
        }
    }
    if (s.style.strokeWidth > 0.0f)
        for (const Path& head : transformed(arrows::heads(s), place))
        {
            std::vector<Point> points;
            for (const Vertex& v : flattened(head, scale).points)
                points.push_back(v.at);
            area.add(points); // wound like the stroke's pieces: one union
        }
    area.seal();
    return area;
}

inline void addShape(std::vector<Step>& out, const Shape& shape, double scale, Point origin)
{
    const DrawnPaths held = drawnPaths(shape);
    const std::vector<Path>& drawn = held.get();
    if (std::none_of(drawn.begin(), drawn.end(), [](const Path& p) { return p.anchors.size() >= 2; }))
        return;
    Shape fitted = shape;
    fitGradients(fitted);
    Shape s = fitted;
    transformShape(s, Affine::translation(origin * -1.0)); // the artboard's corner becomes (0, 0)
    const std::vector<Path> paths = transformed(drawn, Affine::translation(origin * -1.0));
    const bool blended = s.style.blend != BlendMode::Normal; // fill and stroke together
    if (blended)
        out.push_back({Step::Kind::LayerBegin, {}, {}, 1.0f, s.style.blend});
    if (s.style.fill)
        out.push_back({Step::Kind::Paint, fillArea(paths, drawnFillRule(s), scale),
                       Source(*s.style.fill, s.style.opacity, scale)});
    if (s.style.stroke)
        out.push_back({Step::Kind::Paint, strokeArea(fitted, scale, origin),
                       Source(*s.style.stroke, s.style.opacity, scale)});
    if (blended)
        out.push_back({Step::Kind::LayerEnd, {}, {}});
}
} // namespace detail

// `origin` is the document point that lands on the picture's top left pixel.
inline std::vector<Step> buildScene(const Document& doc, double scale, Point origin = {})
{
    std::vector<Step> out;
    for (const PaintStep& step : paintSteps(doc, PaintTarget::Export))
        switch (step.kind)
        {
        case PaintStep::Kind::Shape: detail::addShape(out, *step.shape, scale, origin); break;
        case PaintStep::Kind::ClipBegin:
            out.push_back({Step::Kind::ClipBegin,
                           detail::fillArea(transformed(outlinePaths(*step.shape).inExpression(), Affine::translation(origin * -1.0)),
                                            step.shape->fillRule, scale),
                           {}});
            break;
        case PaintStep::Kind::ClipEnd: out.push_back({Step::Kind::ClipEnd, {}, {}}); break;
        case PaintStep::Kind::LayerBegin:
            out.push_back({Step::Kind::LayerBegin, {}, {}, step.opacity, step.blend});
            break;
        case PaintStep::Kind::LayerEnd: out.push_back({Step::Kind::LayerEnd, {}, {}}); break;
        }
    return out;
}
} // namespace raster
