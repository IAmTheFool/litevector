#pragma once
#include <optional>
#include <string>
#include <utility>
#include "core/document/drawing.hpp"
#include "core/document/edit_scope.hpp"
#include "io/file_name.hpp"
#include "core/document/selection.hpp"
#include "io/document_load.hpp"

// The document being edited and where it lives on disk: the picture, what is selected,
// its name and path, and whether it has unsaved changes. It knows nothing about the view
// or about messages to the user: AppState adds those around these operations.
struct DocumentSession
{
    Drawing drawing;
    Selection selection; // what is selected; not part of the document or its history
    EditScope scope;     // the isolation root and the active layer; session state like the selection
    std::string title = "Untitled";
    std::string currentPath; // where Save writes without asking; empty until the first save or open

    // The drawing's revision at the last save or open. The drawing is dirty when
    // its revision moved on, so an undo past the save point counts as a change
    // too. (Redoing back to the saved picture still counts: revisions only grow.
    // A safe error: it asks once too often, never once too rarely.)
    unsigned savedRevision = 0;
    bool dirty() const { return drawing.revision() != savedRevision; }
    void markSaved() { savedRevision = drawing.revision(); }
    void markUnsaved() { savedRevision = drawing.revision() - 1; } // recovered work
    // A save that ran in the background wrote the picture as it was at `revision`,
    // not as it is now: edits made while it ran stay unsaved.
    void markSavedAt(unsigned revision) { savedRevision = revision; }

    // After anything that can remove nodes (undo, delete, ungroup): forgets the
    // selected nodes, the isolation root and the active layer that are gone.
    void pruneToDocument()
    {
        selection.prune(drawing.document());
        scope.prune(drawing.document());
    }

    // Counts how often the whole document was replaced (New, Open). Revisions
    // cannot tell: a new document starts a new history. A background job notes it
    // when it starts and compares when it ends, so it never writes its result
    // into a document that is not the one it was started for.
    unsigned generation() const { return generation_; }

    // A new empty page: no shapes, no history, nothing selected, no name, no path, clean.
    void resetDocument(int width, int height)
    {
        drawing.reset(width, height);
        selection.clear();
        scope = EditScope{};
        title = "Untitled";
        currentPath.clear();
        markSaved();
        ++generation_;
    }

    // Replaces the document with the file's. All or nothing: on failure nothing
    // changes (litevector::load leaves the drawing alone). Clean afterwards.
    bool loadFrom(const std::string& path)
    {
        std::optional<OpenedDocument> opened = loadDocument(path);
        if (!opened)
            return false;
        adoptOpened(std::move(*opened), path);
        return true;
    }

    // As adoptLoaded. An imported file keeps its name but not its path, so that
    // Save asks where to write and never puts .litevector text into an .svg.
    void adoptOpened(OpenedDocument&& opened, const std::string& path)
    {
        adoptLoaded(std::move(opened.document), opened.imported ? std::string{} : path);
        title = baseName(path);
    }

    // Makes a file that was read elsewhere (litevector::loadFile, maybe on a
    // worker) the document. Clean afterwards.
    void adoptLoaded(litevector::Loaded&& loaded, const std::string& path)
    {
        drawing.setDocument(std::move(loaded.layers), std::move(loaded.artboards), std::move(loaded.guides), std::move(loaded.swatches),
                            std::move(loaded.savedSelections));
        selection.clear();
        scope = EditScope{};
        // Start on the top layer, so new shapes are not drawn under the others.
        const Node* root = findNode(drawing.document(), drawing.document().root);
        scope.activeLayer = root->children.back();
        markSaved();
        currentPath = path;
        title = baseName(path);
        ++generation_;
    }

    // Writes the document to `path` (atomically, see litevector::save). On success
    // `path` becomes the document's path and name, and it is clean.
    bool saveTo(const std::string& path)
    {
        if (!litevector::save(drawing, path))
            return false;
        markSaved();
        currentPath = path;
        title = baseName(path);
        return true;
    }

private:
    unsigned generation_ = 0;
};
