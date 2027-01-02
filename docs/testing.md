# Testing

```
cmake --preset gcc-debug && cmake --build --preset gcc-debug
ctest --preset gcc-debug              # or run build/debug/litevector_test directly
ctest --preset gcc-debug -L tools     # one group, by tag
```

The tests are Catch2 cases, one `.inc` file per domain in `tests/cases/`, all included by `tests/litevectortests.cpp` (which also holds the shared helpers: `testRect`, `ToolRig`, `dragWith`, `clickWith`, `sameShapes`). They cover `core/`, `io/`, `workers/` and `state/`; nothing in them includes liteui, so no window is needed. The UI is covered by compiling against liteui and by [manual-tests.md](manual-tests.md).

A second executable, `litevector_glyph_test` (`tests/platform/`, tag `glyphs`), links liteui and checks real font outlines. It opens no window but needs an installed sans font.

| File | Tags | What it checks |
|---|---|---|
| `geometry.inc` | `geometry` `bounds` `affine` `bezier` | point and box arithmetic; transform composition and the rotation direction; Bézier evaluation, flattening within tolerance, exact curve bounds |
| `path.inc` | `path` | segment counts, handle offsets, flattening of open and closed paths, tight bounds, transforms (handles are vectors), inside tests, distance, marquee overlap |
| `shapes.inc` | `shapes` | the rectangle, ellipse (true Bézier circle), line, polygon and star builders, the 45° snap, box construction |
| `drawing.inc` | `drawing` `edit` `arrange` `group` `page` | ids, add/remove/clear and their undo, edit sessions (one step per drag, cancel, no-change), reordering, groups, page size, `setDocument`, snapshots, revisions |
| `history.inc` | `history` `commands` | every command's `revert` undoes its `apply` exactly; the step limit; move-only ownership |
| `selection.inc` | `selection` `anchors` | selecting by id, anchors, revisions, pruning |
| `hit_test.inc` | `hit` | topmost shape, fill vs stroke hits, anchors, handles of selected anchors, marquee overlap |
| `ops.inc` | `ops` `anchors` `clipboard` `align` | anchor editing, smooth/corner conversion, flip, rotate, group, close, delete anchors, arrange, copy/paste with groups, align |
| `tools.inc` | `tools` `shape` | the registry, the shape tools and their modifiers, previews, cancel, style at press time |
| `select_tools.inc` | `select` `direct` | click, Shift, marquee, move, scale, rotate, handle drags, one undo step per drag |
| `anchor_point_tool.inc` | `anchorpoint` | the nearest point on a curve, adding an anchor without changing the shape, deleting, converting, cancel |
| `path_editing.inc` | `pathops` `join` `scissors` `continue` | reversing, joining and cutting paths, the Scissors tool, continuing and joining with the Pen |
| `gradient.inc` | `gradient` | placing and transforming gradients, stops, styleedit, the Gradient tool, file and SVG |
| `dock.inc` | `dock` | the panel table, moving, hiding and saving panels, their places and drop targets |
| `tool_groups.inc` | `tools` `groups` `popup` `cursor` | tool groups and Shift shortcuts, popup rows and place, the right click's selection, the cursor pictures |
| `swatches.inc` | `swatch` `eyedropper` | swatches: undo, limit, gradients, the file section; the Eyedropper; the panel layout |
| `clip.inc` | `clip` `opacity` `blend` | clipping masks, group opacity and blend modes: make and release, picking, the slider, clipboard, file and SVG |
| `pencil_tool.inc` | `curvefit` `pencil` | fitting curves to a stroke, the Pencil tool |
| `outline.inc` | `simplify` `offset` | Simplify and Offset Path: geometry within a tolerance, the commands and their dialog state |
| `pen_tool.inc` | `pen` | corner and smooth anchors, closing, finishing, the preview |
| `style.inc` | `style` `styleedit` | defaults, slider maths, applying a style to the selection, gestures, syncing from the selection |
| `litevector_file.inc` | `io` `litevector` | the exact bytes, round trips, strict reading (versions, counts, flags, truncation at every length), atomic saving |
| `litevector_robust.inc` | `robust` | thousands of randomly damaged files never crash the reader and anything accepted round-trips |
| `svg.inc` | `svg` | the document structure, strokes, fills, opacity, curves, order, export |
| `app_state.inc`, `edit_commands.inc`, `state.inc`, `overlays.inc`, `file_jobs.inc` | `app` `edit` `state` `file_jobs` | tools and undo with the selection, the Edit and Object commands, dirty tracking, overlays, background file jobs |
| `viewport.inc`, `view_geometry.inc`, `page.inc`, `hsv.inc`, `text_numbers.inc`, `workers.inc` | | the view, color maths, page presets, number text, the worker pool (inherited from LitePaint, unchanged) |
| `text_outlines.inc` | `text` | font outline steps to paths: closing anchors, handles, smooth points, empty contours |
| `text_tool.inc` | `text` | typing, undo merging, caret and selection, font changes, moving against point edits, the file round trip |
| `text_frame.inc` | `text` | line breaking, shapes, text along a path, reflow and its undo, the `F` record |
| `text_create_outlines.inc` | `text` | Object > Create Outlines: letters, undo, place in the order, missing fonts |
| `layer_arrange.inc` | `layers` `drop` `merge` `flatten` `release` `search` `locate` `thumbnail` | drag and drop and its rules, Merge Down, Flatten, Release to Layers, the search, Locate, row pictures |
| `shape_tools.inc` | `shape` `corners` `pie` `live` | arc, spiral and grids, pie slices, per-corner rectangles, and that they reopen live |
| `layering.inc` | `layering` | include direction between layers, no liteui in `core/` `io/` `state/`, no file over 300 lines |

Speed is not tested; it is measured. `litevector_perf` and the paint log are described in [performance.md](performance.md). `cases/perf.inc` checks only the measuring tools.
