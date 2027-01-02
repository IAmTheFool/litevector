#pragma once
#include <functional>
#include <set>
#include <string>
#include <vector>
#include "core/ops/repeat_transform.hpp"
#include "core/document/node.hpp"
#include "core/ops/transform_ops.hpp"
#include "core/raster/render.hpp"
#include "core/notice/notice.hpp"
#include "core/input/key_map.hpp"
#include "core/units/length.hpp"
#include "core/workspace/dock_layout.hpp"
#include "state/overlays.hpp"

// State that only matters to what is on screen: the message line, which popups
// and dialogs are open, and where the pointer is. None of it is part of the
// document.
// One of these exists, so the fields are grouped by what they are for, not
// packed to save a few bytes of padding.
// NOLINTNEXTLINE(clang-analyzer-optin.performance.Padding)
struct UiState
{
    Notice notice;

    // Export PNG: the scale as last typed.
    std::string pngScale = "1x";

    // The lines of the import report dialog (Overlay::ImportReport).
    std::string importReport;

    // View > Outline: every shape drawn as a hairline, no fills (Illustrator's
    // outline mode). A view setting: not part of the document.
    bool outlineMode = false;
    bool renameArtboard = false; // the rename dialog names the active artboard, not a layer
    bool namingSelection = false; // ... or the selection being saved (this comes first)
    bool pngAllArtboards = false;
    bool pngTransparent = false; // Export PNG leaves the page out

    // The Layers panel: which rows were flipped from their usual open or closed,
    // how far it is scrolled, the node the Rename dialog is for, and a counter
    // that moves when any of this changes what the panel shows.
    std::set<NodeId> layersToggled;
    double layersScroll = 0;
    NodeId renameTarget = 0;
    unsigned layersRevision = 0;
    std::string layersSearch; // only matching rows show while this is not empty
    // Layer Options: the layer it is for, and what the dialog shows until OK.
    NodeId optionsTarget = 0;
    Layer optionsDraft;
    void resetLayersView()
    {
        layersToggled.clear();
        layersScroll = 0;
        layersSearch.clear();
        renameTarget = 0;
        optionsTarget = 0;
        ++layersRevision;
    }

    // The panels: where each is (saved between runs), and the drag of a tab or
    // strip, which changes the layout only on release.
    DockLayout dock;
    struct DockDrag
    {
        bool pressed = false, dragging = false;
        DockSource source;
        float startX = 0, startY = 0; // where the press was, window coordinates
        float x = 0, y = 0;           // the pointer now, in the dock's coordinates
        float grabX = 0, grabY = 0;   // the press within the strip
    } dockDrag;
    unsigned dockRevision = 0; // moves when the tab strips have to repaint

    // Which command the number dialog is for, and what was last entered for each.
    enum class PathCommand
    {
        Simplify,
        Offset,
        Grid,
    } pathCommand = PathCommand::Simplify;
    double simplifyTolerance = 2.5; // document units
    double offsetDistance = 10;

    // Takes keyboard focus off the text field that has it, so that Backspace, Enter
    // and the arrows reach the shortcuts again. The window sets it; until then it
    // does nothing.
    std::function<void()> releaseFocus = [] {};
    // Drops a drag of Layers rows without moving them; set by the panel. True
    // when there was one.
    std::function<bool()> cancelRowDrag = [] { return false; };

    // The system clipboard's text, set by the window; without it (tests) copy and
    // paste stay inside the app. publishedSvg is what Copy last put there.
    std::function<std::string()> readSystemClipboard;
    std::function<void(const std::string&)> writeSystemClipboard;
    std::string publishedSvg;
    std::function<bool(const raster::Image&)> writeSystemImage; // Copy as Image

    // Rulers, guides and the grid (View menu). The grid spacing is in document units.
    // These are saved between runs (state/preferences.hpp). A guide being
    // dragged (a new one from a ruler, or an old one) is held here until release.
    // Files opened or saved lately, newest first (File menu).
    std::vector<std::string> recentFiles;

