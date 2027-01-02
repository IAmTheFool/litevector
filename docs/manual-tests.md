# Manual tests

## Arrowheads (plan 16.2)

- With the Line tool, pick Start and End heads and draw; draw with the Pen too. The controls also show for a selected open path, and not for a rectangle.
- Step through all the heads on a straight and a curved path. Change each size, Swap, and Tip past end; each is one undo step.
- Outline Stroke gives the same picture as before.
- Export PNG, SVG and PDF: each looks like the canvas. Try a see-through stroke too.
- A narrow window with the Spiral tool: note whether the options bar still fits.

## Stroke alignment and dashes (plan 16.1)

- Select a rectangle, a star and a donut with a wide stroke. Center, Inside and Outside move the stroke; the fill does not change; each is one undo step.
- Give two and three dash and gap pairs and an offset. Type in a box and drag across it.
- Fit corners puts a dash on every corner, also after resizing.
- Export PNG, SVG and PDF: each looks like the canvas, with a see-through stroke too.
- A narrow window: note whether the second bar still fits.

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
- [ ] Group, Ungroup, the four Arrange items, the Align menu, Flip, Rotate 90°, Join, Duplicate, Copy/Cut/Paste, Paste in Place, Delete, Select All, Deselect. Items that need a selection are greyed without one.
- [ ] Arrow keys nudge by 1 (`Shift`: 10).
- [ ] Transform menu: Move, Rotate, Scale, Reflect and Shear each work with OK and with Copy, one `Ctrl+Z` each; `Esc` or Cancel changes nothing. Items are greyed without a selection.
- [ ] Rotate 30 with Copy about a point below the shape, then `Ctrl+D` ten times: a ring of twelve.
- [ ] Transform Each on several shapes: each one changes about its own reference point.
- [ ] `Alt`+drag with the Selection and Group Selection tools: the original stays, an outline follows, release makes the copy; `Ctrl+D` repeats the step.

## View and files
- [ ] Wheel zooms about the pointer; scrollbars and middle/right-drag pan; `Space`+drag pans; `Ctrl+0` fits. View > Outline shows hairlines without fills.

## Tool groups, cursors and context menu (step 11.4)
- [ ] A click on a slot chooses the tool it shows. Holding a slot with a corner mark, or right-clicking it, opens its flyout; choosing there changes the slot's icon and tooltip. A tool's letter does the same. `Esc` or a click elsewhere closes the flyout.
- [ ] Every drawing tool shows its own cursor over the canvas, with the hot spot where the click lands. `Space` shows the hand. Check at 100% and at a larger display scale.
- [ ] Right-click a shape that is not selected: it is selected and the menu offers Cut, Copy, Group, Arrange and so on. Right-click empty canvas with nothing selected: Paste, Select All, zoom and view items. Near the bottom right corner the menu stays inside the window.
- [ ] A right drag pans and opens no menu. While text is typed, a right-click ends the text first.
- [ ] Outline view picks by line only: with View > Outline on, a click inside a filled shape selects nothing and a click on its edge selects it (also with the Direct Selection tool); a marquee entirely inside a filled shape selects nothing, one that crosses its edge does.
- [ ] A shape with fill and stroke both set to none (`/` twice) cannot be seen, but a click on its edge selects it; a visible shape under that edge is picked first.
- [ ] Save, Save As, Open round-trip a document exactly. Export SVG opens in a browser and looks the same (curves, caps, joins, opacity). A file named on the command line opens; a dropped file opens.
- [ ] "Save changes?" appears on New, Open, a drop and closing, only when there are unsaved changes (title shows `*`).

