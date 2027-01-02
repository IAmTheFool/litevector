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
#include "core/raster/render.hpp"
#include "io/svg_export.hpp"
#include "io/svg_import/import.hpp"
#include "state/app_state.hpp"
#include "state/background_state.hpp"

namespace sysclip
{
inline std::string withoutCr(std::string text)
{
    std::erase(text, '\r'); // Windows gives the text back with CR LF
    return text;
}

// The shapes alone, in a document whose page is the box around them.
inline DrawingSnapshot alone(const std::vector<Subtree>& items)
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
    return snap;
}

inline std::string toSvg(const std::vector<Subtree>& items)
{
    std::ostringstream out;
    svg::write(out, alone(items));
    return out.str();
}

// Edit > Copy as Image: the selected shapes as pixels on a white background, at
// twice their size (or their size, when that is too large). Drawn on a worker.
// False when nothing was started.
inline bool copyAsImage(AppState& s)
{
    const std::vector<Subtree> items = clipops::copy(s.drawing, s.selection).items;
    if (items.empty() || !s.writeSystemImage)
        return false;
    if (s.background.busy())
    {
        s.notice.set("Wait for the file to finish, then copy again");
        return false;
    }
    DrawingSnapshot snap = alone(items);
    const double scale = raster::pixelSize(snap.document, 2.0, 0) ? 2.0 : 1.0;
    if (!raster::pixelSize(snap.document, scale, 0))
    {
        s.notice.set("Too large to copy as an image");
        return false;
    }
    s.notice.set("Copying the image...");
    s.background.run(
        BackgroundState::Job::Saving,
        [snap = std::move(snap), scale] { return raster::render(snap.document, raster::Options{scale, false, 0}); },
        [&s](workers::Outcome<std::optional<raster::Image>> r)
        {
            const bool ok = r && *r && s.writeSystemImage(**r);
            s.notice.set(ok ? "Copied as an image" : "Could not copy the image");
        });
    return true;
}

// After Copy or Cut.
inline void publish(AppState& s)
{
    if (s.clipboard.empty() || !s.writeSystemClipboard)
        return;
    s.publishedSvg = toSvg(s.clipboard.items);
    s.writeSystemClipboard(s.publishedSvg);
}

// Whether the system clipboard holds another program's SVG, which Paste would take.
inline bool holdsForeignSvg(const AppState& s)
{
    if (!s.readSystemClipboard)
        return false;
    const std::string text = withoutCr(s.readSystemClipboard());
    return text != withoutCr(s.publishedSvg) && text.find("<svg") != std::string::npos;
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
    {
        const DrawnPaths drawn = drawnPaths(shape);
        box = unitedBounds(box, pathsBounds(drawn.get()));
    }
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
