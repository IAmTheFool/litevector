#pragma once
#include <utility>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/file_jobs.hpp"

// Asks where to save and starts saving there (the write runs in the background,
// see state/file_jobs.hpp). False if nothing was started: the user cancelled the
// picker, or another file job is still running. Otherwise `onDone` runs when the
// write ended (the notice says whether it worked). The picker is modal and
// synchronous, so this is safe to call from a click handler.
inline bool saveWithPicker(AppState& state, JobDone onDone = {})
{
    auto path = saveFilePicker("Save Drawing", saveName(state.title), {{"LiteVector", "*.litevector"}}, "litevector");
    if (!path)
        return false;
    return saveFileAsync(state, *path, std::move(onDone));
}

// Asks where to export the SVG and starts writing it. False if the user cancelled
// the picker or another file job is running.
inline bool exportSvgWithPicker(AppState& state, JobDone onDone = {})
{
    auto path = saveFilePicker("Export SVG", "untitled.svg", {{"SVG image", "*.svg"}}, "svg");
    if (!path)
        return false;
    return exportSvgAsync(state, *path, std::move(onDone));
}

// The same for PDF, of the active artboard or of all of them.
inline bool exportPdfWithPicker(AppState& state, bool allArtboards, JobDone onDone = {})
{
    auto path = saveFilePicker("Export PDF", pdfName(state.title), {{"PDF document", "*.pdf"}}, "pdf");
    if (!path)
        return false;
    return exportPdfAsync(state, *path, allArtboards, std::move(onDone));
}