## Layout
- [ ] At 1000×700 nothing in the toolbars is clipped; the tooltips on the tool strip show the name and letter.
- [ ] Nothing changed visibly with compound shapes (no tool makes one yet): draw a rectangle, an ellipse and a pen path; select, move, resize, flip, rotate, align, group, delete an anchor with Direct Selection and close a path; save, reopen and export SVG; the picture is the same.
- [ ] Groups: select two shapes, Group (`Ctrl+G`): clicking one now selects both and they move together; the drawing order of the shapes does not change. Ungroup (`Ctrl+Shift+G`): they select and move apart again. Group a group together with a third shape, then Ungroup once: the inner group is still a group. Undo and redo each step.
- [ ] Delete every shape of a group: the group is gone, and Undo brings it back whole. Copy and paste a group: the copy is one group, apart from the original. Duplicate (`Ctrl+D`) a mixed selection of a group and a loose shape.
- [ ] Arrange (Bring to Front and the others) on a group moves it as one among its neighbours; on one shape selected with the Direct Selection tool inside a group it moves only inside the group.
- [ ] Save a drawing with groups, open it, and export SVG: the groups are still groups after opening (click one shape: all its members select), and the SVG looks the same.
- [ ] Group selection (step 1.4): group three shapes, then click one: the outline and the box cover all three and the status bar says `(3 selected)`. Drag it: all three move as one and one `Ctrl+Z` puts them back. `Shift`-click another shape of the group: the whole group deselects. A marquee touching two of its shapes selects it once.
- [ ] Nested groups: group a group with a loose shape. Click selects the outer group. Arrange (Bring to Front) moves the outer group as one. Align Left with a group and a loose shape moves the group as one object (its shapes keep their gaps). Ungroup selects the members; Ungroup again on the inner group works.
- [ ] Group and Delete: select shapes that come from two different groups plus a loose shape and Group: the groups they came out of are gone if that left them empty, and Undo brings everything back. Delete a selected group, Undo, Cut and Paste a group: the pasted group is selected as one.
- [ ] Direct Selection on a selected group shows the anchors of all its shapes; a click on a shape outside the group selects that one shape alone.
- [ ] Layers panel (step 2.1), on the right: layers and what is in them, top of the stack first; groups start closed (click the triangle). A click on a row selects it (`Ctrl`/`Shift` adds); on a layer row it makes that layer the active one (its color bar gets wider) and deselects. Draw a shape: it goes into the active layer. Scroll the wheel over a long list.
- [ ] New adds "Layer N" above the active layer and activates it. Delete removes the selection, or with nothing selected the active layer with everything in it; the last layer cannot be deleted. Up and Down move the selection among its neighbours, or the active layer among the layers. Each is one `Ctrl+Z`.
- [ ] Rename (button, or double-click a row): the box has the name; type, Backspace, Left and Right work; Enter or OK renames, Esc or Cancel does not; one undo. While it is open, tool letters and Delete do nothing to the drawing.
- [ ] Open a file with several layers: new shapes go to the top layer. Select Delete Anchors on points that empty one shape and trim another: one `Ctrl+Z` restores both.
- [ ] Show, hide and lock (step 2.2): each Layers row has an eye and a lock at its right end. The eye hides the node and everything in it: it disappears from the canvas and from the exported SVG, and cannot be clicked, marquee-selected or pasted into. The lock keeps it on screen but it cannot be selected or edited; a locked or hidden layer takes no new shapes. Hiding or locking what is selected deselects it. Each click is one `Ctrl+Z`. Save and open keeps both. Show and unlock work on a node inside a locked or hidden layer.
- [ ] Isolation (step 2.3): group three shapes; with the Selection tool double-click one of them: a strip `Layer > Group` appears over the canvas, everything else fades, the shape you clicked is selected. Only shapes of the group can be clicked, marquee-selected or Select All'd; a new shape you draw joins the group. `Esc` leaves (selection cleared). Group the group with another shape: double-click enters the outer group, double-click again the inner one; `Esc` steps out one level; pressing a name in the strip jumps to it, the first name leaves. Delete everything inside the group: you are out and the group is gone; `Ctrl+Z` brings it back. A click on a Layers row outside the group leaves it.
- [ ] Compound paths (step 2.4): draw a big rectangle and a small one inside it in another color, select both (marquee), Object > Make Compound Path (`Ctrl+8`): one object (the Layers row says "Compound path"), the small one is now a hole in the big one's color; one `Ctrl+Z` brings both back. Release Compound Path (`Ctrl+Alt+8`): two objects again, both selected, both in the big one's color; one undo puts the compound back. Make with a group selected takes its shapes; with fewer than two shapes the item is grey; Release is grey unless a shape with several paths is selected. Save, reopen and Export SVG keep the hole.
- [ ] Tool options (step 3.1): a third bar under the stroke bar names the tool and shows its options. Rectangle: Corner radius (0 to 200 px): drag a rectangle with 40: rounded corners; a radius bigger than half the short side stops at half. Polygon: Sides (3 to 24). Star: Points (3 to 24) and Inner radius (5 to 95%). Other tools show "no options". New shapes use the values; shapes already drawn do not change; the live preview while dragging follows the options. Switching tools keeps each tool's values.
- [ ] Options on drawn shapes (step 3.1): draw a hexagon, a star and a rectangle. With the Selection tool click the hexagon: the options bar shows Polygon and its Sides; drag the slider: the hexagon becomes a heptagon, octagon... in place, same size and angle; one `Ctrl+Z` after the drag undoes all of it. Likewise the star's Points and Inner radius and the rectangle's Corner radius (also after you moved, rotated or scaled the shape, and after Copy and Paste). Edit one anchor of a star with the Direct Selection tool: its sliders no longer change it. Several selected polygons all change together. Save and open: the shapes can still be changed.
- [ ] Transform panel (step 3.2), in the right-hand column: select a shape: X, Y, W, H show where the chosen reference point of the selection is and its size; the angle shows 0. Click another of the nine squares: X and Y change to that point. Click a field, type a number or a sum (Backspace, Left, Right, Delete work), press Enter or click elsewhere: X and Y move the selection, W and H stretch it around the reference point (with Link on, both together), the angle turns it clockwise by that many degrees around the point. Each Enter is one `Ctrl+Z`. A bad number, `0` or a negative size gives the old number back, and so does `Esc`. After Enter, Backspace and the arrows act on the drawing again. Several shapes: the numbers are those of their joint box. A polygon or star can still be changed with the options bar after being resized or turned. Also: Backspace now works in the New document boxes and the color hex box.
- [ ] Open `docs/fill-test.litevector`: all four rectangles are filled (see known-issues.md if not).
- [ ] Rulers, guides and grid (step 3.3): rulers along the top and left of the canvas, numbers following the zoom (zoom in and out). Drag from the top ruler into the canvas: a horizontal guide follows the pointer and stays where you let go; from the left ruler a vertical one. With the Selection tool drag a guide to move it (a shape under it takes the press instead); drag it back onto a ruler to remove it; each is one `Ctrl+Z`. View > Show Grid (`Ctrl+'`): a grid under the shapes, coarser when zoomed out. View > Show Guides (`Ctrl+;`) hides guides (they cannot then be grabbed); Show Rulers (`Ctrl+R`); Clear Guides. Save, close, open: the guides are back. Guides, rulers and grid do not appear in an exported SVG.
- [ ] Snapping and smart guides (step 3.4): with View > Snap to Guides and Points on (default): draw a rectangle starting near a guide, near another shape's edge, corner or middle, or near the page's edge or middle: a magenta line shows what it snapped to, and the corner is exactly on it. Pen: a click near a guide or an earlier anchor lands on it; hovering shows the preview line snapping. Move a shape with the Selection tool: its edges or middle line up with other shapes, guides and the page, with magenta lines; Shift keeps it in one direction. Drag a scale handle and an anchor (Direct Selection) near things: they snap. Show the grid (`Ctrl+'`): points snap to its lines (and to the coarser grid when zoomed out). Hide guides: they no longer snap. Turn snapping off: nothing snaps and no lines show. The lines vanish when the button is let go; each drag is still one `Ctrl+Z`.
- [ ] Rotate, Scale, Reflect and Shear tools (step 3.5), `Q` `W` `O` `K` or the strip (below the Star): select a shape. With a tool chosen a magenta ring marks the origin, the middle of the selection. Drag: Rotate turns around it (Shift: 45 degree steps); Scale stretches so that the point you pressed follows the pointer (Shift: each way separately, past the origin it flips); Reflect mirrors along the line from the origin to the pointer (Shift: 45 degree steps); Shear slants sideways (Shift: up and down). The shape follows live. Click somewhere without dragging: the ring moves there and the next drag works around it; select something else: the ring goes back to the middle. One `Ctrl+Z` per drag. `Esc` during a drag puts the shape back. Nothing selected: nothing happens. A polygon, star or rectangle can still be changed in the options bar afterwards. Snapping to guides and other shapes works for the pointer.
- [ ] Anchor Point tool (step 4.1), `D` or the strip (above the Hand): draw an ellipse, keep it selected. Click on the outline between two anchors: a new anchor with handles appears and the curve does not move; on a rectangle's side it is a plain corner. Click an anchor: it is removed. Alt+click an anchor: corner / smooth. Drag from an anchor: new handles follow the pointer (Shift: 45 degree steps). Drag a handle: only that handle moves. Click an unselected shape's fill or anchor: it is only selected; click its outline away from anchors: an anchor is added. `Esc` during a drag or a press leaves the path as it was before it. One `Ctrl+Z` per action. All tool buttons, down to Hand, are visible in the default window.
- [ ] Continue a path (step 4.2): draw an open path with the Pen. Choose the Pen again, click one of its ends, click elsewhere, `Enter`: the same path is longer, in the same colors; try the other end too. Drag from the end first: its handle changes. Click the other end: the path closes. While continuing, click an end of a second open path: they become one. `Ctrl+Z` once per finished path.
- [ ] Join (step 4.2), Object > Join (`Ctrl+J`): select two open paths: their nearest ends are connected by a straight line. With Direct Selection select one end anchor of each (Shift+click): exactly those ends connect. One open path alone is closed. One `Ctrl+Z` restores.
- [ ] Scissors (step 4.2), `C` or the strip (above the Hand): click the middle of a line: two objects (two Layers rows); drag one away with the Selection tool. Click a rectangle's outline: it opens there (select the anchor with Direct Selection and drag to see). Click an end of an open path: nothing is cut. One `Ctrl+Z` per cut. All tool buttons are visible in the default window.
- [ ] Gradients (step 5.2): select a rectangle, open the color picker, press Linear: it fades left to right. Press the bar to add a stop, drag it, change its color and alpha; Delete stop; Reverse. Press Radial. Choose the Gradient tool (`M`) and drag across the shape, then drag each end; one `Ctrl+Z` per drag. `X` to put the stroke in front and repeat. Move, rotate and scale the shape: the gradient goes with it. Save, reopen, and compare the SVG export in a browser.
- [ ] Eyedropper (step 5.3), `I` or the strip (under Shear): select a shape, click another with a different fill, stroke, width, dash and opacity: the selection takes all of it, the bars show it, one `Ctrl+Z`. `Shift`+click takes only the fill (stroke with `X`). With nothing selected a click sets the look of the next new shape.
- [ ] Swatches (step 5.3), above Layers: `+` saves the front color or gradient (greyed for "none" or one already saved). Click a swatch: the selection takes it. `-` deletes the outlined swatch and shapes keep their color. `+` and `-` undo. The panel grows a row after eight and Layers stays usable. Save, reopen: the swatches are back; New: none.
- [ ] Clipping masks (step 5.4): draw some shapes and an ellipse on top, select all, Object > Make Clipping Mask (`Ctrl+7`): they show only inside the ellipse, whose own paint is gone; Layers names it "Clip path". A click outside the ellipse picks nothing there. Move and resize the group. Double-click into it and draw: the new shape is clipped too. Try a compound ring as the mask (the hole stays a hole) and a clip group inside another. Release (`Ctrl+Alt+7`) and Ungroup bring the mask's paint back; `Ctrl+Z` undoes each. Save, reopen, and compare the SVG export in a browser.
- [ ] Group opacity (step 5.4): group two overlapping shapes, select the group, drag Opacity to 50%: the lower one does not show through the upper one, and one `Ctrl+Z` undoes the whole drag. Double-click into the group: the slider now sets each shape's own opacity. Try a group inside a see-through group, a see-through clip group, and zoom, scroll and resize the window while one is visible. Save, reopen, and compare the SVG export in a browser. **On Windows this is the first run of the new Direct2D code.**
- [ ] Blend modes (step 5.4): over a gradient, put a solid shape and go through the Blend menu: the tick follows the selection. Export SVG and compare in a browser, **Overlay and Hard Light especially** (on Windows they would look swapped if the Direct2D inputs were the wrong way round). Try a blended group at 50% opacity, a blended shape inside a clip group, zoom and resize, Save and reopen, undo. On Windows also re-check group opacity: its drawing code changed.
- [ ] Pencil tool (step 4.3), `N` or the strip (beside the Pen): drag a wavy line: the thin preview follows the pointer and on release it becomes a smooth path with few anchors (look with Direct Selection). A zigzag keeps sharp corners. Draw a loop ending where it began: it is closed. Set Smoothness to 1 and to 20 and draw the same wave: fewer anchors at 20. Zoomed in and out the result feels the same. `Esc` during a stroke discards it; a click makes nothing; one `Ctrl+Z` per stroke. With a pen tablet, fast strokes have no flat facets. The tool strip has two columns and every button is visible.
- [ ] Simplify (step 4.4): scribble with the Pencil at Smoothness 1, then Object > Simplify... : the field holds 2.5; `Enter` leaves fewer anchors and the status bar says how many; the outline barely moves and sharp corners stay. A larger number removes more. One `Ctrl+Z` restores. `Esc` or Cancel changes nothing; text that is not a number keeps the dialog open.
- [ ] Offset Path (step 4.4): select a rectangle, Object > Offset Path... 10: a larger one appears under it and is selected; -10 gives a smaller one on top. Try Join Round and Bevel first. A star and an ellipse stay evenly spaced. A compound ring: the hole shrinks as the outside grows. A line gives a parallel line. A negative distance larger than the shape reports that nothing is left. One `Ctrl+Z` per offset.
- [ ] Pathfinder (step 7.1): draw two overlapping rectangles with different fills, select both, Pathfinder > Unite: one shape in the top one’s look. `Ctrl+Z` brings both back. Subtract: the bottom one with a bite out, in its own look. Intersect and Exclude likewise. A circle inside a square, Subtract: a ring. Two shapes apart, Intersect: the status bar says nothing would be left. With a line in the selection it asks for closed paths. Try it on a group, on two stars, and on the result of an earlier operation.
- [ ] Pathfinder panel and Outline Stroke (step 7.2), above the Layers: the buttons are grey without something to work on and the Layers panel stays usable. The four operations match the menu. Outline Stroke on a rectangle with a fill and a 10 px stroke: the fill stays and a frame appears above it, both editable, one `Ctrl+Z`. Try a line with each cap, a star with each join, a dashed ellipse, a pencil scribble with a wide stroke, and Unite on two outlined strokes. Compare each with the stroke before (undo and redo).
- [ ] Pathfinder, the other operations (step 15.1): draw three overlapping shapes with different fills and strokes, select them, and try Divide, Trim, Merge, Crop, Outline and Minus Back from the menu and the panel. Several results come out as one group; `Ctrl+Z` once brings the shapes back. Check that the six panel buttons fit their names, also with the panel floating.
- [ ] Shape Builder (step 7.3, `B`): draw two circles and a rectangle overlapping in different colors and select all three. Moving the pointer shades one area at a time. Drag across several: they become one shape with the look where the drag began, one `Ctrl+Z`. `Alt`+drag shades red and removes. A click takes one area out. Hold `Alt` on Linux too: the window manager may take the drag. Try a shape inside another, a fast drag, zoomed in and out, and ten or more overlapping shapes (how long before the first shading?).

