# Roadmap

What is done and what comes next. Each phase ends with a working, tested app; a step is one commit with all tests passing. Rules for changing the code are in [architecture.md](architecture.md); behavior that is missing on purpose is in [known-issues.md](known-issues.md).

## Done

- Pen, rectangle, ellipse, line, polygon, star, Selection, Direct Selection and Hand tools
- Fill, stroke, width, cap, join and opacity
- Group, arrange, align, flip, rotate 90°, close path, clipboard, duplicate, nudge
- Outline view, zoom, pan, scrollbars
- Undo and redo, one step per gesture
- Save and open `.litevector` (version 1), SVG export, drop a file to open it

## Next

| Phase | Goal | Status |
|---|---|---|
| 0 | Clean base: commit liteui, verify Windows, split large files, fix docs, fix two selection gaps | In progress |
| 1 | Document model (new tree): layers, nested groups, compound paths, artboard list, file format rewritten in place (no v2 until a first release) | Done |
| 2 | Layers panel, show/hide and lock, isolation mode, compound path commands | Done |
| 3 | Precision: tool options, transform panel, rulers and guides, snapping, rotate/scale/reflect/shear | Done |
| 4 | Path editing: add/delete/convert anchors, join, scissors, pencil, simplify, offset | Done |
| 5 | Appearance: dashes, alpha, gradients, eyedropper, swatches, blend modes, clipping masks | Done |
| 6 | Boolean engine: our own, on cubic paths | In progress (6.1 to 6.5 done; 6.6 delivered, waiting for checks) |
| 7 | Boolean features: unite, subtract, intersect, exclude, Pathfinder, outline stroke, Shape Builder | Not started |
| 8 | Text: glyph outlines, point and area text, text on a path, Create Outlines | Not started |
| 9 | Import and export: SVG import, PNG, multiple artboards, PDF | Not started |
| 10 | Speed and polish: culling, autosave, system clipboard, installers | Not started |

Phase 1 comes before the features on purpose: layers, holes, text and boolean results all need the new document model, and it is cheapest to change while the code is small.

Update the status column when a phase starts and when it ends.
