#pragma once
// Reads a document to open, whichever kind of file it is: `.svg` is imported,
// everything else is a `.litevector` file.

#include <optional>
#include <string>
#include <utility>
#include "io/file_name.hpp"
#include "io/svg_import/import.hpp"

struct OpenedDocument
{
    litevector::Loaded document;
    bool imported = false; // from another format: saving must not write over it
    std::string skipped;   // what the import left out, "" if nothing
};

inline std::optional<OpenedDocument> loadDocument(const std::string& path)
{
    if (!isSvgName(path))
    {
        std::optional<litevector::Loaded> loaded = litevector::loadFile(path);
        if (!loaded)
            return std::nullopt;
        return OpenedDocument{std::move(*loaded), false, {}};
    }
    std::optional<svgimport::Imported> svg = svgimport::loadFile(path);
    if (!svg)
        return std::nullopt;
    return OpenedDocument{std::move(svg->document), true, svg->report.summary(12, "\n")};
}
