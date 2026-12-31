#pragma once
// Copy and paste with other programs, as SVG text. The app's own clipboard still
// holds the shapes exactly; the system one holds them as SVG. A paste takes SVG
// that someone else put there, and otherwise the app's own shapes.

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "core/document/artwork_cache.hpp"
#include "io/svg_export.hpp"
#include "io/svg_import/import.hpp"
#include "state/app_state.hpp"

namespace sysclip
{
inline std::string withoutCr(std::string text)
{
    std::erase(text, '\r'); // Windows gives the text back with CR LF
    return text;
}

// The shapes as an SVG file whose page is the box around them.
inline std::string toSvg(const std::vector<Subtree>& items)
{
    Drawing d;
    d.addSubtrees(items);
    std::optional<Bounds> box;
    for (const Shape& s : d.shapes())
        box = unitedBounds(box, paintBounds(s));
    DrawingSnapshot snap = d.snapshot();
    if (box)
    {
        const int x = static_cast<int>(std::floor(box->x0)), y = static_cast<int>(std::floor(box->y0));
        snap.document.artboards = {Artboard{"Copy", x, y, std::max(1, static_cast<int>(std::ceil(box->x1)) - x),
                                            std::max(1, static_cast<int>(std::ceil(box->y1)) - y)}};
    }
    std::ostringstream out;
    svg::write(out, snap);
    return out.str();
}

// After Copy or Cut.
inline void publish(AppState& s)
{
    if (s.clipboard.empty() || !s.writeSystemClipboard)
        return;
    s.publishedSvg = toSvg(s.clipboard.items);
    s.writeSystemClipboard(s.publishedSvg);
}

// Pastes SVG from another program, in the middle of the view. False when the
// system clipboard holds none (or what this app put there).
inline bool pasteForeign(AppState& s, NodeId parent)
{
    if (!s.readSystemClipboard)
        return false;
    const std::string text = withoutCr(s.readSystemClipboard());
    if (text == withoutCr(s.publishedSvg) || text.find("<svg") == std::string::npos)
        return false;
    std::optional<svgimport::Imported> svg = svgimport::parse(text);
    if (!svg)
    {
        s.notice.set("The SVG on the clipboard could not be read");
        return true;
    }
    std::vector<Subtree> items;
    for (Subtree& layer : svg->document.layers)
        std::move(layer.children.begin(), layer.children.end(), std::back_inserter(items));
    if (items.empty())
    {
        s.notice.set("The SVG on the clipboard has nothing to paste");
        return true;
    }
    Drawing measure;
    measure.addSubtrees(items);
    std::optional<Bounds> box;
    for (const Shape& shape : measure.shapes())
        box = unitedBounds(box, pathsBounds(drawnPaths(shape)));
    const ViewGeometry view = s.viewport.geometry();
    const Point middle = s.viewport.toDoc(view.availW / 2, view.availH / 2);
    Point offset{};
    if (box)
        offset = Point{middle.x - box->center().x, middle.y - box->center().y};
    clipops::paste(s.drawing, s.selection, items, offset, parent);
    const std::string skipped = svg->report.summary(3, ", ");
    s.notice.set(skipped.empty() ? std::string("Pasted SVG") : "Pasted SVG, without: " + skipped);
    return true;
}
} // namespace sysclip
