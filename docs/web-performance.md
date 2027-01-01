# Performance

Measured on a desktop PC with a real graphics card. Numbers are averages per frame, in milliseconds.

## How to measure

`GameEngine --bench` plays the menu background and then one level with a fixed time step and fixed random numbers, and prints the frame times.

| Option | Meaning |
|---|---|
| `--bench-level N` | Level, 1 to 5 |
| `--bench-checkpoint N` | Start at this checkpoint |
| `--bench-demo-frames N`, `--bench-frames N` | Length of both parts |
| `--bench-shots FOLDER` | Also saves screenshots |

"cpu" is the time the program needs, "total" also waits for the graphics card. Use `vblank_mode=0` to switch off vertical sync with Mesa. In the web version, options go into the address: `?arg=--bench&arg=--bench-level&arg=3`.

## Native, before and after

SDL version, release build, 1280 × 720 window. "Before" is `master` plus the benchmark.

| | cpu before | cpu after | total before | total after |
|---|---|---|---|---|
| Menu background | 1.40 | 0.35 | 3.02 | 1.91 |
| Level 1 | 1.61 | 1.01 | 2.92 | 2.27 |
| Level 3 | 1.84 | 1.19 | 3.27 | 2.47 |

Repeated runs differ by up to 25 %. Peak memory in level 3, with software rendering, went from 345 to 309 MB when textures stopped keeping a second copy.

## Web, old and new

"Old" is the earlier build with gl4es and ASYNCIFY. Both ran in Thorium from a local web server, so the time to load leaves out the download. CPU time comes from the browser's profiler, at 60 pictures per second.

| | Old | New |
|---|---|---|
| Data | 59.8 MB | 40.4 MB |
| Program (wasm) | 16.0 MB | 2.2 MB |
| First picture after | 4.7 s | 1.7 s |
| CPU, menu | 12.6 ms | 0.8 ms |
| CPU, start of level 1 | 11.6 ms | 0.9 ms |
| Draw calls, menu / level 1 | 72 / 73 | 24 / 44 |
| WebGL calls, menu / level 1 | 941 / 951 | 179 / 280 |

The old page shows a smaller picture (640 × 480) than the new one (1280 × 720 here), so the new version has more pixels to draw, not fewer.

## What helped

- **Shaders on first use.** Every combination of options was created at the start, and about 1300 shaders were updated in every frame. Only a few are ever drawn with.
- **No `glFinish()`** before a frame is shown.
- **Buffers used again** for particles, lines and points.
- **No second copy of textures** in main memory, except for the one loaded last, which fonts and terrain colour maps read.
- **Web only:** text and other small drawings with the same state are joined into one draw call, and uniforms are only sent when they change.
- **Web only:** the collision trees are in the package, so they aren't calculated while loading.

## What didn't

- **Link time optimisation:** same speed within the accuracy of measurement, and the same size on the web. It also warns about classes that have the same name but different contents in several modules, so it would be a risk.

## What is left

- About a third of the loading time on the web is decoding music and sounds. Decoding music while it plays would avoid it.
- No single function stands out in the CPU profile any more.
- Nothing was measured on a phone yet.
