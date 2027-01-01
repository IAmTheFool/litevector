#pragma once
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "state/background_state.hpp"
#include "state/document_session.hpp"
#include "state/overlays.hpp"
#include "state/pending_action.hpp"
#include "state/style_editing.hpp"
#include "core/document/artwork_cache.hpp"
#include "core/viewport/ruler.hpp"
#include "state/tool_state.hpp"
#include "state/ui_state.hpp"
#include "core/viewport/viewport.hpp"

// Single source of truth for the app. UI code gets this by reference.
//
// It is the four parts below, side by side, plus the view of the page and the
// few operations that need more than one part (open a file AND re-fit the view
// AND tell the user). The parts do not know about each other or about AppState,
// so each is testable alone and a function that needs only one can take it:
//
//   DocumentSession  the drawing, the selection, its name and path, unsaved changes
//   ToolState        the style, tools, active tool, recent colors, clipboard
//   UiState          the notice, dialogs that are open, the hover position
//   PendingAction    an action waiting for the "Save changes?" answer
//   BackgroundState  the file job running on a worker thread, if any (a member,
//                    `background`, not a base: its few names are not the state's)
//
// AppState derives from the first three so `state.drawing`, `state.brush`,
// `state.notice` and so on stay as they are; PendingAction is a private member
// reached through guard() and friends. What the user is told about the state
// (status bar text) is in state/status_text.hpp, not here.
struct AppState : DocumentSession, ToolState, UiState
{
    Viewport viewport{kPageW, kPageH};
    BackgroundState background;

    // The document point under the pointer (meaningful only if hoverValid()).
    Point hoverDoc() const { return viewport.toDoc(hoverX(), hoverY()); }

    // The artboard that fit, align and export use.
    std::size_t activeArtboard() const { return artboardIndex(drawing.document(), scope.artboard); }
    const Artboard& currentArtboard() const { return drawing.document().artboards[activeArtboard()]; }

    // Makes an artboard the active one and shows it whole.
    void showArtboard(std::size_t index)
    {
        scope.artboard = artboardIndex(drawing.document(), index);
        syncViewportToDrawing();
        viewport.focusOn(artboardBounds(currentArtboard()));
    }
    void fitAllArtboards() { viewport.focusOn(artboardArea(drawing.document())); }

    // The view is laid out by all artboards and scrolls to all artwork. Call
    // after anything that can change either: what is on screen stays where it is.
    void syncViewportToDrawing()
    {
        viewport.keepArea(artboardArea(drawing.document()));
        if (reachSeen_ != drawing.revision()) // once per edit: it walks every shape
        {
            reachSeen_ = drawing.revision();
            viewport.setReach(artworkBounds(drawing.document()));
        }
    }

    // For a document that was just made or opened: its first artboard, whole.
    void showNewDocument()
    {
        scope.artboard = 0;
        reachSeen_.reset();
        viewport.setReach(std::nullopt);
        viewport.showArea(artboardArea(drawing.document()), artboardBounds(currentArtboard()));
        syncViewportToDrawing();
    }

    // Undo and redo. They can change the page size (a Resize step), so the
    // viewport follows, and they can remove selected shapes, so the selection is
    // pruned. The UI calls these, never drawing.undo() directly.
    bool undo()
    {
        const bool done = drawing.undo();
        if (done)
            afterHistoryStep();
        return done;
    }
    bool redo()
    {
        const bool done = drawing.redo();
        if (done)
            afterHistoryStep();
        return done;
    }

    // ---- tools ----
    // What a tool may touch, as it is right now.
    ToolContext toolContext() { return ToolContext{drawing, selection, style, scope, viewport.pxScale(), outlineMode, options, snapSettings(), target == ColorTarget::Stroke,
                                                 [this](const ShapeStyle& s, bool frontOnly) { styleedit::adoptStyle(*this, *this, s, frontOnly); },
                                                 fonts, font, scaleStrokes, align.to == AlignTo::Key, &lastTransform, previewBounds}; }

    // What the pointer snaps to: guides if shown, and the grid if shown (as drawn at this zoom).
    SnapSettings snapSettings() const
    {
        return {snapEnabled, showGuides, showGrid ? ruler::gridSpacingFor(gridSpacing, viewport.pxScale()) : 0.0, previewBounds};
    }

