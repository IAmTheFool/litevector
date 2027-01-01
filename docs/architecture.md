# Architecture

How LiteVector is put together and the rules that keep it that way. For one entry per file see [headers.md](headers.md); for the tests see [testing.md](testing.md); for the saved format see [file-format.md](file-format.md).

LiteVector is built the same way as its sibling LitePaint (same layering, same widget library, same test setup); the difference is the document: LitePaint stores pixels-as-strokes, LiteVector stores **paths**.

## Layout

```
src/
├── main.cpp          the entry point (opens the file named on the command line, if any)
├── liteui_impl.cpp   compiles liteui's implementation: the one place that defines LITEUI_IMPLEMENTATION
├── app/              App: wires the state, the root view and the window together
├── ui/               everything that touches liteui widgets
│   ├── panels/       one class per screen region or overlay (bars, tool strip, canvas, color popup,
│   │                 dialogs); members of RootView. The canvas is seven files: canvas_panel (view setup, drop), canvas_pointer (pointer handling),
│   │                 canvas_paint (backdrop, page, scrollbars), shape_paint (one shape),
│   │                 canvas_overlay (the tool's marquee, paths and marks),
│   │                 selection_overlay (selection, anchors, handles), page_geometry
│   ├── text/         the GlyphOutliner that asks liteui for font outlines
│   ├── widgets/      reusable widgets, as plain functions returning a View (fill/stroke widget,
│   │                 slider, swatch, toggle button, tool icons, menus)
│   ├── file_commands.hpp, save_flow.hpp   the file commands (menus, shortcuts and dialog share them)
│   └── root_view.hpp, window_bindings.hpp, app_menus.hpp, color_convert.hpp,
│       damage_poller.hpp   the once-per-frame "has my picture gone stale?" checks (rule 19)
├── state/            AppState and the parts it is made of (DocumentSession, ToolState, UiState,
│                     PendingAction), which overlays are open (Overlays), status bar text, style
│                     editing, the Edit/Object commands, file jobs; never includes liteui.hpp
├── core/             pure logic, never includes liteui.hpp
│   ├── text/         the GlyphOutliner interface and the builder that turns font outlines into Paths
│   ├── input/        command names, chords and the key map (keyboard shortcuts)
│   ├── units/        length units (px, pt, pc, mm, cm, in): only the UI converts
│   ├── color/        Rgba8 (core's own color), Hsv and hex text, ColorPicker, RecentColors
│   ├── geometry/     Point, Bounds, Affine, cubic Béziers, the shape builders (rect, ellipse, polygon, star)
│   ├── document/     Path/Anchor, Shape and ShapeStyle, the node tree (node, Document, validate),
│   │                 Drawing (shapes, page size, edit sessions, revision), History and its commands
│   │                 (commands, structure_commands, structure_ops), Selection, scope (what can be picked, selection units),
│   │                 EditScope (isolation root, active layer), hit testing, page presets
│   ├── ops/          operations on the selection: anchors, join and cut, arrange/group/flip/rotate, clipboard, align
│   ├── style/        defaults, palette, slider maths, ColorTarget
│   ├── tools/        the Tool interface, Select, Direct Select, Pen, Rect, Ellipse, Line, Polygon,
│   │                 Star, Rotate/Scale/Reflect/Shear, Anchor Point, Scissors, Pencil, Shape Builder, Text, Hand, the tool registry (one table row per tool), ToolSet
│   ├── raster/       the artboard as pixels, for PNG export: coverage, strokes, blend modes (no window)
│   ├── workspace/    the panel table, the dock layout and where its parts are
│   ├── viewport/     Viewport (zoom, scroll, pan) and the scrollbar geometry it uses
│   └── notice/       short-lived messages
├── io/               .litevector format, SVG import and export, PDF export, file names, number text (core only)
└── workers/          WorkerPool: background threads, jobs finish on the UI thread (standard library only)
tests/                Catch2 tests, one .inc file per domain in cases/
docs/                 this file, headers.md, testing.md, performance.md, roadmap.md, plan-part1.md, file-format.md, known-issues.md, manual-tests.md
packaging/            icons, the Linux .desktop file, the Windows installer script
tools/                gen_headers.py: regenerates docs/headers.md
third_party/liteui/   liteui.hpp, its CMake wrapper, vendored Wayland protocols
```

## The screen