## Text (step 8.2, `T`)

- [ ] Click and type a line, press Enter, type another. Letters that are tool shortcuts (`v`, `p`, `t`) must go into the text. `Esc`, then one `Ctrl+Z` removes the whole text.
- [ ] Arrows, Home, End, Shift+arrows, drag to select, `Ctrl+A/C/X/V` (also to and from another program). `Ctrl+S` while typing saves.
- [ ] Change font, size, Bold, Italic and the fill color while typing, and on a selected text with the Selection tool.
- [ ] Double-click a letter with the Selection tool. Rotate and scale a text, then edit it: it stays rotated and scaled.
- [ ] Save, close, reopen: the text can still be edited. Type Nepali with your keyboard layout or IME.

### Frame text (step 8.3)

- [ ] Drag a box and type until it overflows: lines wrap, a red `+` appears. Drag a scale handle: the text reflows at the same size.
- [ ] Click the edge of a circle and of a star, and type: the lines follow the shape.
- [ ] Click a curve and type; Alt-click a circle. Move its points with Direct Selection: the letters follow.
- [ ] Rotate a text box; undo; save, reopen and edit each kind; export SVG and compare.

### Installers (step 10.5)

On a machine that has never built LiteVector:

- [ ] Windows: run `litevector-setup-x64.exe`, both "for all users" and "just me". The Start menu entry starts the app; the title bar and taskbar show the icon. Double-click a `.litevector` file: it opens, also from a folder with spaces and one with non-ASCII letters. Install again over it. Uninstall: the app and the file type are gone.
- [ ] Ubuntu 24.04 (Wayland): `sudo apt install ./litevector_*.deb`. The app is in the app grid and the dock shows its icon. Double-click a `.litevector` file: it opens. "Open With" on an `.svg` lists LiteVector. `sudo apt remove litevector` removes it.

