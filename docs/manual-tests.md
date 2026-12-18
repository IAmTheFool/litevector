# Manual tests

What the unit tests cannot see: drawing, input and layout. Run it after changing anything in `src/ui/`. About ten minutes.

**Start** `litevector` with no argument: an empty white page, Selection tool, white fill and dark stroke.

## Drawing
- [ ] Rectangle tool: drag makes a rectangle; it is selected afterwards (blue outline, eight handles with the Selection tool). `Shift` gives a square, `Alt` draws from the center; both follow the pointer while dragging.
- [ ] Ellipse, line (`Shift` 45°), polygon and star (`Shift` upright) draw and show a live preview. A tiny drag makes nothing.
- [ ] Pen: clicks make corners, click-drag makes a curve with symmetric handles, a line follows the pointer. Click the first anchor: the path closes. `Enter` finishes an open path. Switching tool also finishes it.
- [ ] One `Ctrl+Z` removes a whole shape or a whole path, however many clicks it took.

## Selecting and transforming
- [ ] Click selects the topmost shape; clicking an unfilled shape's middle selects nothing; `Shift`-click toggles; click on empty space deselects; the marquee selects what it touches.
- [ ] Drag moves; `Shift` keeps one axis. Corner and edge handles scale (`Shift` proportional, `Alt` from the center); dragging past the opposite side flips. Dragging just outside a corner rotates (`Shift`: 15° steps). Each is one undo step.
- [ ] Direct Selection: anchors show as hollow squares, a selected anchor is filled and shows its handles. Drag an anchor; drag a handle (the opposite handle of a smooth point turns with it; `Alt` breaks it); `Alt`-click an anchor turns it smooth/corner; `Delete` removes the selected anchors.

## Appearance
- [ ] The fill/stroke widget shows the selection's colors; clicking the back square brings it forward, clicking the front square opens the picker with the right color.
- [ ] A swatch recolors the selection (and what you draw next). `None` removes the fill or stroke; `Swap` swaps them; `X`, `Shift+X`, `/` do the same.
- [ ] Dragging in the picker's square or hue bar recolors live and is ONE undo step; "Recent" gets one entry per drag.
- [ ] The Stroke and Opacity sliders change the selection live; one undo per drag. `Cap` and `Join` change the ends and corners (use a thick line).

## Objects
- [ ] Group, Ungroup, the four Arrange items, the Align menu, Flip, Rotate 90°, Close Path, Duplicate, Copy/Cut/Paste, Paste in Place, Delete, Select All, Deselect. Items that need a selection are greyed without one.
- [ ] Arrow keys nudge by 1 (`Shift`: 10).

## View and files
- [ ] Wheel zooms about the pointer; scrollbars and middle/right-drag pan; `Space`+drag pans; `Ctrl+0` fits. View > Outline shows hairlines without fills.
- [ ] Outline view picks by line only: with View > Outline on, a click inside a filled shape selects nothing and a click on its edge selects it (also with the Direct Selection tool); a marquee entirely inside a filled shape selects nothing, one that crosses its edge does.
- [ ] A shape with fill and stroke both set to none (`/` twice) cannot be seen, but a click on its edge selects it; a visible shape under that edge is picked first.
- [ ] Save, Save As, Open round-trip a document exactly. Export SVG opens in a browser and looks the same (curves, caps, joins, opacity). A file named on the command line opens; a dropped file opens.
- [ ] "Save changes?" appears on New, Open, a drop and closing, only when there are unsaved changes (title shows `*`).

## Layout
- [ ] At 1000×700 nothing in the toolbars is clipped; the tooltips on the tool strip show the name and letter.
- [ ] Nothing changed visibly with compound shapes (no tool makes one yet): draw a rectangle, an ellipse and a pen path; select, move, resize, flip, rotate, align, group, delete an anchor with Direct Selection and close a path; save, reopen and export SVG; the picture is the same.