```
┌ top bar ────────────────────────────────────────────────┐  36   File Edit Object Align View Tool | title (drag) | - [] x
├ appearance bar ─────────────────────────────────────────┤  52   fill/stroke widget, None, Swap, palette, notice / zoom
├ stroke bar ─────────────────────────────────────────────┤  44   Stroke slider, Opacity slider, Cap, Join
├ tool ┬──────────────────────────────────────────────────┤
│strip │  canvas  (fills the rest)                        │
│ 48   │                                                  │
├──────┴──────────────────────────────────────────────────┤
├ status bar ─────────────────────────────────────────────┤  28   title * size zoom shapes (selected) | cursor | hint
└─────────────────────────────────────────────────────────┘
overlays, absolute, above everything:  docked panels (1) < floating panels (10 and up) < dock drop marker (80) < menu backdrop (90) < menu dropdowns (100) < color popup (100, panel 101) < New dialog (150) < "Save changes?" (200)
```

## Where state lives

All state is in one `AppState`, which is made of parts that each own one kind of state (`DocumentSession`, `ToolState`, `UiState`, a `PendingAction`) plus the `Viewport`. Nothing else owns anything that outlives an event, except the canvas's interaction state (which pointer is in a gesture, whether Space is held) and the popups' own scratch state (the picker's HSV, the dialog's text fields).

| State | Where | Notes |
|---|---|---|
| The picture, page size, undo/redo | `Drawing` | the `Document` (a tree of layers, groups and shapes; `shapes()` lists the shapes bottom first), page size and a command history; `revision()` changes on every edit |
| What is selected | `DocumentSession::selection` (a `Selection`) | shape ids, and anchor refs for the Direct Selection tool; **not** in the undo history; `revision()` changes on every real change |
| Zoom, scroll, drag | `Viewport` | `revision()` changes on every view change |
| The look new shapes get | `ToolState::style` (a `ShapeStyle`) | while something is selected it mirrors the first selected shape (`styleedit::syncFromSelection`) |
| Which color the palette changes | `ToolState::target` | fill or stroke: the front square of the fill/stroke widget |
| Selected tool, tool objects | `ToolState`: `activeTool`, `tools` | tools keep their own preview between events (the Pen keeps its open path) |
| Recent colors | `ToolState::recentColors` | filled when a color is applied (once per picker drag) |
| Clipboard | `ToolState::clipboard` | LiteVector's own; survives New and Open |
| Outline view | `UiState::outlineMode` | a view setting, not part of the document; tools see it as `ToolContext::outlineView`, and picking then uses `HitMode::Outline` (path lines only) |
| Document title, path | `DocumentSession`: `title`, `currentPath` | the path is empty until the first save or open, and after New |
| Unsaved changes | `DocumentSession`: `savedRevision`, `dirty()` | dirty = the drawing's revision moved on since the last save or open |
| A question waiting for an answer | `AppState::guard()` / `PendingAction` | New, Open, drops and closing wait here while "Save changes?" is up |
| Popups and dialogs | `UiState::overlays()` (an `Overlays` set) | which overlays are open, how often each was opened, and which is on top |
| Pointer over the canvas | `UiState::setHover()` | canvas-local coordinates; no revision, never repaints |

The document is a tree of layers, groups and shapes (rule 24); the design and the reasons are in [document-model.md](document-model.md). Phase 1 of `roadmap.md` builds on it.

## Rules

1. Dependencies point one way: `main → app → ui → state → core`. `io` and `workers` depend on `core` only and not on each other; `state` may use both (it is where a job such as "write this file" is put together from them); `ui` and `app` may use them too. `workers` never includes `liteui.hpp` either. `core/`, `workers/`, `io/` and `state/` never include `liteui.hpp`. A file in a layer includes only layers below it (and its own), and `tests/cases/layering.inc` fails the build's tests if one does not.

2. `core/` and `io/` never include `liteui.hpp`, so they stay testable without a window.

3. Organize by domain (`core/viewport/`, `core/document/`), not by type. No `utils/` folder.

4. One `AppState`, one `App`. Panels receive state by reference and never own global state.