### Create Outlines (step 8.4)

- [ ] Point text, a text box and path text: `Object > Create Outlines` (`Ctrl+Shift+O`). Nothing moves or changes color; the result is a group of letters.
- [ ] Move points of a letter with Direct Selection. One `Ctrl+Z` per step brings the text back, still editable.
- [ ] Try a text with 50% opacity, one with a gradient, and Nepali with vowel signs.
- [ ] SVG import (step 9.1): File > Open and drag and drop a `.svg` from Inkscape, Illustrator or Figma and a few downloaded icons; compare each with a browser. Layers, groups, gradients and clip paths are editable. A file with text opens a "Skipped or approximated" dialog with "text (n)"; OK or Esc closes it. The title is the file name; Ctrl+S asks for a new name ending `.litevector` and leaves the `.svg` unchanged. Export SVG from LiteVector, open it again: it looks the same. A broken or `.svgz` file says "Could not open" and the current drawing stays.
- [ ] PNG export (step 9.2): draw shapes with a gradient, a dashed round-cap stroke, a group at 50% opacity, a Multiply shape, a clipping mask and outlined text. File > Export PNG at 1x and 3x: the picture matches the canvas and the size matches the dialog. Transparent leaves the page out (check in an image viewer that shows transparency). A wrong or too large scale keeps the dialog open and says why; Esc closes it. The app stays usable while a large export runs.
- [ ] PDF export (step 9.4): use the same drawing as for PNG, with two artboards. File > Export PDF: one page, the active artboard. Export PDF, All Artboards: a page each, in order. Open both in two viewers (a browser and Acrobat or SumatraPDF): they match the canvas, and stay sharp at 800% zoom. The page size in the document properties matches (Letter is 8.5 x 11 in). Try a file name with non-ASCII letters, and overwrite a PDF that is open in a viewer: it either works or says "Could not export".
- [ ] Artboards (step 9.3): choose the Artboard tool (`F`). Drag on empty canvas to make one; move it and resize it by each handle; edges snap to other artboards. Rename, `<` `>`, New, Delete and the Delete key work, and Ctrl+Z / Ctrl+Y step through every change without the view jumping far. Align a single object: it goes to the active artboard. Export SVG and PNG give the active artboard only; "All artboards" writes one file each. Save, reopen: same artboards. Scroll and zoom with artboards left of and above the first; rulers and guides still line up.

