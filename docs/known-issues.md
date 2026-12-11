# Known issues

Anything that behaves oddly or is missing on purpose.

| Issue | Why | Plan |
|---|---|---|
| The whole canvas repaints on every change, however small. | Repaint is decided by comparing revision counters (rule 19); there is no per-region damage tracking yet. Fine for documents of a few thousand shapes. | Track a changed box per edit (shape bounds before and after) and use liteui's retained canvas. |
| There is no clipping to the page: shapes outside it are drawn on the pasteboard, and the SVG export crops them with the `viewBox`. | Matches Illustrator's artboard behavior. | None; this is intended. |
| You cannot scroll far outside the page, so a shape moved well away from it is hard to reach again. | The view's scroll range is the page plus a margin. | A scroll range that includes all shapes. |
| Stroke width does not scale when you scale a shape with the Selection tool. | Matches Illustrator's default ("Scale Strokes & Effects" off). | An option. |
| Select All followed by a scale uses the box of the paths, not of their strokes, so thick strokes poke outside the box. | Boxes are geometry only. | Optional "preview bounds". |
| Group is flat: shapes keep their place in the drawing order, so a group's members can be interleaved with other shapes. There are no nested groups and no Enter-group isolation mode. | A group is a number on each shape (see the file format). | Real group nodes with children. |
| Copy and Paste use LiteVector's own clipboard, not the system's, so you cannot paste into another program. | There is no vector clipboard format both sides agree on. | Paste SVG text. |
| The arrow-key nudge is one undo step per key press. | Each press is its own command. | Merge presses that come close together. |
| The polygon and star tools have a fixed number of sides/points (6 and 5). | No tool options yet. | A tool-options bar. |
| The color picker edits opaque colors only; the alpha channel is not editable (use Opacity). | The picker has no alpha slider. | Alpha slider. |