5. Modules start header-only (`.hpp`, everything defined in-class or `inline`), and `src/` is the include root: `#include "ui/widgets/button.hpp"`. When a header passes 300 lines, split it by responsibility (state apart from stateless arithmetic or drawing, as `zoom_view.hpp` / `view_geometry.hpp` and `color_popup.hpp` / `ui/widgets/color_picker_paint.hpp` were) and, when it helps, move definitions into a `.cpp` beside it; any `.cpp` under `src/` is picked up by the CMake glob. **The limit is enforced:** `tests/cases/layering.inc` fails when a file under `src/` is longer than 300 lines. `core/viewport/view_geometry.cpp` is the first `.cpp` under `core/`, so `litevector_core` is a real static library.

6. `#define LITEUI_IMPLEMENTATION` appears in exactly one `.cpp`, `liteui_impl.cpp`, and that file includes nothing of the app. Everything else (`main.cpp` and every header it pulls in) sees only liteui's declarations, so editing the app does not recompile the library's ~19,000 lines and editing the library does not recompile the app. Build options that change liteui's behavior (`LITEUI_CANVAS_GL`) are compile definitions of the `liteui` target, so every translation unit sees the same ones.

7. UI changes the app through named operations (`drawing.addShape()`, `drawing.beginEdit()`, `selops::group()`, `styleedit::setStrokeWidth()`, `state.undo()`, `state.selectTool()`, `state.openFile()`), never by editing core data structures field by field, and never through globals.

8. Repaint is driven by revision counters (`Drawing::revision()`, `Selection::revision()`, `Viewport::revision()`, `ToolSet::previewRevision()`): the canvas compares them with `!=` in the check it registers with the `DamagePoller` (rule 19), once per frame. Handlers never set a dirty flag. The one exception is the hover position, which has no revision on purpose: the status bar reads it live, so moving the mouse never repaints the canvas.

9. liteui copies a `View` when it is added to a parent, so widgets are functions returning a `View`, not classes. A class (and `= delete` copy) is only for objects whose lambdas capture `this`: `RootView`, the panels, the popup and the dialogs.

10. Any `static_assert` tying a core constant to liteui (e.g. `kScrollbarSize == kScrollbarThickness`) lives in `ui/`, not `core/`.

11. **Tools.** A tool is a class in `core/tools/` that turns pointer events into changes of the document. The canvas converts each event to document units, builds a `ToolContext` (drawing, selection, the current style, the `EditScope`, `pxScale`, whether outline view is on) and calls the tool. A tool changes the document only through `Drawing`'s named operations (`addShape`, `beginEdit` / `editShape` / `commitEdit`, `replaceShapes`, ...) and the selection through `Selection`, and keeps no liteui types. A whole gesture (`pointerDown`, moves, then `pointerUp` or `cancel`) goes to the tool that got the press, even if the selected tool changes in the middle. Between gestures the canvas sends `hover()` (the Pen's line to the pointer). `finish()` ends what a tool has half done (Enter, or another tool being chosen: `AppState::selectTool` calls it). A tool shows what it is doing through `overlay()` (pure data: a preview shape, anchors, handle lines, a marquee) and `previewRevision()`; the canvas paints it. A tool that only moves the view (Hand) says so through `pansView()` and never receives events. Screen distances (hit tolerance, drag threshold) are measured in screen units and converted with `ctx.docDistance()`, so they feel the same at any zoom. A tool picks through `ctx.hit()` and `ctx.pickable()` (never `hitShape` or a loop over the shapes by itself), so hidden and locked shapes and everything outside the isolation root are skipped the same way everywhere, and a tool that makes shapes puts them where `ctx.insertParent()` says, or makes nothing when it says 0.

12. **A path is the only geometry.** Every shape is one or more `Path`s (`Shape::subpaths`: anchors with Bézier handles, open or closed; a donut is two) with a `ShapeFillRule`, plus a `ShapeStyle`: a rectangle is four corner anchors, an ellipse four smooth ones with the circle constant, a line two, a star ten. So selection, hit testing, transforms, the file format, the SVG export and the renderer have nothing to special-case. Handles are stored as **offsets** from their anchor, so moving an anchor moves its handles for free and a transform applies its linear part to them (`Affine::applyVector`). Flattening (`flatten`) happens only to measure or hit-test, never in the stored points. Anything new (text, gradients, boolean operations) must reduce to paths or be added here on purpose, in this file, not as a second primitive on the side. **Four things draw a document**, all from `paintSteps`: the canvas (`ui/panels/canvas_paint.hpp`), the SVG export (`io/svg_export.hpp`), the PDF export (`io/pdf/`) and the PNG rasterizer (`core/raster/`). A change to how something looks goes into all four.

