# The .litevector file format

Plain text, whitespace-separated, so a file can be read and diffed by hand.
Written and read by `src/io/litevector_file.hpp` (the writer) and
`src/io/litevector_read.hpp` (the reader).

## Version 1 (`LITEVECTOR1`), the version written

```
LITEVECTOR1
<artboardCount>
<x> <y> <width> <height> <name>
...
<layerCount>
L <visible> <locked> <name> <childCount>
Y <visible> <locked> <name> <r> <g> <b> <print> <template> <dim> <childCount>
G <visible> <locked> <name> <childCount>
S <visible> <locked> <name> <fillRule> <fill paint> <stroke paint> <strokeWidth> <cap> <join> <miterLimit> <align> <fitDashes> <dashOffset> <dash> <gap> <dash2> <gap2> <dash3> <gap3> <opacity> <pathCount> <live> [<width> <height> <radius> <count> <innerPercent> <a> <b> <c> <d> <e> <f>]
<closed> <anchorCount>
<x> <y> <inX> <inY> <outX> <outY> <flags>
<x> <y> <inX> <inY> <outX> <outY> <flags>
...
```

The document is a tree (see `document-model.md`), written parents before children and
bottom first. One artboard line per artboard. After `layerCount` come the layers: each
`L` line is followed by its `childCount` children, each a `G` (group, followed by its own
children) or an `S` (shape, followed by its path lines). A path line is followed by one
anchor line per anchor. Reading follows the counts, so no end marker is needed.

Until the first public release this format is changed in place (no version 2, no reader
for older files); see rule 16 of `architecture.md`.

