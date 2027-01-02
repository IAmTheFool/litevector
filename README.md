# LiteVector

A lightweight vector graphics editor in the spirit of Adobe Illustrator, written in C++23 on [LiteUI](third_party/liteui). It is the sibling of LitePaint and is built the same way: small, readable, header-only modules, and a test suite for everything that does not need a window.

![LiteVector](docs/screenshot.png)

- **Pen tool:** click for corner points, click and drag for smooth Bézier curves, click the first point to close, `Enter` to finish.
- **Shape tools:** rectangle, ellipse, line, polygon and star. Shapes are real paths (an ellipse is four Bézier anchors), so everything you can do to a pen path you can do to them. `Shift` constrains, `Alt` draws from the center.
- **Selection tool:** click, `Shift`-click, marquee, move, scale from eight handles (`Shift` proportional, `Alt` from the center) and rotate by dragging outside a corner (`Shift` for 15° steps).
- **Direct Selection tool:** select and drag single anchors, pull Bézier handles (a smooth anchor keeps its handles in line, `Alt` breaks them), `Alt`-click an anchor to turn a corner smooth and back, `Delete` removes anchors.
- **Anchor Point tool:** click a segment to add an anchor (the curve keeps its shape), click an anchor to delete it, drag from it to pull new handles, `Alt`-click to switch corner and smooth.
- **Text:** the Text tool (`T`) types point text, text boxes, text inside a shape or along a path, all editable, in any installed font.
- **Panels:** tab, collapse, float and dock them by dragging; the Window menu shows and resets them. The layout is kept between runs.
- **Combine shapes:** the Pathfinder panel unites, subtracts, intersects and excludes, divides, trims, merges, crops, outlines and subtracts from the front, and outlines strokes; the Shape Builder (`B`) merges or removes overlapping areas by dragging.
- **Finer selection:** Group Selection picks one shape and widens to its groups click by click, Lasso selects anchors and segments inside a free-hand loop, Magic Wand selects everything that looks alike, and a click on a segment with Direct Selection picks it up.
- **Select menu:** Inverse, Same (fill, stroke, width, opacity, blend mode, type) and named selections saved with the file.
- **Continue, join and cut:** start the Pen on the end of an open path to extend it, `Ctrl+J` joins two paths, and the Scissors tool cuts a path anywhere.
- **Gradients:** linear and radial fill and stroke, with editable stops in the color picker and a Gradient tool (`M`) to place them.
- **Eyedropper and swatches:** the Eyedropper (`I`) copies the look of a shape you click (`Shift`: only the front color). Colors and gradients you want to reuse go in the Swatches panel and are saved with the drawing.
- **Clipping masks:** Object > Make Clipping Mask (`Ctrl+7`) shows the selected objects only inside the top path.
- **Group opacity:** select a group and the Opacity slider fades it as one picture, so its members do not show through each other.
- **Blend modes:** the Blend menu sets how a shape or group mixes with what is under it (Multiply, Screen, Overlay and eight more).
- **Pencil tool:** draw freehand; the stroke becomes a few smooth curves, with a Smoothness setting.
- **Simplify and Offset Path:** reduce the anchors of heavy art, or make a parallel outline at a distance (Object menu).
- **Appearance:** fill and stroke (with an Illustrator-style fill/stroke widget and "none"), stroke width, line cap, line join and opacity. The controls show, and change, the selected shapes.
- **Object commands:** group and ungroup, four arrange commands (bring to front/forward, send backward/to back), six align commands (to the selection, the artboard or a key object), distribute objects and spacing (with a typed gap), flip, rotate 90°, join, copy, cut, paste, paste in place, duplicate, arrow-key nudging.
- **Outline view** (`Ctrl+Shift+Y`), zoom about the pointer, pan, scrollbars.
- **Undo and redo**, one step per gesture: a whole drag or color-picker drag is one step.
- **Files:** save and open `.litevector` (a small text format, see [docs/file-format.md](docs/file-format.md)) **open and export SVG**, **export PNG** (any scale, optionally transparent) and **export vector PDF** (one artboard, or all of them as pages). Saving is atomic, so a failed save never damages your file, and both run in the background. Drop a file on the window, or pass it on the command line, to open it. The app asks "Save changes?" before anything that would discard your work.

LiteVector is young. See the [roadmap](docs/roadmap.md) and [known issues](docs/known-issues.md).

## Installing

Download from the releases page:

- **Windows (x64):** run `litevector-setup-x64.exe`.
- **Linux (x64, Ubuntu 24.04 or newer, Wayland):** `sudo apt install ./litevector_<version>_amd64.deb`

## Keys and mouse