13. **Anything that can throw work away goes through `AppState::guard()`.** New, Open, a file drop and closing the window call it; it asks "Save changes?" first when `dirty()`, and runs the action at once otherwise. The file commands (`ui/file_commands.hpp`) are shared by the buttons, the shortcuts and the dialog so they cannot drift apart.

14. **The viewport follows the drawing's page size.** Whatever replaces the page (`newDocument`, `openFile`) calls `syncViewportToDrawing()`; the canvas never assumes a size. Undo and redo can change the page size too (a Resize step), so the UI calls `state.undo()` / `state.redo()`, which re-sync the viewport, and never `drawing.undo()` directly.

15. **Overlays.** A popup or dialog is a full-window `Position::Absolute` view added last to the root, shown while it is open in `state.overlays()`, read through a live `Style::display`. It swallows presses and the wheel (so nothing underneath reacts) and, for a popup, closes on a press outside its panel. **liteui's `zIndex` is global, not per parent:** every absolute view in the tree is one layer in a single list sorted by `zIndex`, used for painting and for hit-testing alike, and the topmost layer with a handler under the pointer wins. Two consequences: an absolute view nested inside an overlay needs a *higher* `zIndex` than the overlay, or the overlay would sit on top of it and take its presses; and a dialog's panel is simpler as an ordinary child of its overlay (the confirm and New dialogs do this) than as a second absolute view (the color popup, whose panel is at 101 over its overlay at 100). Overlay `zIndex` values: 100/101, 150, 200. **Overlays can stack** (closing the window while the New dialog is open puts the "Save changes?" question over it), so `Overlays` is a set with a fixed priority, not a single value: the order of `enum class Overlay` (`state/overlays.hpp`) is the priority, and it must match the `zIndex` order. What Escape closes (`AppState::dismissTopOverlay()`: the overlay on top), and whether the tool and file shortcuts may run (`overlays().any()`, `overlays().dialogOpen()`), are decided there, in `state/`, never by a panel or by `window_bindings.hpp` looking at flags.

16. **Changing the file format.** Until the first public release there are no users and no old files, so a change overwrites the format: keep the magic word `LITEVECTOR1`, change the reader, the writer, `file-format.md` and the golden tests together, and nothing else. From the first release a change must raise `kCurrentVersion`, add a "which version has what" function and nothing else to the versions before it, keep the reader for every older version, and add golden tests for each; never write "is this the current version" in the reader. The writer is atomic (temporary file, then rename) and writes numbers that read back exactly. **Numbers in files go through `io/text_numbers.hpp`** (`std::to_chars` / `std::from_chars`), never through `<<` and `>>`, which follow the stream's locale. The reader is strict, and the file must be exactly what its counts say (see `file-format.md`); a file is either refused with the open document untouched, or read into a drawing that writes and reads back unchanged. The SVG export uses the same number code, so it is the same on every machine.

17. **Every edit of the document is a command, and one user action is one undo step.** An edit is a `Command` (`core/document/history.hpp`: `apply()` and `revert()`; the concrete ones are in `commands.hpp`), run through `Drawing`. A command keeps what it removed and what it needs to undo itself, and `revert()` must leave the document exactly as it was. An edit that needs several commands (grouping: insert a group, move the members into it) is one `CompositeCommand`, so it is one step. Nodes are named by a stable **id** (`NodeId`), never by position, so a command, the selection and a tool can all refer to a shape while others are added, removed and reordered; undoing a removal brings nodes back with the ids they had. **A drag is an edit session**: `beginEdit(ids)` remembers the shapes as they are, `editShape()` replaces them as often as the pointer moves (the canvas shows the result live), `commitEdit()` records ONE `ModifyShapesCommand` holding both versions, `cancelEdit()` puts the shapes back. While a session is open there is nothing to undo (`canUndo()` is false) and any other operation commits it first. Tools compute each live position from the shape **as it was at `beginEdit`** (`editStart()`), never from the previous frame, so rounding does not accumulate. Any edit discards the redo steps, and `History` keeps at most `History::kMaxSteps` (1000) undo steps. Replacing the whole document (`setDocument`, `reset`) starts a fresh history. `Drawing` owns its commands, so it moves but cannot be copied.

