# Known issues

Anything that behaves oddly or is missing on purpose.

| Issue | Why | Plan |
|---|---|---|
| The whole canvas repaints on every change, however small. | Repaint is decided by comparing revision counters (rule 19); there is no per-region damage tracking yet. Slow for large ones: see [performance.md](performance.md). | Track a changed box per edit (shape bounds before and after) and use liteui's retained canvas. |
| There is no clipping to the page: shapes outside it are drawn on the pasteboard, and the SVG export crops them with the `viewBox`. | Matches Illustrator's artboard behavior. | None; this is intended. |
| The selection box, Align and snapping use the full bounds of a clip group, including what the mask cuts away. | Bounds are taken from every path. | Use the mask's bounds for a clip group. |
| A clipping mask's own stroke and fill are not drawn. | The same as Illustrator when a mask is made. | Allow painting the mask. |
| Ungroup drops the group's opacity; the shapes come out as solid as their own opacity says. | The opacity belongs to the group. The same in Illustrator. | None planned. |
| Many see-through or blended objects make the canvas slower to redraw. | Each is drawn into its own window-sized layer and copied back. | Limit the copy to the group's bounds. |
| A blend mode inside a clip group does not mix with what is outside the group. | The clip group is composited by itself, so that the canvas and SVG viewers agree. | Let clip groups pass blending through. |
| You cannot scroll far outside the page, so a shape moved well away from it is hard to reach again. | The view's scroll range is the page plus a margin. | A scroll range that includes all shapes. |
| Stroke width does not scale when you scale a shape with the Selection tool. | Matches Illustrator's default ("Scale Strokes & Effects" off). | An option. |
| Select All followed by a scale uses the box of the paths, not of their strokes, so thick strokes poke outside the box. | Boxes are geometry only. | Optional "preview bounds". |
| Copy and Paste use LiteVector's own clipboard, not the system's, so you cannot paste into another program. | There is no vector clipboard format both sides agree on. | Paste SVG text. |
| The arrow-key nudge is one undo step per key press. | Each press is its own command. | Merge presses that come close together. |
| The polygon and star tools have a fixed number of sides/points (6 and 5). | No tool options yet. | A tool-options bar. |
| The color picker edits opaque colors only; the alpha channel is not editable (use Opacity). | The picker has no alpha slider. | Alpha slider. |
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