## Number boxes

1. Draw a rectangle, click the Stroke box, type `2mm` and press Enter: the stroke is 7.56 px and one Undo removes it.
2. Type `10+5` and click the canvas: the value is applied. Type something else and press Esc: nothing changes.
3. Press Up and Down, with and without Shift: the value steps and the shape does not move.
4. Drag across a box: the value scrubs, and one Undo reverts the whole drag.
5. Tab and Shift+Tab move between the boxes of a bar, skipping hidden tool options.
6. While typing `mm`, `in` or `pt`, the tool does not change.
7. Check the Alpha box in the color popup: Esc leaves the box first, then closes the popup.
8. With nothing selected the Transform boxes are empty and take no typing.
9. Select a shape and drag across X, W and the angle box: it follows live, and one Undo reverts each drag.

## Panels (step 11.3)

- [ ] First start: Transform on top, then Swatches and Pathfinder as two tabs, then Layers filling the rest of the column. Click the Pathfinder tab and back.
- [ ] The arrow on a strip collapses and opens its group. The cross hides the panel in front; the Window menu brings it back to the same place. A check mark there means the panel is in front.
- [ ] Drag a tab onto the canvas: it floats. Drag the empty part of its strip: it follows the pointer. Its buttons and boxes work, and nothing is drawn or picked through it.
- [ ] Drag a tab onto another strip (blue box): they become tabs. Drag into the column (blue line): it docks there.
- [ ] Float or hide every panel: the column goes away and the canvas takes the width.
- [ ] Arrange something unusual, quit and start again: the same layout. Make the window small and large again: floating panels stay reachable.
- [ ] Window > Reset Panel Layout gives the first arrangement.
- [ ] With a Transform box focused, hide the panel: the arrow keys and Backspace act on the drawing again.