18. **Background work.** A worker thread never touches the document, the view, the notice or any `AppState` part. It is handed a copy (`Drawing::snapshot()`, a path) and returns a value; everything that uses the result runs as a *completion* on the UI thread, when the App's wake handler calls `state.background.pump()`. A completion first checks that the document is still the one the job was started for (`DocumentSession::generation()`, `Drawing::revision()`): a save marks the *snapshot's* revision as saved (`markSavedAt`), so edits made meanwhile stay unsaved, and an open whose document changed meanwhile is discarded (`JobResult::Discarded`), never written over the user's work. One file job runs at a time (`BackgroundState`). The "Save changes?" flow continues only from the completion of a save that succeeded. `App` declares its `WorkerPool` **last**, so it is joined first: liteui requires every thread that can call `wake()` to be gone before the window is destroyed. With no pool installed (the unit tests) a job runs to the end inside the call, which is how the async operations are checked against the plain ones.

19. **Repaint is by revision.** The canvas gives liteui a `CanvasDamage` from the `DamagePoller` (`ui/damage_poller.hpp`) through `View::canvasDamage`. `watch(fn)` says only *whether* a canvas is stale: `fn` returns true and the poller invalidates the whole canvas. `App` owns one poller (declared before `rootView_` and `ui_`) and runs `poll()` from `ui_.setPollHandler`, once per frame, before liteui reads any source. The main canvas compares one `Stamp` of the drawing's, the selection's, the viewport's and the tools' revisions plus the active tool, outline mode and the drop highlight with what its last paint showed. So a new kind of state that changes how the canvas looks must either bump one of those revisions or be added to the stamp, and nothing else is needed. A repaint may be too big, never too small. The artwork canvas reports the changed area through `DamagePoller::track()`, and a pan as `CanvasDamage::scroll()`: its pixels are kept and only the strips coming into view are painted, so whatever it paints must move rigidly with the page, by whole device pixels. A zoom is a `CanvasDamage::preview()`, the painted picture stretched, until it stops (`ui/panels/artwork_repaint.hpp`).

20. **The selection is state, not history.** `Selection` holds node ids (shapes and groups, never the root or a layer) and anchor refs, is not undone, and is pruned (`Selection::prune`) after anything that can remove nodes or anchors under it: `AppState::undo()` / `redo()` do it, and so do the operations that delete. **A selected group is one thing.** A click selects `selectionUnit(doc, shape, isolationRoot)` (`core/document/scope.hpp`): the outermost group the shape is in, or the shape itself, and inside an isolated group the child of it that holds the shape. Operations that work on the tree (group, ungroup, arrange, copy, delete) take the selected nodes; those that need geometry (move, transform, style, align, bounds) ask `shapeIds()` or `units()`, which expand groups to their editable shapes in drawing order. Never read `has(shapeId)` to mean "this shape is selected": it is true for the node itself only, and `covers()` says whether a group above it is. A shape that is hidden or locked, itself or through a parent (`isEditable`), cannot be picked, copied or moved; prune drops it. The Direct Selection tool works on shapes and anchors, so a press first replaces a selected group by its shapes. The shapes a tool creates become the selection. **`EditScope`** (`core/document/edit_scope.hpp`: the isolation root and the active layer) is session state next to the selection, in `DocumentSession`, checked against the document at every use and pruned with the selection (`DocumentSession::pruneToDocument`); `enter()` and `leave()` are how a tool or command changes it.
21. **The style follows the selection, and a drag in a style control is one undo step.** A tool that picks a look (the Eyedropper) hands it to `ToolContext::adoptStyle`, so `core/` never calls up into `state/`. `styleedit` (`state/style_editing.hpp`) is the one way to change a look: every setter changes the style new shapes get and each selected shape, as one step. A slider or the color picker's square wraps its drag in `beginGesture()` / `endGesture()` so a whole drag is one step. While something is selected and no gesture is open, `syncFromSelection()` (run once per frame from the poll handler) copies the first selected shape's style into `ToolState::style`, so the controls always describe what is selected.

22. **Core type names must not collide with liteui's global names.** `ui/` files include both, and liteui defines `Style`, `Align`, `LineCap` and `LineJoin` at global scope; core's are `ShapeStyle`, `Alignment`, `StrokeCap` and `StrokeJoin` for that reason, and `ui/panels/shape_paint.hpp` is the one place that maps them. The unit tests cannot catch a collision (they do not include liteui), only compiling `ui/` does. Check a new core type name against `third_party/liteui/liteui.hpp`.

