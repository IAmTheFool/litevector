#pragma once
// One artboard of a document as RGBA pixels, at any scale, without a
// window: what PNG export writes. The picture is made in horizontal bands, so
// the working memory of layers and clips does not grow with the picture.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>
#include "core/raster/scene.hpp"

namespace raster
{
inline constexpr double kMinScale = 0.01, kMaxScale = 100.0;
inline constexpr int kMaxSide = 16384;
inline constexpr std::int64_t kMaxPixels = std::int64_t{64} * 1024 * 1024;

struct Options
{
    double scale = 1.0;
    bool transparent = false; // else the artwork sits on the white page
    std::size_t artboard = 0;
};

struct Size
{
    int width = 0, height = 0;
};

struct Image
{
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba; // 4 bytes a pixel, not premultiplied
};

// Nothing when the scale is out of range or the picture would be too large.
inline std::optional<Size> pixelSize(const Document& doc, double scale, std::size_t artboard = 0)
{
    if (!(scale >= kMinScale && scale <= kMaxScale) || artboard >= doc.artboards.size())
        return std::nullopt;
    const double w = std::max(1.0, std::round(doc.artboards[artboard].width * scale));
    const double h = std::max(1.0, std::round(doc.artboards[artboard].height * scale));
    if (w > kMaxSide || h > kMaxSide || w * h > static_cast<double>(kMaxPixels))
        return std::nullopt;
    return Size{static_cast<int>(w), static_cast<int>(h)};
}

namespace detail
{
class Band
{
public:
    Band(int width, int top, int bottom)
        : width_(width), top_(top), bottom_(bottom), scanner_(width),
          count_(static_cast<std::size_t>(width) * static_cast<std::size_t>(bottom - top))
    {
        layers_.push_back({std::vector<Pixel>(count_), 1.0f, BlendMode::Normal});
    }

    void run(const Step& step)
    {
        switch (step.kind)
        {
        case Step::Kind::Paint: paint(step); break;
        case Step::Kind::ClipBegin: clip(step.area); break;
        case Step::Kind::ClipEnd:
            if (!masks_.empty())
                masks_.pop_back();
            break;
        case Step::Kind::LayerBegin:
            layers_.push_back({std::vector<Pixel>(count_), step.opacity, step.blend});
            break;
        case Step::Kind::LayerEnd: endLayer(); break;
        }
    }
    const std::vector<Pixel>& pixels() const { return layers_.front().pixels; }

private:
    struct Layer
    {
        std::vector<Pixel> pixels;
        float opacity;
        BlendMode blend;
    };

    std::size_t index(int x, int y) const
    {
        return static_cast<std::size_t>(y - top_) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x);
    }
    void paint(const Step& step)
    {
        std::vector<Pixel>& target = layers_.back().pixels;
        const std::vector<float>* mask = masks_.empty() ? nullptr : &masks_.back();
        scanner_.scan(step.area, top_, bottom_,
                      [&](int y, int from, int to, const float* cover)
                      {
                          for (int x = from; x < to; ++x)
                          {
                              const std::size_t i = index(x, y);
                              const float k = mask ? cover[x] * (*mask)[i] : cover[x];
                              if (k > 0)
                                  over(target[i], scaled(step.source.at(x, y), k));
                          }
                      });
    }
    // Inside a clip already, the new mask is what both let through.
    void clip(const Area& area)
    {
        std::vector<float> mask(count_, 0.0f);
        scanner_.scan(area, top_, bottom_,
                      [&](int y, int from, int to, const float* cover)
                      {
                          for (int x = from; x < to; ++x)
                              mask[index(x, y)] = cover[x];
                      });
        if (!masks_.empty())
            for (std::size_t i = 0; i < mask.size(); ++i)
                mask[i] *= masks_.back()[i];
        masks_.push_back(std::move(mask));
    }
    void endLayer()
    {
        if (layers_.size() < 2)
            return;
        const Layer top = std::move(layers_.back());
        layers_.pop_back();
        std::vector<Pixel>& below = layers_.back().pixels;
        for (std::size_t i = 0; i < below.size(); ++i)
            if (top.pixels[i].a > 0)
                blendOver(below[i], scaled(top.pixels[i], top.opacity), top.blend);
    }

    int width_, top_, bottom_;
    Scanner scanner_;
    std::size_t count_;
    std::vector<Layer> layers_;
    std::vector<std::vector<float>> masks_;
};

inline std::uint8_t byteOf(float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); }
} // namespace detail

inline std::optional<Image> render(const Document& doc, const Options& options)
{
    const std::optional<Size> size = pixelSize(doc, options.scale, options.artboard);
    if (!size)
        return std::nullopt;
    const Artboard& page = doc.artboards[options.artboard];
    const std::vector<Step> scene =
        buildScene(doc, options.scale, Point{static_cast<double>(page.x), static_cast<double>(page.y)});
    Image image{size->width, size->height, {}};
    image.rgba.resize(static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4);
    const int rows = std::clamp((1 << 20) / image.width, 1, 256);
    std::size_t out = 0;
    for (int top = 0; top < image.height; top += rows)
    {
        detail::Band band(image.width, top, std::min(top + rows, image.height));
        for (const Step& step : scene)
            band.run(step);
        for (Pixel p : band.pixels())
        {
            if (!options.transparent) // the white page goes under the finished artwork
            {
                const float paper = 1.0f - p.a;
                p = {p.r + paper, p.g + paper, p.b + paper, 1.0f};
            }
            const float undo = p.a > 0 ? 1.0f / p.a : 0.0f;
            image.rgba[out++] = detail::byteOf(p.r * undo);
            image.rgba[out++] = detail::byteOf(p.g * undo);
            image.rgba[out++] = detail::byteOf(p.b * undo);
            image.rgba[out++] = detail::byteOf(p.a);
        }
    }
    return image;
}
} // namespace raster
