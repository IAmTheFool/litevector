# Known issues

Anything that behaves oddly or is missing on purpose.

| Issue | Why | Plan |
|---|---|---|
| On a large drawing, editing most of it and the sharp repaint after a zoom take about 100 ms. On Linux so does every pan and zoom step. | Windows keeps the drawn pixels for a pan and a zoom; a small edit repaints its area only. See [performance.md](performance.md). | Cache geometry per shape; shift and stretch pixels in the OpenGL backend too ([canvas-cache.md](canvas-cache.md)). |
| There is no clipping to the page: shapes outside it are drawn on the pasteboard, and the SVG export crops them with the `viewBox`. | Matches Illustrator's artboard behavior. | None; this is intended. |
| A clipping mask's own stroke and fill are not drawn. | The same as Illustrator when a mask is made. | Allow painting the mask. |
| Ungroup drops the group's opacity; the shapes come out as solid as their own opacity says. | The opacity belongs to the group. The same in Illustrator. | None planned. |
| Many see-through or blended objects make the canvas slower to redraw. | Each is drawn into its own layer and copied back. On Windows only the group's box is copied; on Linux the whole layer is. | Limit the copy on Linux too. |
| A blend mode inside a clip group does not mix with what is outside the group. | The clip group is composited by itself, so that the canvas and SVG viewers agree. | Let clip groups pass blending through. |
| Beyond about 100,000 units from the origin, art is drawn a fraction of a pixel off at high zoom, and further out it gets worse. The document itself stays exact. | The canvas draws in 32-bit floats. | Draw relative to a point near the view. |
| With preview bounds on, the Move, Rotate, Scale, Reflect, Shear and Transform Each dialogs, and the Scale tool, still scale the paths, so the painted size can differ from the percentage by part of the stroke. | A stroke that keeps its width does not scale by a percentage. | None planned. |
| The arrow-key nudge is one undo step per key press. | Each press is its own command. | Merge presses that come close together. |
| In the Layers panel you cannot drag a row to reorder it or move an object to another layer; the Up and Down buttons only move within the same parent. | Step 2.1 did buttons only. | Drag and drop of rows. |
| In the headless software-GL test environment, an axis-aligned rectangle whose path does not start at its top left and run clockwise shows its outline but no fill (so a rectangle turned by exactly 90 degrees seems to vanish). Not seen on a real GPU yet: open `docs/fill-test.litevector`; if the three bottom/right rectangles are empty on your machine too, it is a liteui fill bug. | liteui fills paths on the GPU with a stencil technique. | Check on real hardware, then fix in liteui. |
| Emoji that exist only as color pictures are invisible in text. | Text is drawn from outlines, and they have none. | Draw color glyphs as images. |
| On Linux, input methods that compose (and dead keys) do not work on canvas text; plain keyboard layouts do. | liteui has no text-input protocol support. | Add `text-input-v3` to liteui. |
| The Selection tool picks a text only on the letters' ink, not between them. | A text is picked like any compound path. | Pick by the layout box. |
| Scaling a text does not change the size shown in the bar. | The scale is kept in the placement. | Show the effective size. |
| Text in a shape is left aligned, one stretch per line; a shape with a hole or two arms uses only the widest. | No paragraph settings yet. | Add alignment and several stretches per line. |
| For text on a path, the selection box and the bounds cover the path, not the letters. | Bounds come from the shape's own paths. | Use the letters for bounds. |
| Pathfinder, Outline Stroke and the other path operations act on a frame text's path, not its letters. | The letters are not the shape's paths. | Use Create Outlines first. |
| Where the text starts on a path is set by the first click and cannot be dragged. | No handle for it yet. | Add a start handle. |
| PDF export is RGB only, with no bleed or crop marks. | Documents have no CMYK colors or bleed setting. | Decide if print work needs them. |

## Linux: crash at start on a 2x display (liteui)

Seen under Weston with `--scale=2`: `setCursor` uses `cursorSurface_` before it exists
(`third_party/liteui/liteui.hpp`, reached from `outputDone` in the constructor), and the
app segfaults. Returning early while the surface is null stopped the crash there.
Not fixed here.