23. **Geometry is `double`, drawing is `float`.** Points, bounds, transforms, Béziers, hit testing, tools and the viewport use `double`. `ui/` narrows with `toF()` (`ui/to_float.hpp`) at the call into liteui and nowhere earlier. Paint values (stroke width, opacity, colors) are still `float`.

24. **The document is a tree, held as a table.** `Document` (`core/document/document.hpp`) is `unordered_map<NodeId, Node>`: each `Node` lists its children by id, bottom first, and holds a `Root`, `Layer`, `Group` or `Shape` (`node.hpp`). The rules, which `validateDocument()` (`document_check.hpp`) checks and `document_tree.inc` runs after every step: the root holds only layers, a layer holds layers, groups and shapes, a group holds groups and shapes, a shape holds nothing (`canContain` is the one place that is written); a group is never empty (taking its last shape takes it too); the tree is at most `kMaxDepth` (64) levels deep; there is always one layer and one artboard; a shape's own `id` equals its node's; no node has a transform (moving a shape changes its anchors, rule 12). Names are at most `kMaxNameBytes` with no control characters. Ids are handed out by `Drawing` and never reused while a document is open.
25. **Walk the tree, never the table.** The table has no order. The drawing order is the depth-first walk (`walkNodes`, `allShapes`), bottom to top: `Drawing::shapes()` is that list, and painting and hit testing use it. A `Subtree` is a plain copy of part of the tree (without ids, or with them for undo), and is what the clipboard, the file reader and `RemoveNodesCommand` hold. Structural edits (group, ungroup, arrange, delete) are planned in `structure_ops.hpp` as a command and run by `Drawing`; they take node ids (a group in the list is one thing that moves whole), skip what is hidden or locked, and remove the groups they leave empty (`emptiedGroups`; delete uses `coverRoots` for the same).

## Boolean engine

**Decision (2026-12-27):** write our own. flbool was rejected as too new and too little used (version 0.1). Clipper2 works on polygons only, so curves would be lost. Skia PathOps is mature, but we prefer no dependency.

- Lives in `core/geometry/boolean/`, using `Path` and `double`. Callers see one header: paths, fill rules and an operation in; paths or a failure out.
- Steps: intersect, split into edges that meet only at shared vertices, compute winding, keep the boundary edges, rebuild paths.
- Result curves are pieces of the input curves; nothing is flattened into the output.
- It must never hang or silently drop a shape: loops are bounded, and a failure leaves the document unchanged.
- Trust comes from tests: every result is checked against its inputs by winding number at sample points (plan 6.2 and 6.7).

## Adding things