    // Chooses a tool. Whatever the old one had half done (the Pen's open path) is
    // finished first.
    void selectTool(ToolId id)
    {
        if (id == activeTool)
            return;
        finishTool();
        rememberTool(activeTool); // the slot left behind keeps showing it
        activeTool = id;
    }

    // Enter: the active tool ends what it has half done.
    void finishTool()
    {
        ToolContext ctx = toolContext();
        currentTool().finish(ctx);
    }

    // ---- unsaved changes ----
    // Runs `action` now when there is nothing to lose; otherwise it waits for
    // the answer to "Save changes?" (see PendingAction), and the ConfirmSave
    // overlay is open exactly as long as it waits.
    void guard(std::function<void()> action)
    {
        pending_.request(dirty(), std::move(action));
        syncConfirmOverlay();
    }
    bool askingToSave() const { return pending_.waiting(); }
    void proceed()
    {
        pending_.proceed();
        syncConfirmOverlay(); // the action may have asked a new question
    }
    void cancelPending()
    {
        pending_.cancel();
        syncConfirmOverlay();
    }

    // ---- overlays ----
    // Closes the overlay that is on top: the "Save changes?" question counts as
    // Cancel, a dialog or popup just closes. Returns false when none was open.
    // This is what Escape does.
    bool dismissTopOverlay()
    {
        const std::optional<Overlay> top = overlays_.top();
        if (!top)
            return false;
        if (*top == Overlay::ConfirmSave)
            cancelPending();
        else
            closeOverlay(*top);
        return true;
    }

    // ---- file operations: the session's, plus the view and a message ----
    // These run on the calling thread. The UI uses the ones in state/file_jobs.hpp
    // (same results, the slow part on a worker); these stay for code that wants
    // the answer at once, and they are what the background ones are checked against.

    // A new empty page. Callers go through guard() first when it may discard work.
    void newDocument(int width, int height)
    {
        resetDocument(width, height);
        resetLayersView(); // ids start again in a new document
        showNewDocument();
        notice.set("New " + std::to_string(drawing.width()) + " x " + std::to_string(drawing.height()) +
                   " document");
    }

    bool openFile(const std::string& path)
    {
        if (std::optional<OpenedDocument> opened = loadDocument(path))
        {
            showOpened(std::move(*opened), path);
            return true;
        }
        notice.set("Could not open " + baseName(path));
        return false;
    }

    // Makes a file that was read the document, and says what an import left out.
    void showOpened(OpenedDocument&& opened, const std::string& path)
    {
        const std::string skipped = opened.skipped;
        adoptOpened(std::move(opened), path);
        resetLayersView();
        showNewDocument();
        notice.set("Opened " + title);
        importReport = skipped;
        if (skipped.empty())
            closeOverlay(Overlay::ImportReport);
        else
            openOverlay(Overlay::ImportReport);
    }

    bool saveFile(const std::string& path)
    {
        if (saveTo(path))
        {
            notice.set("Saved " + title);
            return true;
        }
        notice.set("Could not save " + baseName(path));
        return false;
    }

    // Ctrl+S: saves to the path of the last save or open. False, and nothing
    // written, when the document has no path yet (the caller asks where).
    bool saveToCurrent()
    {
        if (currentPath.empty())
            return false;
        return saveFile(currentPath);
    }

    // Paths from a file drop (an empty list means text was dropped instead).
    // Opens the first file that loads.
    void openDropped(const std::vector<std::string>& paths)
    {
        if (paths.empty())
        {
            notice.set("Drop a .litevector or .svg file, not text");
            return;
        }
        for (const std::string& p : paths)
            if (openFile(p))
                return;
        // openFile left "Could not open <name>" for the last one tried.
        if (paths.size() > 1)
            notice.set("None of the " + std::to_string(paths.size()) + " dropped files could be opened");
    }

private:
    void afterHistoryStep()
    {
        pruneToDocument();
        syncViewportToDrawing();
    }

    // ConfirmSave is open iff an action is waiting, and nothing else can change it.
    void syncConfirmOverlay()
    {
        if (pending_.waiting() && !overlays_.isOpen(Overlay::ConfirmSave))
            overlays_.open(Overlay::ConfirmSave);
        else if (!pending_.waiting())
            overlays_.close(Overlay::ConfirmSave);
    }

    PendingAction pending_;
    std::optional<unsigned> reachSeen_; // the revision the scroll reach was taken from
};
