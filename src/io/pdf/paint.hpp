#pragma once
// Fills, strokes and gradients as PDF operators. Alpha goes into graphics
// states; a gradient is a shading pattern, and one whose stops differ in alpha
// also gets a soft mask: the same gradient painted in gray.

#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <vector>
#include "core/document/shape.hpp"
#include "io/pdf/objects.hpp"

namespace pdf
{
inline const char* blendName(BlendMode mode)
{
    switch (mode)
    {
    case BlendMode::Multiply: return "Multiply";
    case BlendMode::Screen: return "Screen";
    case BlendMode::Overlay: return "Overlay";
    case BlendMode::Darken: return "Darken";
    case BlendMode::Lighten: return "Lighten";
    case BlendMode::ColorDodge: return "ColorDodge";
    case BlendMode::ColorBurn: return "ColorBurn";
    case BlendMode::HardLight: return "HardLight";
    case BlendMode::SoftLight: return "SoftLight";
    case BlendMode::Difference: return "Difference";
    case BlendMode::Exclusion: return "Exclusion";
    case BlendMode::Normal: break;
    }
    return "Normal";
}

inline std::string rgb(const Rgba8& c) { return num(c.r / 255.0) + ' ' + num(c.g / 255.0) + ' ' + num(c.b / 255.0); }

class Painter
{
public:
    // `box` is the /BBox of every form: the area that can be seen, document units.
    Painter(Objects& objects, std::string box) : objects_(objects), box_(std::move(box)) {}

    // Selects a graphics state with these entries, making it on first use.
    void state(Content& c, const std::string& entries)
    {
        auto [it, added] = states_.try_emplace(entries, 0);
        if (added)
            it->second = objects_.add("<< /Type /ExtGState" + entries + " >>");
        c.states.insert(it->second);
        c.op("/G" + std::to_string(it->second) + " gs");
    }
    // Wraps `c` up as a form and returns its number. `group` is the colour space
    // of a transparency group, or empty for a plain form.
    std::size_t form(const Content& c, const std::string& group)
    {
        std::string entries = " /Type /XObject /Subtype /Form /BBox " + box_ + " /Resources " + c.resources();
        if (!group.empty())
            entries += " /Group << /S /Transparency /I true /CS /" + group + " >>";
        return objects_.add(Objects::stream(entries, c.ops));
    }
    static void draw(Content& c, std::size_t form)
    {
        c.forms.insert(form);
        c.op("/X" + std::to_string(form) + " Do");
    }

    // Makes `paint` the current fill (or stroke) color. The caller surrounds
    // this and the painting operator with q and Q.
    void set(Content& c, const Paint& paint, float opacity, bool stroke)
    {
        const char* alpha = stroke ? " /CA " : " /ca ";
        const double faded = std::clamp(static_cast<double>(opacity), 0.0, 1.0);
        const Gradient* g = paint.gradient();
        // A gradient that is still a single point shows its last color.
        if (!g || !g->placed() || g->stops.empty())
        {
            const Rgba8 color = paint.solid() ? *paint.solid() : (g->stops.empty() ? Rgba8{} : g->stops.back().color);
            if (const double a = color.a / 255.0 * faded; a < 1.0)
                state(c, alpha + num(a));
            c.op(rgb(color) + (stroke ? " RG" : " rg"));
            return;
        }
        const std::vector<GradientStop>& stops = g->stops;
        const bool even = std::all_of(stops.begin(), stops.end(),
                                      [&](const GradientStop& s) { return s.color.a == stops.front().color.a; });
        if (even)
        {
            if (const double a = stops.front().color.a / 255.0 * faded; a < 1.0)
                state(c, alpha + num(a));
        }
        else
        {
            Content mask;
            const std::size_t gray = shading(*g, "DeviceGray", [faded](const Rgba8& s) { return num(s.a / 255.0 * faded); });
            mask.shadings.insert(gray);
            mask.op("/S" + std::to_string(gray) + " sh");
            state(c, " /SMask << /S /Luminosity /G " + ref(form(mask, "DeviceGray")) + " >>");
        }
        const std::size_t color = shading(*g, "DeviceRGB", [](const Rgba8& s) { return rgb(s); });
        const std::size_t pattern = objects_.add("<< /Type /Pattern /PatternType 2 /Shading " + ref(color) + " >>");
        c.patterns.insert(pattern);
        c.op(std::string(stroke ? "/Pattern CS /P" : "/Pattern cs /P") + std::to_string(pattern) +
             (stroke ? " SCN" : " scn"));
    }

private:
    // An axial or radial shading. `value` gives the components of a stop.
    template <class Value>
    std::size_t shading(const Gradient& g, const char* space, Value value)
    {
        // The stops as a function over 0..1: one straight piece between each
        // two, flat before the first and after the last.
        std::vector<double> at{0.0};
        std::vector<std::string> colors{value(g.stops.front().color)};
        for (const GradientStop& s : g.stops)
        {
            // Offsets must rise; a hard edge becomes a very narrow piece.
            const double t = std::max(static_cast<double>(s.offset), at.size() > 1 ? at.back() + 1e-5 : 0.0);
            at.push_back(std::min(t, 1.0));
            colors.push_back(value(s.color));
        }
        at.push_back(1.0);
        colors.push_back(value(g.stops.back().color));
        std::string pieces, bounds, encode;
        double end = 0.0;
        for (std::size_t i = 1; i < at.size(); ++i)
        {
            if (!(at[i] > end))
                continue; // no width
            if (!pieces.empty())
                bounds += num(end) + ' ';
            pieces += "<< /FunctionType 2 /Domain [0 1] /C0 [" + colors[i - 1] + "] /C1 [" + colors[i] + "] /N 1 >> ";
            encode += "0 1 ";
            end = at[i];
        }
        const std::string function = "<< /FunctionType 3 /Domain [0 1] /Functions [" + pieces + "] /Bounds [" + bounds +
                                     "] /Encode [" + encode + "] >>";
        const bool radial = g.kind == GradientKind::Radial;
        const std::string start = num(g.start.x) + ' ' + num(g.start.y);
        const std::string coords = radial ? start + " 0 " + start + ' ' + num(distance(g.start, g.end))
                                          : start + ' ' + num(g.end.x) + ' ' + num(g.end.y);
        return objects_.add("<< /ShadingType " + std::string(radial ? "3" : "2") + " /ColorSpace /" + space +
                            " /Coords [" + coords + "] /Function " + function + " /Extend [true true] >>");
    }

    Objects& objects_;
    std::string box_;
    std::map<std::string, std::size_t> states_;
};
} // namespace pdf
