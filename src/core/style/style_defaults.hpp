#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include "core/color/rgba.hpp"
#include "core/document/shape.hpp"

// Which of the two colors the palette and the color picker change: the fill or
// the stroke (the front square of the fill/stroke widget).
enum class ColorTarget
{
    Fill,
    Stroke,
};

inline float clampStrokeWidth(float w) { return std::clamp(w, kMinStrokeWidth, kMaxStrokeWidth); }
inline float clampOpacity(float o) { return std::clamp(o, kMinOpacity, 1.0f); }

inline float clampMiterLimit(float m) { return std::clamp(m, kMinMiterLimit, kMaxMiterLimit); }
inline float clampDash(float d) { return std::clamp(d, 0.0f, kMaxDash); }

// The [ and ] keys. Steps are 0.5 below 2, 1 below 10, 5 from 10 to 50, 10 above,
// and land on multiples of the step (12 -> 15 going up, 12 -> 10 going down).
// direction > 0 grows, < 0 shrinks; the ends hold.
inline float steppedStrokeWidth(float width, int direction)
{
    auto stepAt = [](float x) { return x < 2.0f ? 0.5f : (x < 10.0f ? 1.0f : (x < 50.0f ? 5.0f : 10.0f)); };
    float w = width;
    if (direction > 0)
    {
        const float step = stepAt(w);
        w = std::floor(w / step) * step + step;
    }
    else if (direction < 0)
    {
        const float step = stepAt(w - 0.001f);
        w = std::ceil(w / step) * step - step;
    }
    return clampStrokeWidth(w);
}

// Slider positions t (0..1) and the values they stand for. The width slider is
// quadratic so thin lines get fine control; both round (width to halves, opacity
// to percent) so what the label says is what the shape has.
inline float sliderToWidth(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    const float w = kMinStrokeWidth + (kMaxStrokeWidth - kMinStrokeWidth) * t * t;
    return clampStrokeWidth(std::round(w * 2.0f) / 2.0f);
}
inline float widthToSlider(float width)
{
    const float w = clampStrokeWidth(width);
    return std::sqrt((w - kMinStrokeWidth) / (kMaxStrokeWidth - kMinStrokeWidth));
}
inline float sliderToOpacity(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return clampOpacity(std::round((kMinOpacity + (1.0f - kMinOpacity) * t) * 100.0f) / 100.0f);
}
inline float opacityToSlider(float opacity)
{
    return (clampOpacity(opacity) - kMinOpacity) / (1.0f - kMinOpacity);
}

// Dash and gap: quadratic like the width, in halves. Miter limit: linear, in halves.
inline float sliderToDash(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return clampDash(std::round(kMaxDash * t * t * 2.0f) / 2.0f);
}
inline float dashToSlider(float dash) { return std::sqrt(clampDash(dash) / kMaxDash); }
inline float sliderToMiterLimit(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return clampMiterLimit(std::round((kMinMiterLimit + (kMaxMiterLimit - kMinMiterLimit) * t) * 2.0f) / 2.0f);
}
inline float miterLimitToSlider(float m) { return (clampMiterLimit(m) - kMinMiterLimit) / (kMaxMiterLimit - kMinMiterLimit); }

// A color's alpha, from and to a slider position.
inline uint8_t sliderToAlpha(float t) { return static_cast<uint8_t>(std::lround(std::clamp(t, 0.0f, 1.0f) * 255.0f)); }
inline float alphaToSlider(uint8_t a) { return static_cast<float>(a) / 255.0f; }

inline constexpr std::array<Rgba8, 10> kPalette{{
    Rgba8{20, 20, 20, 255},   Rgba8{255, 255, 255, 255}, Rgba8{220, 50, 50, 255},
    Rgba8{245, 166, 35, 255}, Rgba8{245, 220, 60, 255},  Rgba8{80, 180, 90, 255},
    Rgba8{50, 110, 220, 255}, Rgba8{150, 80, 200, 255},  Rgba8{230, 120, 170, 255},
    Rgba8{120, 80, 50, 255},
}};

// The stroke a line gets when the current style has none: a line with no stroke
// would be invisible.
inline constexpr Rgba8 kDefaultLineColor{20, 20, 20, 255};