## Units and preferences (step 11.5)

- [ ] Edit > Preferences (Ctrl+K): the six unit buttons and both boxes fit the panel. Esc closes it, and it shows current values when opened again.
- [ ] Choose mm: rulers, status bar, pointer position, Transform, stroke width, dash, gap and corner radius change at once.
- [ ] Draw a rectangle, set W to 50mm, export PDF and measure it: 50 mm wide.
- [ ] Set "Arrow keys move" to 1mm: an arrow press moves 1 mm, Shift moves 10 mm.
- [ ] Set the grid spacing to 5mm with the grid shown: lines every 5 mm (coarser when zoomed far out).
- [ ] With "Scale strokes with objects" on, scale a shape by its handles, the Scale tool and the W box: the stroke grows with it. Off: it does not.
- [ ] Quit and start again: unit, distance, spacing and the toggle are kept.

## Keyboard shortcuts (step 11.6)

- [ ] Edit > Keyboard Shortcuts: the list scrolls. Click a key, press Ctrl+Shift+D: the row shows it. Esc while recording keeps the old key; Backspace removes it.
- [ ] Give Pen the key V: the message says it was taken from Selection. Close: V picks the Pen, and the Tool menu and tooltip say so.
- [ ] Quit and start again: the same keys.
- [ ] Illustrator keys: M draws rectangles, Ctrl+Y is Outline, Ctrl+Shift+Z is Redo. LiteVector keys restores the defaults.
- [ ] While typing text on the canvas, letters go to the text, whatever they are bound to.
- [ ] On Windows also record an Alt+letter and a Ctrl+Alt+digit.
- [ ] Pan timing (step 11.7): set `LITEVECTOR_PAINT_LOG` and `LITEVECTOR_PAINT_PAN=125`, open `big.litevector`: the view zooms in and scrolls back and forth, and the log lines say "pan". Without `LITEVECTOR_PAINT_PAN` it stays fitted.
- [ ] Layers on a partial repaint (step 11.7), on Windows at 100% and 150% display scale: make a group at 50% opacity over other art and move one shape inside it, then one under it: the group stays see-through, with no solid or stale rectangle, and looks the same after a zoom in and out. Repeat with a shape in Multiply, a see-through group inside a clip group, and a group in another see-through group.
- [ ] Pan reuse (step 11.7), on Windows at 100%, 125% and 150% display scale, zoomed in until both scrollbars show: pan with the middle button in every direction, diagonally, slowly and fast, then drag both scrollbar thumbs. No seams, smears or doubled lines, also along the scrollbars. Repeat with the grid on, with see-through groups and clip groups, and in isolation mode. Then edit a shape and pan again.
- [ ] Zoom preview (step 11.7), on Windows with `big.litevector`: zoom with the wheel, a touchpad pinch, the zoom keys and Fit. Zooming in shows each step at once (stretched), and about 0.15 s after the last one the picture turns sharp, in the same place. Zooming out never flashes dark edges, here or in a drawing with a few shapes. The grid and selection outlines line up with it. Pan, edit with a shortcut (Delete, undo) and resize the window while it is still stretched: no stale or stretched picture stays.
- [ ] Larger canvas (step 11.8): drag a shape far off the page in each direction: scrollbars appear and the page does not shift under the pointer. Scroll there with the bars, the Hand tool and the wheel-button drag, zoom to 3200% and move an anchor: it lands under the pointer. Delete the far shape: the view stays, and scrolling back removes the bars. Make a 16384 x 16384 document, and export it as PDF and SVG.