| To add | Where | Also |
|--------|-------|------|
| Feature logic | `src/core/<domain>/` | test cases in `tests/cases/<domain>.inc` and one `#include` in `tests/litevectortests.cpp` |
| A dockable panel | `src/ui/panels/<name>.hpp`, as a member of `RootView`; a value in `PanelId` and **one row** in `kPanelInfos` (`core/workspace/panel_registry.hpp`); its view in the list `RootView` gives `DockView`, in the same order; its height in `DockView::heights` | a place in `DockLayout`'s usual arrangement; a `state/` field if it needs state; tests |
| A reusable widget | `src/ui/widgets/<name>.hpp`, a function returning `View` | follow `makeToggleButton`. A widget that repaints when something changes takes a `DamagePoller&` and sets `v.canvasDamage = damage.watch(...)` (rule 19) |
| A tool | a `Tool` subclass in `src/core/tools/`, a value in `enum class ToolId` (before `Count`), and **one row** in `kToolInfos` (`tool_registry.hpp`: id, name, letter, factory, group, and whether the letter takes Shift), and **one row** in `kCursorArt` (`core/tools/cursor_art.hpp`), in enum order | **one row** in `kToolIcons` (`ui/panels/tool_strip.hpp`) and its icon in `ui/widgets/tool_icons.hpp`, and a hint in `InfoBar::hintFor`. The tool strip, tooltip, letter shortcut and `ToolSet` come from the tables; the compiler rejects a missing or misordered row or a reused shortcut. A tool that joins a group makes the strip no taller. A shape tool derives from `ShapeTool` and only writes `make()` |
| An edit that changes the document | a `Command` in `src/core/document/commands.hpp` (or `structure_commands.hpp` for ones that change the shape of the tree) and a named operation on `Drawing` (or a function in `core/ops/`) that runs it through the history | cases in `tests/cases/history.inc` (after `apply`, `revert` and `apply` again the document must be identical), `drawing.inc` and `document_tree.inc`, which checks `validateDocument` after every step; see rules 17 and 24 |
| An Edit or Object command | a function in `src/state/edit_commands.hpp`, a menu item in `ui/app_menus.hpp` | a case in `tests/cases/edit_commands.inc`; the menu item's enabled test says when it has something to work on |
| A style property | a field in `ShapeStyle`, a setter in `state/style_editing.hpp`, a control in `ui/panels/stroke_bar.hpp` | the file format (rule 16), the SVG export, `shape_paint.hpp`, tests in `style.inc` and the golden file test |
| A popup or dialog | a panel class in `src/ui/panels/` that builds an absolute overlay | a value in `enum class Overlay` (`state/overlays.hpp`) at the place that matches its priority, a `zIndex` in the same order; mind rule 15. Cases in `tests/cases/overlays.inc` |
| What the status bar says about the state | `src/state/status_text.hpp`, a free function of the state | a case in `tests/cases/app_state.inc` |
| A kind of state | a field in the `state/` part that owns that kind (document, tools, ui); a new part only for a new kind | the part must not include `AppState` (it is tested alone in `tests/cases/state.inc`) |
| A guarded action (anything that may discard work) | call `state.guard(...)` | the question is shown by the existing confirm dialog |
| A file command | `src/ui/file_commands.hpp` | the menu item, the shortcut and the dialog call it |
| A shortcut | `src/ui/window_bindings.hpp` (or a menu item) | ignore it while a popup or dialog with text fields is open if it is a plain key |
| Settings / file I/O | `src/io/` | depends on `core/` only; see rule 16 |
| Background work | the generic machinery in `src/workers/`; the job itself in `src/state/` (see `state/file_jobs.hpp`) | rule 18; cases in `tests/cases/workers.inc` and `file_jobs.inc` |

Free functions defined in a header must be `inline`.

## Tests

Tests cover `core/`, `io/`, `workers/` and `state/`, because none of them include liteui. Any `.cpp` under those directories is compiled into both the app and the test executable, so it must not include `liteui.hpp`. The `src/ui/` headers have no unit tests: they are checked by compiling against `liteui.hpp` and by hand with `docs/manual-tests.md`. One thing outside `core/` has tests of its own: `tests/platform/glyph_outline_test.cpp` is a second executable that links liteui and checks the glyph outlines against the platform's fonts, without a window. Since the panels have no unit tests, logic that can be decided without a window (hit testing, handle maths, the tools, the style editing, the status text, the dirty tracking) lives in `core/` or `state/` and not in a panel.

## Checks

What the build and CI hold LiteVector's own code to (liteui and Catch2 are treated as system headers and never judged). Each is a CMake option or preset; see `CMakeLists.txt` and `CMakePresets.json`.

| Check | How to run it | What it catches |
|---|---|---|
| Strict warnings | on by default (`LITEVECTOR_WARNINGS`): `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wold-style-cast -Wdouble-promotion -Wformat=2 -Wimplicit-fallthrough -Wnon-virtual-dtor -Woverloaded-virtual` on GCC and Clang, `/W4` on MSVC | implicit narrowing, shadowing, C-style casts, hidden virtuals |
| Warnings as errors | `cmake --preset gcc-release-strict` (`LITEVECTOR_WERROR`) | the same, as a failing build. CI runs it as its own job |
| Sanitizers | `cmake --preset gcc-debug-asan` (`LITEVECTOR_SANITIZE`) | memory errors, leaks and undefined behavior in the unit tests (the app is not sanitized) |
| clang-tidy | `-DLITEVECTOR_CLANG_TIDY=ON` (config: `.clang-tidy`) | use after move, unchecked optionals, exceptions escaping, and the static analyzer's findings |
| Layering and size | the `[layering]` unit tests | an include that points up a layer, `liteui.hpp` in `core/`, `io/` or `state/`, a source file over 300 lines |

Keep new code at zero for all of them: a warning that is not worth fixing is a sign the warning, not the code, should change, and that is a decision for `CMakeLists.txt` or `.clang-tidy`, with a reason written next to it.