    bool showRulers = true;
    bool showGuides = true;
    bool showGrid = false;
    bool snapEnabled = true; // the pointer snaps to guides, the grid, edges, centers and anchors
    double gridSpacing = 10;

    // The keyboard shortcuts (saved between runs), and the dialog that edits them:
    // the command waiting for a key, and the last thing it has to say.
    KeyMap keys;
    std::string recordingCommand;
    std::string shortcutMessage;

    // Edit > Preferences. Lengths are in document units whatever `units` shows.
    static constexpr double kMinNudge = 0.01, kMaxNudge = 1000, kMinGridSpacing = 1, kMaxGridSpacing = 10000;
    LengthUnit units = LengthUnit::Px;
    double nudgeDistance = 1;  // one arrow press
    bool scaleStrokes = false; // scaling a shape scales its stroke too
    bool previewBounds = false; // boxes (selection, Transform, Align, snapping) include strokes
    void setUnits(LengthUnit u)
    {
        units = u;
        ++guideRevision; // the rulers
    }
    void setGridSpacing(double spacing)
    {
        gridSpacing = spacing;
        ++guideRevision;
    }
    struct GuideDrag
    {
        bool active = false;
        int index = -1;       // which guide, or -1 for a new one
        bool vertical = false;
        double pos = 0;       // where it is now, document units
        bool overRuler = false; // released there, it is taken away
    } guideDrag;
    unsigned guideRevision = 0; // moves with the drag, so the canvas repaints
    // Anything that changes what the rulers, guides or grid look like.
    unsigned viewAidsStamp() const
    {
        return (showRulers ? 1u : 0u) | (showGuides ? 2u : 0u) | (showGrid ? 4u : 0u) | (snapEnabled ? 1u << 20 : 0u) | (previewBounds ? 1u << 31 : 0u) |
               (static_cast<unsigned>(gridSpacing) << 3) | (guideRevision << 12);
    }

    // The Transform panel: which of the nine points of the selection the fields
    // measure at, whether width and height keep their proportions, and a counter that
    // moves when the point changes (the fields then show other numbers).
    xform::Ref transformRef = xform::Ref::Center;
    bool transformLinked = false;
    unsigned transformRevision = 0;

    // Transform Again, and the transform dialogs: which one is open, and what was
    // last entered in them. Angles are degrees, clockwise; scales are percent.
    std::optional<xform::Repeat> lastTransform;
    enum class TransformCommand
    {
        Move,
        Rotate,
        Scale,
        Reflect,
        Shear,
        Each,
    } transformCommand = TransformCommand::Move;
    struct TransformValues
    {
        double moveX = 0, moveY = 0, rotate = 0, scaleX = 100, scaleY = 100, reflectAxis = 90, shear = 0, shearAxis = 0;
        xform::Each each;
    } transformValues;

    // The popups and dialogs. Read them through overlays(); open and close the
    // color picker and the New dialog with openOverlay / closeOverlay. (The
    // "Save changes?" question is driven by AppState::guard, see overlays.hpp.)
    const Overlays& overlays() const { return overlays_; }
    void openOverlay(Overlay o)
    {
        if (o != Overlay::ConfirmSave)
            overlays_.open(o);
    }
    void closeOverlay(Overlay o)
    {
        if (o != Overlay::ConfirmSave)
            overlays_.close(o);
    }

    // Where the pointer is over the canvas, in the canvas's own coordinates (what
    // the pointer events report), or nothing when it is elsewhere. Stored this
    // way, not as a document point, so the shown position stays right while the
    // view zooms or scrolls under a still pointer. Hover is not part of the
    // picture or the view: it has no revision and never repaints the canvas.
    void setHover(double x, double y)
    {
        hoverX_ = x;
        hoverY_ = y;
        hoverValid_ = true;
    }
    void clearHover() { hoverValid_ = false; }
    bool hoverValid() const { return hoverValid_; }
    double hoverX() const { return hoverX_; }
    double hoverY() const { return hoverY_; }

protected:
    Overlays overlays_; // AppState also writes ConfirmSave here

private:
    double hoverX_ = 0, hoverY_ = 0;
    bool hoverValid_ = false;
};
