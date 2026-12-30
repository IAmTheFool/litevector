#pragma once
// Premultiplied color and how one picture goes onto another, with the separable
// blend modes as the W3C "Compositing and Blending" text defines them (which is
// what SVG viewers and the canvas use).

#include <algorithm>
#include <cmath>
#include "core/document/shape.hpp"

namespace raster
{
struct Pixel // premultiplied, each 0 to 1
{
    float r = 0, g = 0, b = 0, a = 0;
};

inline Pixel scaled(Pixel p, float k) { return {p.r * k, p.g * k, p.b * k, p.a * k}; }

// Source over destination.
inline void over(Pixel& d, const Pixel& s)
{
    const float keep = 1.0f - s.a;
    d = {s.r + d.r * keep, s.g + d.g * keep, s.b + d.b * keep, s.a + d.a * keep};
}

// The mixed color of a backdrop channel `b` and a source channel `s`, neither premultiplied.
inline float mixChannel(BlendMode mode, float b, float s)
{
    const auto hard = [](float back, float src)
    { return src <= 0.5f ? back * 2 * src : back + (2 * src - 1) - back * (2 * src - 1); };
    switch (mode)
    {
    case BlendMode::Multiply: return b * s;
    case BlendMode::Screen: return b + s - b * s;
    case BlendMode::Overlay: return hard(s, b);
    case BlendMode::Darken: return std::min(b, s);
    case BlendMode::Lighten: return std::max(b, s);
    case BlendMode::ColorDodge: return b <= 0 ? 0.0f : (s >= 1 ? 1.0f : std::min(1.0f, b / (1 - s)));
    case BlendMode::ColorBurn: return b >= 1 ? 1.0f : (s <= 0 ? 0.0f : 1 - std::min(1.0f, (1 - b) / s));
    case BlendMode::HardLight: return hard(b, s);
    case BlendMode::SoftLight:
    {
        if (s <= 0.5f)
            return b - (1 - 2 * s) * b * (1 - b);
        const float d = b <= 0.25f ? ((16 * b - 12) * b + 4) * b : std::sqrt(b);
        return b + (2 * s - 1) * (d - b);
    }
    case BlendMode::Difference: return std::fabs(b - s);
    case BlendMode::Exclusion: return b + s - 2 * b * s;
    case BlendMode::Normal: break;
    }
    return s;
}

inline void blendOver(Pixel& d, const Pixel& s, BlendMode mode)
{
    if (mode == BlendMode::Normal || s.a <= 0 || d.a <= 0)
        return over(d, s);
    const auto channel = [&](float back, float src)
    {
        const float mixed = mixChannel(mode, std::min(back / d.a, 1.0f), std::min(src / s.a, 1.0f));
        return src * (1 - d.a) + back * (1 - s.a) + s.a * d.a * mixed;
    };
    d = {channel(d.r, s.r), channel(d.g, s.g), channel(d.b, s.b), s.a + d.a * (1 - s.a)};
}
} // namespace raster