## Selection tools (step 12.1)

- [ ] Group Selection (`Shift+A`): in a group inside a group, click one shape: it alone is selected; click again: its group, then the outer group. Drag moves what is selected; one `Ctrl+Z`.
- [ ] Lasso (`J`): draw a loop around some anchors: they fill. Across one segment: both its ends. Shift adds, Alt takes out. The dashed loop vanishes on release.
- [ ] Magic Wand (`Y`): click a red shape: the similar reds are selected. Change Tolerance and the Fill, Stroke, Width, Opacity and Blend toggles and click again.
- [ ] Direct Selection (`A`): drag the edge of a rectangle: that side moves. Press a corner of an unselected shape: the shape is selected, no anchor.
- [ ] The tool strip shows the new icons and flyouts, and Group Selection's cursor has a plus.

## Select menu (step 12.2)

- [ ] The menu bar fits the window and the title is still readable. Select All and Deselect are under Select; `Ctrl+A` and `Ctrl+Shift+A` still work.
- [ ] Each Same command selects the matching shapes, also inside groups. Inverse selects the rest.
- [ ] Save Selection: the dialog says so and offers a free name; Enter saves. The name is listed, checked while selected, and clicking it selects the set. Delete Saved Selection removes it; `Ctrl+Z` brings it back.
- [ ] Save, close and reopen the file: the names are there and select the same objects.
- [ ] Renaming a layer or artboard still opens a dialog headed Rename.

## Align and distribute (step 12.3)

- [ ] Align panel (tab beside Transform): with nothing selected the buttons are grey. Select three objects: every align, distribute and spacing button works, each as one `Ctrl+Z`.
- [ ] Key Object: the front object gets a thick outline; click another selected object and the outline moves to it. Align and spacing never move it. Switch to Selection: the outline goes, and a click on one of several narrows to it again.
- [ ] Gap: type 20, then Horizontal straight away (no Enter): the gaps are 20 and Auto is off. Auto on again shares out the room.
- [ ] Artboard: one object aligns and two objects distribute to the artboard's sides.


## Bounds and paste orders