| | |
|---|---|
| `V` `A` `P` `R` `E` `L` `G` `S` `H` | selection, direct selection, pen, rectangle, ellipse, line, polygon, star, hand |
| `Q` `W` `O` `K` / `N` `D` `C` | rotate, scale, reflect, shear / pencil, anchor point, scissors |
| `Enter` | finish the path the Pen is drawing |
| `[` / `]` | thinner / thicker stroke |
| `X` / `Shift+X` | bring the fill or the stroke to the front / swap their colors |
| `/` | none (no fill, or no stroke) |
| `Arrow keys` / `Shift+Arrow` | nudge the selection by 1 / 10 |
| `Shift+A` `J` `Y` | group selection, lasso, magic wand |
| `Delete` | delete the selection (the selected anchors, with the Direct Selection tool) |
| `Ctrl+A` / `Ctrl+Shift+A` | select all / deselect |
| `Ctrl+X` `Ctrl+C` `Ctrl+V` / `Ctrl+Shift+V` | cut, copy, paste / paste in place |
| `Ctrl+D` / `Ctrl+Alt+D` | transform again / duplicate |
| `Ctrl+Shift+M` / `Ctrl+Alt+Shift+D` | Move dialog / Transform Each |
| `Alt` + drag | move a copy (Selection and Group Selection tools) |
| `Ctrl+G` / `Ctrl+Shift+G` | group / ungroup |
| `Ctrl+]` `Ctrl+[` (add `Shift` for all the way) | bring forward / send backward |
| `Ctrl+J` | join two open paths, or close them |
| `Ctrl+N` `Ctrl+O` | new document, open |
| `Ctrl+S` / `Ctrl+Shift+S` / `Ctrl+Shift+E` | save (asks only the first time) / save as / export SVG |
| `Ctrl+Alt+E` | export PNG |
| `F` | Artboard tool |
| `Ctrl+0` / `Ctrl+Alt+0` | fit the artboard / all artboards |
| `Ctrl+Z` / `Ctrl+Y` (or `Ctrl+Shift+Z`) | undo / redo |
| `Ctrl+=` `Ctrl+-` `Ctrl+1` `Ctrl+0` | zoom in, zoom out, 100%, fit |
| `Ctrl+Shift+Y` | outline view |
| `Space` + drag | pan (while the canvas has focus; the hand tool always works) |
| `Esc` | close the open popup or dialog |
| Mouse wheel | zoom about the pointer |
| Middle or right drag | pan |
| Right click | context menu |
| Hold or right-click a tool slot | the other tools of its group |

These are the default keys; change them in Edit > Keyboard Shortcuts, which also has Illustrator's. The plain-key shortcuts are ignored while a popup or dialog with a text field is open, so you can type a hex color without changing tools.

## Building

You need:

- CMake 3.21 or newer and Ninja
- a C++23 compiler: MSVC (Visual Studio 2022 or newer) on Windows, GCC 13 or newer on Linux
- `git` and network access the first time, to fetch the Catch2 test framework (skip it with `-DLITEVECTOR_TESTS=OFF`)

LiteUI is included in `third_party/liteui`; there is nothing else to install on Windows. On Linux the app targets Wayland and needs the development packages for Wayland, Cairo, Pango, EGL/GLES, xkbcommon, libpng and libjpeg:

```
sudo apt-get install ninja-build pkg-config libwayland-dev libcairo2-dev libpango1.0-dev \
    libegl1-mesa-dev libgles2-mesa-dev libxkbcommon-dev libpng-dev libjpeg-dev
```

**Windows.** Open an *x64 Native Tools Command Prompt for VS* (the presets expect `cl.exe` on the `PATH`), then:

```
cmake --preset msvc-debug
cmake --build --preset msvc-debug
build\debug\litevector.exe
```

**Linux.**

```
cmake --preset gcc-debug
cmake --build --preset gcc-debug
./build/debug/litevector [file.litevector]
```

Use `msvc-release` or `gcc-release` for an optimized build. On Linux, `cpack --config build/release/CPackConfig.cmake -G DEB` after a release build makes a `.deb`.

The Linux build has been compiled, tested and run here with GCC 13 (headless, under a Wayland compositor). The Windows build is inherited from LitePaint's build files (the same presets and installer script) and has **not** been built or run yet.

## Tests

The unit tests cover everything that does not need a window: the geometry, the document and its history, hit testing, the tools (driven with synthetic pointer events), the selection and style editing, the file format and SVG export, and the application state.

```
ctest --preset gcc-debug        (or msvc-debug)
```

Run one group by its tag, for example `ctest --preset gcc-debug -L tools`. Three more checks have presets or switches: `cmake --preset gcc-release-strict` (warnings as errors), `cmake --preset gcc-debug-asan` (the tests under AddressSanitizer and UBSan) and `-DLITEVECTOR_CLANG_TIDY=ON` (clang-tidy while building). They are described under "Checks" in [docs/architecture.md](docs/architecture.md). See [docs/testing.md](docs/testing.md) for the tags, and [docs/manual-tests.md](docs/manual-tests.md) for the checklist for what needs a window.

## How the code is organized

```
src/core/    pure logic, no UI: geometry, paths, document, history, selection, tools, color, viewport
src/io/      the .litevector format, SVG import and export
src/state/   the application state: document, tools, style editing, edit commands, dialogs, status text
src/app/     the App: wires the state, the root view and the window together
src/ui/      everything that touches LiteUI: panels, widgets, popups, shortcuts
tests/       Catch2 unit tests
docs/        the documentation below
```

`core/`, `io/` and `state/` never include the UI library, which is what keeps them testable.

## Documentation

| | |
|---|---|
| [docs/architecture.md](docs/architecture.md) | how the code fits together and the rules that keep it that way |
| [docs/headers.md](docs/headers.md) | one entry for every source file (generated by `tools/gen_headers.py`) |
| [docs/testing.md](docs/testing.md) | running the tests, and what each group checks |
| [docs/manual-tests.md](docs/manual-tests.md) | the by-hand checklist for the UI |
| [docs/file-format.md](docs/file-format.md) | the `.litevector` format and the SVG export |
| [docs/roadmap.md](docs/roadmap.md) | what is done and what comes next |
| [plan.md](plan.md) | the steps of the current plan |
| [docs/known-issues.md](docs/known-issues.md) | known gaps |

## License

MIT, see [LICENSE](LICENSE).
