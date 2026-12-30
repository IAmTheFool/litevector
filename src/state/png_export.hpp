#pragma once
// File > Export PNG: the scale typed in the dialog, and the background job that
// draws the picture and writes it. Writing the PNG needs liteui, which state/
// may not include, so the UI hands the writer in.

#include <charconv>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "core/raster/render.hpp"
#include "state/file_jobs.hpp"

// Writes `image` to `path` as a PNG; false when it could not. Runs on a worker.
using PngWriter = std::function<bool(const std::string&, const raster::Image&)>;

namespace pngexport
{
// "2", "1.5", "2x" or "150%". Nothing for anything else.
inline std::optional<double> parseScale(std::string_view text)
{
    while (!text.empty() && text.front() == ' ')
        text.remove_prefix(1);
    while (!text.empty() && text.back() == ' ')
        text.remove_suffix(1);
    double v = 0;
    const auto res = std::from_chars(text.data(), text.data() + text.size(), v);
    if (res.ec != std::errc{})
        return std::nullopt;
    const std::string_view unit = text.substr(static_cast<std::size_t>(res.ptr - text.data()));
    if (unit == "%")
        v /= 100.0;
    else if (!unit.empty() && unit != "x")
        return std::nullopt;
    if (!(v >= raster::kMinScale && v <= raster::kMaxScale))
        return std::nullopt;
    return v;
}

// Whether every artboard that is to be written fits the size limits.
inline bool fits(const Document& doc, double scale, std::size_t artboard, bool all)
{
    if (!all)
        return raster::pixelSize(doc, scale, artboard).has_value();
    for (std::size_t i = 0; i < doc.artboards.size(); ++i)
        if (!raster::pixelSize(doc, scale, i))
            return false;
    return true;
}

// The line under the scale field: "1632 x 2112 px", or what is wrong.
inline std::string sizeText(const Document& doc, std::string_view text, std::size_t artboard = 0, bool all = false)
{
    const std::optional<double> scale = parseScale(text);
    if (!scale)
        return "Scale: 0.01 to 100 (2, 2x or 200%)";
    if (!fits(doc, *scale, artboard, all))
        return "Too large: at most 16384 a side and 64 megapixels";
    if (all)
        return std::to_string(doc.artboards.size()) + " files, name-<artboard>.png (replaced if there)";
    const raster::Size size = raster::pixelSize(doc, *scale, artboard).value_or(raster::Size{});
    return std::to_string(size.width) + " x " + std::to_string(size.height) + " px";
}
} // namespace pngexport

inline bool exportPngAsync(AppState& s, const std::string& path, const raster::Options& options, PngWriter write,
                           JobDone onDone = {})
{
    if (filejobs::refuseWhileBusy(s))
        return false;
    DrawingSnapshot snap = s.drawing.snapshot();
    s.notice.set("Exporting " + baseName(path) + "...");
    s.background.run(
        BackgroundState::Job::Saving,
        [snap = std::move(snap), path, options, write = std::move(write)]
        {
            const std::optional<raster::Image> image = raster::render(snap.document, options);
            return image.has_value() && write(path, *image);
        },
        [&s, path, onDone = std::move(onDone)](workers::Outcome<bool> r)
        {
            const bool ok = r.value_or(false);
            s.notice.set(ok ? "Exported " + baseName(path) : "Could not export " + baseName(path));
            if (onDone)
                onDone(ok ? JobResult::Ok : JobResult::Failed);
        });
    return true;
}

// Every artboard, each to its own file named after `path` (see artboardPaths).
// Stops at the first that fails.
inline bool exportAllPngAsync(AppState& s, const std::string& path, raster::Options options, PngWriter write,
                              JobDone onDone = {})
{
    if (filejobs::refuseWhileBusy(s))
        return false;
    DrawingSnapshot snap = s.drawing.snapshot();
    s.notice.set("Exporting all artboards...");
    s.background.run(
        BackgroundState::Job::Saving,
        [snap = std::move(snap), path, options, write = std::move(write)]() mutable
        {
            std::vector<std::string> names;
            for (const Artboard& a : snap.document.artboards)
                names.push_back(a.name);
            const std::vector<std::string> files = artboardPaths(path, names);
            std::size_t done = 0;
            for (; done < files.size(); ++done)
            {
                options.artboard = done;
                const std::optional<raster::Image> image = raster::render(snap.document, options);
                if (!image || !write(files[done], *image))
                    break;
            }
            return std::pair{done, files.size()};
        },
        [&s, onDone = std::move(onDone)](workers::Outcome<std::pair<std::size_t, std::size_t>> r)
        {
            const auto [done, total] = r.value_or(std::pair<std::size_t, std::size_t>{0, 0});
            const bool ok = total > 0 && done == total;
            s.notice.set(ok ? "Exported " + std::to_string(done) + " files"
                            : "Export stopped after " + std::to_string(done) + " files");
            if (onDone)
                onDone(ok ? JobResult::Ok : JobResult::Failed);
        });
    return true;
}
