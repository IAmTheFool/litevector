# Performance

How fast LiteVector is with a 10,000-object drawing, and how to measure it again. These are the numbers step 10.2 has to improve on.

The drawing (`tests/perf/big_document.hpp`) is a 1920 x 1080 page covered by a 100 x 100 grid, in 10 layers of 100 groups of 10 shapes: rectangles, circles, curved blobs, stars, open (half of them dashed) curves and gradients. The "see-through" one also fades every tenth group.

## How to measure

Use a release build. `litevector_perf` times the logic without a window; given a folder, it also writes the two drawings there.

```
cmake --preset <release preset>
cmake --build --preset <release preset> --target litevector_perf
<build folder>/litevector_perf <folder>
```

Painting is timed in the app. Set `LITEVECTOR_PAINT_LOG` to a file name, open one of the drawings, wait for a few lines, close the window. While the variable is set the canvas repaints all the time, so unset it afterwards. A line covers 30 paints, or 5 seconds when they are slow.

```
set LITEVECTOR_PAINT_LOG=%TEMP%\paint.log        (Windows command prompt)
litevector.exe big.litevector

LITEVECTOR_PAINT_LOG=/tmp/paint.log ./litevector big.litevector      (Linux)
```

"paint" is the time inside the canvas's paint; "frame" is from the start of one paint to the next, so it also holds the rest of the window and the wait for the screen.

To time panning instead, also set `LITEVECTOR_PAINT_PAN` to a zoom in percent of the fitted zoom, above 100. The view then scrolls by itself, and the canvas repaints only what a pan makes it repaint. These lines say "pan". The goal of step 11.7 is a frame median of 33 ms or less.

```
set LITEVECTOR_PAINT_PAN=125
```

On Windows, one script does all of this and writes the table for the Windows section below. Run it from the x64 Native Tools prompt:

```
powershell -ExecutionPolicy Bypass -File tests\perf\measure_windows.ps1
```

## Baseline: Linux virtual machine, no GPU

Recorded 2026-12-30. GCC 13 release build, one core of an Intel Xeon at 2.60 GHz, 4 GB. These show which parts are slow; they are not what a desktop machine does, painting least of all.

### Painting

Weston headless, 1600 x 1000, Mesa software OpenGL, page fitted (39%).

| Drawing | One paint |
|---|---|
| Empty document | about 40 ms |
| 10,000 shapes | 6.6 to 8 s |
| 10,000 shapes, 100 see-through groups | 5 to 11 s |

The times swung too much between lines to say what the see-through groups cost.

### Logic (median)

| What | Time |
|---|---|
| List all shapes (again after every edit) | 0.2 ms |
| Paint steps (every paint) | 0.6 ms |
| Click on the art | 7 ms |
| Click on empty pasteboard | 17 ms |
| Select all | 1 ms |
| Selection box, all selected (every paint) | 3 ms |
| Snap targets (start of a drag) | 6 ms |
| Drag step, 100 shapes | 0.02 ms |
| Drag step, 1,000 shapes | 0.6 ms |
| Drag step, all 10,000 | 52 ms |
| Drag start and end, all 10,000 | 66 ms |
| Copy of the document before a save | 4 ms |
| Write / read `.litevector` | 18 / 16 ms |
| Write SVG / PDF | 21 / 52 ms |
| Render PNG pixels, 1x | 380 ms |

## Baseline: Windows

Recorded 2026-12-30. MSVC 19.50 x64 release build, AMD Ryzen 7 7700, NVIDIA GeForce RTX 4070 SUPER (the machine also has AMD Radeon graphics). Default window, page fitted.

| Drawing | Paint, median (p95) | Frame, median |
|---|---|---|
| Empty document (42%) | 0.11 ms (0.14) | 16.7 ms |
| 10,000 shapes (39%) | 102 ms (104) | 111 ms |
| 10,000 shapes, 100 see-through groups (39%) | 133 ms (135) | 141 ms |

| Logic (median) | Time |
|---|---|
| List all shapes | 0.1 ms |
| Paint steps | 0.4 ms |
| Click on the art | 6 ms |
| Click on empty pasteboard | 14 ms |
| Select all | 1 ms |
| Selection box, all selected | 2 ms |
| Snap targets | 3 ms |
| Drag step, 100 / 1,000 / 10,000 shapes | 0.02 / 0.6 / 44 ms |
| Drag start and end, all 10,000 | 62 ms |
| Copy of the document before a save | 4 ms |
| Write / read `.litevector` | 19 / 14 ms |
| Write SVG / PDF | 18 / 41 ms |
| Render PNG pixels, 1x | 318 ms |

## Panning, before step 11.7's pan reuse

Recorded 2026-12-31 on the same Windows machine with `measure_windows.ps1`. The goal is a frame median of 33 ms or less.

| Pan | Zoom | Paint, median (p95) | Frame, median (p95) |
|---|---|---|---|
| `big.litevector`, 125% of fit | 49% | 79 ms (88) | 89 ms (97) |
| `big.litevector`, 250% of fit | 98% | 23 ms (26) | 32 ms (35) |
| `big-see-through.litevector`, 125% of fit | 49% | 93 ms (108) | 102 ms (117) |

## Panning, with step 11.7's pan reuse

Recorded 2027-01-01, same machine and script. The frame time is now the screen's refresh (60 Hz), within the goal of 33 ms.

| Pan | Paint, median (p95) | Frame, median (p95) |
|---|---|---|
| `big.litevector`, 125% of fit | 4.3 ms (8.2) | 16.4 ms (19.1) |
| `big.litevector`, 250% of fit | 1.9 ms (4.3) | 16.5 ms (19.2) |
| `big-see-through.litevector`, 125% of fit | 4.8 ms (10.0) | 16.5 ms (19.5) |

A full repaint is unchanged: about 100 ms, and 130 ms with see-through groups.

## After step 10.2

Recorded 2026-12-31 on the same Windows machine.

| Windows, 10,000 shapes | 10.1 | 10.2 |
|---|---|---|
| Click on empty pasteboard | 14 ms | 0.36 ms |
| Click on the art | 6 ms | 0.16 ms |
| Drag step, all selected | 44 ms | 2.7 ms |
| Drag start and end, all selected | 62 ms | 23 ms |
| Full repaint | 102 ms | 100 ms |
| Full repaint, see-through groups | 133 ms | 130 ms |

- Selection, tools and guides are on their own canvas, so they no longer repaint the artwork.
- An edit repaints only the area it changed. These timings force full repaints, so they do not show that gain.
- Still slow: panning, zooming and editing most of a large drawing repaint every visible shape.