- [ ] Preferences > Use preview bounds: the selection box of a thick-stroked shape grows at once; drag a handle and the painted edge follows the pointer.
- [ ] Make a clipping mask: the box, Align and snapping follow the mask.
- [ ] Ctrl+F and Ctrl+B put the copy just above or below the selection, in place. Ctrl+Alt+Shift+V puts one on every artboard.

## Sublayers and layer options (step 13.1)

- [ ] Sublayer adds a layer inside the active one; draw in it. New then adds a layer beside it. The rows are indented and open and close. Delete and Up/Down work among neighbours, each as one `Ctrl+Z`.
- [ ] Double-click a layer (or Options): the name is filled in, the current color and switches are marked. Enter or OK applies as one `Ctrl+Z`; Esc or Cancel changes nothing.
- [ ] Pick another color: the row bars, selection outline, box handles and Direct Selection anchors use it.
- [ ] Dim: the layer and its sublayers fade at once, and come back with `Ctrl+Z`.
- [ ] Template: the layer locks and its objects leave the selection; SVG, PNG and PDF leave it out. Unchecking unlocks it.
- [ ] Print off: gone from PDF, still in PNG and SVG.
- [ ] Group inside a sublayer and double-click into it: pressing a layer name in the breadcrumb leaves the group.

## Layers: drag, search and arrange

- Drag a shape onto another layer: a box shows on it; release moves the shape there. Ctrl+Z puts it back.
- Drag between two rows: a line shows where it will go. A drop that is not allowed shows no mark.
- Select two shapes, drag one of them: both move. Click one of them without dragging: only it stays selected.
- Press Esc while dragging: the mark goes, and releasing moves nothing.
- With a long list, drag near the top or bottom edge and move the pointer: the list scrolls.
- Thumbnails follow edits, and look sharp at 200% display scaling.
- Type `m`, `v`, `j` in Search: the text is typed and the tool does not change. `x` clears it.
- Collapse a layer, select a shape on the canvas, press Locate: its row comes into view.
- Merge, Flatten and Release each undo in one step.

## Shape tools

- Draw with Arc, Spiral and both grids; try Shift and Alt; each undoes in one step.
- Select a rectangle, pick TL, TR, BR, BL in turn, and set a radius and type for each.
- Drag the Pie end slider on a selected ellipse: one undo step.
- Save, close, reopen: the ellipse and rectangle options still change them.

## Live corners (step 14.2)

- Draw a rectangle and a Pen zigzag; with Direct Select, drag a ring inward: the corners round; drag back: sharp. Each drag is one undo step.
- Select one anchor: only its ring shows and only that corner changes.
- Alt+click a ring: inverted, chamfer, round.
- Save, reopen, and export SVG, PNG and PDF: all match the canvas.
- Zoom far in and out; scale and rotate a rounded shape with Select.

## Blob Brush (14.6)

- Shift+B: crossing strokes of one color become one shape; undo removes the last stroke only.
- Another color stays separate. With a pen, pressure changes the width.

## Eraser, Knife, path commands (14.5)

- Eraser (U) across a filled shape: it splits; one undo restores it. Change Size.
- Path Eraser (Shift+U) on a rectangle's edge opens it. Knife (Shift+K) right across: two shapes.
- Object menu: Average, Divide Objects Below, Split Into Grid ("3, 4, 5"), Clean Up.

## Pencil editing, Smooth, Shaper (14.4)

- Pencil along a selected path: the stretch is redrawn; the rest stays. Undo is one step.
- Start on an end: extends. End on another selected path's end: connects. Shift: new path.
- Smooth (Shift+M) over a wobbly part. Shaper (Shift+N): sketch a box, oval, triangle, line.

## Curvature and Pen (14.3)

- Shift+P; click four points and the first again: a round closed shape.
- Alt+click gives a corner; drag a point and the curve follows.
- Pen on a selected path: click a segment adds, click an anchor deletes, Shift draws.
- Pen drag, then hold Alt: only the outgoing handle moves.
- Pen: hover the first anchor: the closing segment shows.

## Variable width (16.3)

- Shift+W; drag out from the middle of a curve: it swells, and one undo removes the change.
- Drag a knob (Alt: that side only), drag a point along the path, Alt-click a point to remove it.
- Profile button: each preset, on a line, an ellipse and a rectangle. Flip a taper.
- Save a custom profile, apply it to another path, restart the app: it is still listed.
- With a pen: draw with the Pencil pressing harder and softer. With a mouse: the width stays even.
- Save and reopen; export PNG, SVG and PDF: all match the canvas, also with a gradient stroke, dashes and arrowheads.
- Zoom far in and drag a width on a long, curly path: watch for gaps and slow repaints.