| Field | Meaning | Range |
|---|---|---|
| `artboardCount` | artboards (pages) | 1 to 1024 |
| `x y width height` | an artboard's position and size in document units | `x`, `y` within 10,000,000 of 0; size whole numbers, 1 to 16384 |
| `layerCount` | layers at the top level | 1 or more; the file must hold exactly this many |
| `L`, `G`, `H`, `S`, `M` | the kind of node: layer, group, shape, or a shape that is its group's clipping mask (written like `S`); `H` is a see-through group: like `G`, with its opacity (0 up to, not including, 1) before the child count | anything else rejects the file |
| `Y` | a layer whose options differ from the defaults (a plain `L` layer has color 40 140 255, prints, is not a template and is not dimmed) | |
| `r g b` | `Y` only: the layer's selection color | 0 to 255; anything else rejects the file |
| `print`, `template`, `dim` | `Y` only: included in PDF; left out of every export; painted faded on the canvas | `0` or `1` |
| `visible`, `locked` | the node's flags (not acted on by the canvas yet) | `0` or `1` |
| `name` | written as `<length> <bytes>`: the length in bytes, one space, then exactly that many bytes (so it may hold spaces); `0 ` for none | length 0 to 256; no control characters |
| `childCount` | nodes inside this layer or group | whole number; a group needs at least 1; a layer may have 0 |
| `fillRule` | how the fill treats overlapping paths of one shape: `0` non-zero, `1` even-odd (an inner path cuts a hole) | `0` or `1`; anything else rejects the file |
| `pathCount` | paths in this shape (one for a rectangle, two for a donut); the fill uses all of them together, the stroke draws each | whole number; may be 0 |
| `live` | what the shape was drawn as, so that the tool options can still change: `0` for a plain path, `1` rectangle, `2` polygon, `3` star, `4` ellipse or pie, `5` rectangle whose corners differ or are not round. With 1 to 5 the eleven numbers follow on the same line (with `0` nothing follows). After them, `4` has `<pieStart> <pieEnd>` (degrees, 0 to 360, clockwise from the right), and `5` has `<radius> <type>` for the top left, top right, bottom right and bottom left corners (type `1` round, `2` inverted, `3` chamfer) | 0 to 5; never renumbered |
| `width` `height` `radius` | rectangle only: the box `0..width` by `0..height` in the shape's own units, and its corner radius (other kinds: 0) | not negative, finite |
| `count` `innerPercent` | polygon: sides, star: tips (3 to 1000); star: valley radius as a percentage of the tip radius (1 to 99) | whole numbers; a rectangle has count 0 |
| `a b c d e f` | the placement: the transform from that canonical shape (a rectangle's box, or the unit circle with the first corner at angle 0) to the document, `x' = a x + c y + e`, `y' = b x + d y + f` | finite |

The path itself is always stored in full. `live` is only read when the path still is exactly what the numbers produce; a shape edited anchor by anchor is stored without it, and a record that no longer matches is ignored.
| `closed` | `1` if the path has a closing segment from its last anchor back to its first | `0` or `1` |
| `fill paint`, `stroke paint` | `0 r g b a` (none; written `0 0 0 0 255`, ignored), `1 r g b a` (a color), or `2` (linear) / `3` (radial) followed by `x1 y1 x2 y2 <stopCount>` and `<offset> r g b a` for each stop | kind 0 to 3; channels 0 to 255 (clamped); 2 to 32 stops with offsets 0 to 1 in order |
| `strokeWidth` | stroke width in document units | finite number, 0 or more |
| `cap` | line cap: `0` butt, `1` round, `2` square | `0`, `1` or `2`; anything else rejects the file |
| `join` | line join: `0` miter, `1` round, `2` bevel | `0`, `1` or `2`; anything else rejects the file |
| `miterLimit` | a miter corner longer than this many stroke widths is bevelled | finite number, 1 or more |
| `align` | stroke of a closed path: `0` center, `1` inside, `2` outside | `0`, `1` or `2` |
| `fitDashes` | `1` centres a dash on every corner and path end | `0` or `1` |
| `dashOffset` | how far into the dash pattern a path starts | finite number, 0 or more |
| `dash2` `gap2` `dash3` `gap3` | two more pairs; a pair whose dash is `0` is left out | finite numbers, 0 or more |
| `dash` | length of a dash in document units; `0` is a solid line | finite number, 0 or more |
| `gap` | space between dashes; `0` means the same as `dash` | finite number, 0 or more |
| `opacity` | multiplies the alpha of the fill and the stroke | 0 to 1 (clamped on read) |
| `anchorCount` | anchors in this path | whole number |
| `x y` | the anchor's position in document units (not scaled by zoom) | finite numbers |
| `flags` | 1: the anchor is smooth; 2: it has a live corner, and `radius cornerType` follow on the same line | `0` to `3` |
| `radius cornerType` | the live corner, only with flags 2 or 3; type 1 round, 2 inverted, 3 chamfer | radius above 0; type `1` to `3` |
| `inX inY`, `outX outY` | the two Bézier handles as **offsets from the anchor**; `0 0` means "no handle" | finite numbers |

The tree must keep the rules of `architecture.md` rule 24: a layer holds layers, groups and
shapes, a group holds groups and shapes and is never empty, a shape holds nothing, and it
is at most 64 levels deep (a top-level layer is level 1). The reader refuses anything else.

A path is a list of anchors joined by cubic Bézier segments: segment *i* runs
from anchor *i* to anchor *i + 1* with control points `pos + out` and
`next.pos + next.in`. A segment whose control points sit on its ends is a
straight line. A rectangle is four corner anchors, an ellipse four smooth ones, a
line two. Anchors are stored as offsets so moving an anchor never has to touch its
handles.

Example, a 640 x 480 page with one layer holding one rectangle (fill `#010203`, no
stroke, 1.5 wide, round cap, bevel join, 50% opacity):

```
LITEVECTOR1
1
0 0 640 480 10 Artboard 1
1
L 1 0 7 Layer 1 1
S 1 0 0  0 1 1 2 3 255 0 0 0 0 255 1.5 1 2 4 0 0 0.5 1 0
1 4
0 0 0 0 0 0 0
10 0 0 0 0 0 0
10 5 0 0 0 0 0
0 5 0 0 0 0 0
```

(The layer is named "Layer 1", 7 bytes. The shape has no name, so its name is `0 `
followed by a second space. It has one path, closed, with four anchors. The stroke is
"none", so its color is written as `0 0 0 255` and the width, cap, join, miter limit and dashes are kept only
so a stroke added later starts from them.)

## Reading

The reader is strict. A file is either refused, with the open document untouched,
or read into a drawing that writes and reads back unchanged.

* The first word must be `LITEVECTOR` and a number written plainly (no sign, no
  leading zero) that is a version this build knows.
* The file must be exactly what its counts say: it may not stop inside a number,
  and nothing but whitespace may follow the last node.
* A value this version does not know (a flag other than 0 or 1, a cap or join
  other than 0 to 2, a fill rule other than 0 or 1, a negative width, dash or gap, a miter limit below 1, a node kind that is not `L`, `G` or `S`) rejects the file rather than being
  guessed at. Out-of-range colors and opacities are clamped.
* Numbers are read with `std::from_chars`, never the stream's locale, so a file
  reads the same on every machine; `nan` and `inf` are refused.
* Counts are not trusted for memory: a file that claims billions of shapes fails
  when the data runs out, not by allocating first. At most 5,000,000 nodes are read.
* Nesting is checked as it is read, so a file nested thousands of levels deep is refused
  without running out of stack.

Node ids are not stored: they are assigned in order when the file is read (the root is 1
and the first layer 2), because they only need to be unique inside one document.

## Writing

Numbers are written in the shortest form that reads back as exactly the same
number, the same way on every machine. Coordinates are `double`; stroke width
and opacity are `float`, so they are written with no more digits than they have. A save writes `<path>.tmp` and renames it
over the target, so a failed or interrupted save never leaves a half-written file
where the old one was.

## Changing the format

Until the first public release: change the reader, the writer, this file and the golden
tests in `tests/cases/litevector_file.inc` together, and keep `LITEVECTOR1`. From the
first release on: raise `kCurrentVersion`, keep reading every older version, add a "which
version has what" function so the reader asks "does this version have X?" and never "is
this the current version", and add golden tests for each version.

## SVG export

File > Export SVG writes the page as the `viewBox` and one `<path>` per shape, in
drawing order. Colors are `#rrggbb` with separate `fill-opacity` and
`stroke-opacity` (the shape's opacity times the color's alpha), which is how the
canvas paints them. Curved segments are `C`, straight ones `L`, closed paths end in
`Z`; a shape with several paths is one `<path>` with all of them, and says `fill-rule="evenodd"` when it uses that rule. Shapes outside the page are written; the viewBox crops them. Layers and groups are not
written (the export is flat for now). 

## SVG import

Opening a `.svg` file reads it into a new, unsaved drawing (`src/io/svg_import/`).

| In the SVG | In LiteVector |
|---|---|
| `width`, `height`, `viewBox` | one artboard (at most 16384 a side; larger pages are shrunk to fit) |
| Inkscape layers | layers; other art goes into numbered layers |
| `<g>`, `<a>`, nested `<svg>` | groups (empty ones are dropped) |
| `<path>`, `<rect>`, `<circle>`, `<ellipse>`, `<line>`, `<polyline>`, `<polygon>` | plain paths with the transforms applied |
| `<use>`, `<symbol>` | copies |
| fill and stroke, attributes, `style`, simple `<style>` rules | the shape's style; a stroke is scaled by the transform's average scale |
| linear and radial gradients | gradients in document units |
| `clip-path` | a clipping mask |
| `opacity`, `mix-blend-mode`, `display`, `visibility` | opacity, blend mode, hidden |

Skipped and reported: text, images, filters, masks, markers, patterns,
`foreignObject`, animation, CSS @-rules and selectors with combinators.
Approximated and reported: elliptical or off-center radial gradients, spread
methods, more than three dash and gap pairs, unevenly scaled strokes, a
clip path made of several shapes. Compressed `.svgz` files are not read.

### Guides (optional trailing section)

After the last layer a file may end with its guides. The section is left out when there are none, so files without guides are byte for byte as before.

```
G <count>
V <x>          (one line per guide: V a vertical guide at x, H a horizontal one at y)
H <y>
```

`count` is 1 to 1000; positions are finite document units, at most 1e7 in size. Anything else after the last node, or a section that does not match its count, makes the file invalid.

### Blend modes

A text shape has `T <text> <family> <size> <weight> <italic> <a> <b> <c> <d> <e> <f>` in front of its `S` or `M` line (after any `B <mode>`). Each string is its length in bytes, a space and the bytes; the text may hold newlines, an empty family is the default font, and `a`…`f` place the start of the first baseline in the document. The shape's paths follow as for any shape. A text whose points were edited is written without `T`: it is a plain path.

A text box, filled shape or text on a path has `F` in place of `T`: the same fields, then `<flow> <start> <overflow> <count>` and that many paths, which are the letters. `flow` is 1 (inside the shape) or 2 (along its first path), `start` is where along it, 0 to 1. The paths on the shape's own lines are then the frame.

A shape or group that does not use Normal has `B <mode>` in front of its line (`B 1 S 1 0 …`). `mode` is 1 multiply, 2 screen, 3 overlay, 4 darken, 5 lighten, 6 color-dodge, 7 color-burn, 8 hard-light, 9 soft-light, 10 difference, 11 exclusion.

### Arrowheads

A shape with arrowheads has `A <start> <end> <startScale> <endScale> <tip>` in front of its line (after any `B <mode>`, before any `T` or `F`). `start` is the head at a path's first anchor and `end` the one at its last: 0 none, 1 triangle, 2 barbed, 3 open, 4 circle, 5 square, 6 diamond, 7 bar (not both 0, or the word is left out). The scales are 0.25 to 10 times the size that goes with the stroke width. `tip` is 0 (on the end of the path) or 1 (beyond it). Only open paths show heads.

SVG, PNG and PDF get the shortened line and the heads as filled paths, not SVG markers, so reimporting an SVG gives separate shapes.

### Width profile

A shape whose stroke width varies has `W <count> (<at> <left> <right>)...` in front of its line (after any `A`, before any `T` or `F`). `count` is 1 to 256. `at` is 0 to 1 of a path's length, in ascending order; `left` and `right` are 0 to 10 times half the stroke width.

### Compound shapes

A compound shape's group line has `C` in front of it (before any `B`). A node whose operation is not Unite has `O <op>` first: 1 subtract, 2 intersect, 3 exclude. The result is not stored; it is rebuilt from the members. SVG, PNG and PDF get the result.

### Live Paint

A Live Paint group line has `V <gap> <count>` and `count` colors in front: `F` or `E` (face or edge), the number of sides and `tag path segment side` for each, `x y width`, and a paint. Its shapes have `P <tag>` first. Regions are not stored; they are rebuilt.

### Saved selections (optional trailing section)

After the swatches (or the guides, or the last layer) a file may end with its saved selections. Left out when there are none.

```
N <count>
<name> <members> <node> ...        (one line per set)
```

`count` is 1 to 10, and no name appears twice. A node is named by its place in the file: the first layer is 2, and each node after it (parents before their children) is one more. Deleted nodes are not written, so `members` can be 0.

### Swatches (optional trailing section)

After the guides (or the last layer) a file may end with its swatches. Left out when there are none.

```
W <count>
<paint>        (one line per swatch, written like a shape's fill paint)
```

`count` is 1 to 40. A swatch is a color or a gradient, never "none"; a gradient swatch has no place (`x1 y1 x2 y2` are all 0). No paint appears twice. Guides, when present, come first.

A gradient is placed in document units: a linear one runs from `x1 y1` to `x2 y2`, a radial one is a circle around `x1 y1` through `x2 y2`. In SVG it is a `<linearGradient>` or `<radialGradient>` with `gradientUnits="userSpaceOnUse"` in `<defs>`.
