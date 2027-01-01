# Friking Shark: web build, touch controls, performance, browser saves

## Context

`master` is a desktop OpenGL 1.x/2.x game. The stash and `build-old/` hold a web build that needs prebuilt gl4es, GLU and alut libraries, comments out native build steps, and ships 60 MB data plus 16 MB wasm. It has no touch controls and no saves. Goal: a branch `web`, based on `master`, that

- builds with one script, uses a real Emscripten main loop, no ASYNCIFY, no gl4es,
- is playable on phones,
- keeps settings, saved games and high scores in `localStorage`,
- is faster on native and web, measured.

**Your decisions:** web-only shim on WebGL2; D-pad only, like Raptor; one lossless download.

**Assumed:** the editors and test tools (`EntityEditor`, `FormationEditor`, `ScenarioEditor`, `BSPDebugger`, `IATestSystems`) stay native only. X11 stays the native default; I build and measure with `-DSDL=ON`.

| Source | Reused | Not reused |
|---|---|---|
| Stash | fallback for `GLOB_ONLYDIR`, static SDL2 build, flat resource folder, core GL names instead of `ARB`/`EXT`, no alut | gl4es, forced `set(SDL ON)`, commented-out install and packaging, renamed GLee pointer, `glGetShaderiv`/`glDeleteShader` called on programs |
| `../astromenace` (`web` branch) | `src/core/graphics/gles/shim.*` as starting point, `web/build.sh`, `page.js` (download, `gunzip()`, cache), `test.mjs` | |
| Raptor page | key layout, look, "Click here to load" | |

## Step 0: branch

Create `web` from `master`, commit this plan as `docs/web-plan.md`. One commit per step, nothing pushed unless you ask. The stash and `build-old/` are never changed. `.gitignore` gets `/build*/`.

## Step 1: build system and dependencies

**Which dependencies are really needed:**

| Library | Used for | Result |
|---|---|---|
| GLU | `gluPerspective`, `gluPickMatrix`, `gluBuild2DMipmaps`; `gluProject`/`gluUnProject` in `IATestSystems` | Remove everywhere: small own matrix functions, `glGenerateMipmap` |
| alut | `LoadWav()` only. No config names a WAV file, and `alutInit()` is never called, so it could not work | Remove everywhere |
| SDL2_ttf | "System" font (F4 info, editors) | Native only; on web F4 uses the game's texture font |
| GLee | Loading GL extensions | Native only |
| `rt`, `PNG_LIBRARY` | Nothing (`stb_image.h` loads images) | Remove |
| vorbisfile, vorbis, ogg, OpenAL | All sounds and music | Keep; Emscripten ports on web |
| gl4es | Stash only | Not needed |

- `CMakeLists.txt`: `Release` by default, an `EMSCRIPTEN` branch, modern minimum version. Install and packaging rules stay.
- `GameRunTime/SystemModule.cpp`: leave editors out of `GO_ALL_CLASS()` on web.
- `web/build.sh`, emsdk 6.0.12 from `~/git/vendor/emsdk` (the stash build's toolchain), output in `build-web/dist`.
- Add `--bench` (fixed seed and time step, demo plus one level; prints average and 95th-percentile frame time) **before** other changes. This gives "before" numbers and reference screenshots.

## Step 2: main loop without ASYNCIFY

Every dialog runs its own nested loop: `CGameDialogBase::Execute()` → `EnterGUILoop()` → `COpenGLViewport::EnterLoop()`.

- **`GameEngine.cpp`:** split `Run()` into start, frame and shutdown. Native keeps its `while`; web uses `emscripten_set_main_loop`.
- **`COpenGLViewport`:** move the loop body into `ProcessFrame()`, used by both.
- **`CGameDialogBase`:** new `ExecuteAsync(parent, onDone)`. The dialog opens, and `onDone(result)` runs after it closes, outside the event handler. Only the topmost popup gets input already, so dialogs stay modal. `Execute()` remains for the editors.
- **Convert the game's 13 dialogs:** main, game and options menu, audio, controls, key capture, level options, load, save, confirm, high scores, credits, game over. The `do … while` menus in `MainWindow.cpp` become small functions that reopen the menu.
- **Same code on native and web**, so native testing covers it.

**Two traps:**
- `OnScenarioFinished()` opens two dialogs from *inside* `CGameInterface::OnDraw()`, which then starts the closing curtain. That needs a new waiting state, or the curtain would close behind the dialogs.
- `DetectDrag()` is another nested loop, used by text fields and lists. On web it returns "no drag"; only selecting text by mouse is lost.

On web, "Exit" is hidden. Drawing uses requestAnimationFrame.

## Step 3: WebGL2 shim

New `GameGraphics/GLES/`, web only, adapted from AstroMenace and reduced to what the game calls:

- matrix stacks, `glPushAttrib`, client arrays, `glBegin`/`glEnd`, quads as triangles, one simple shader for the interface;
- consecutive `glBegin` blocks with equal state are joined, so a line of text is one draw call;
- lights, material, fog and shadow planes become uniforms, sent only when changed;
- unsupported calls are logged in debug builds.

**Shaders** stay single-source in `Demo/Resources/Shaders/`. `COpenGLShader` converts them when loading: version line, `in`/`out`, `gl_LightSource` and similar to own names, `shadow2DProj` to `textureProj`.

**Other changes:** `glMapBuffer` → `glBufferSubData` (`OpenGLModel.cpp`), sized depth format and core framebuffer calls (`OpenGLTexture.cpp`). The fixed-function shadow path is not ported, as web always has shaders.

## Step 4: page and data

- `web/index.html`, `page.js`: Raptor style; "Click here to load" with size (also unlocks sound), progress, and messages for errors, crash, lost graphics and missing WebGL2.
- **Data:** one gzipped package, estimated 35 to 40 MB instead of 60, kept in the browser cache. Only used files: no `.ase`, `.blend`, `.xcf`, editor folders or font.
- **Collision trees (`.gbs`):** the game builds them when they are missing, for at least 93 models. The build script makes them natively and packs them. First check that the 64-bit file layout loads in wasm32; otherwise generate them with a wasm build in Node.
- **Size:** the canvas follows the window, pixel ratio capped at 2. `GameInterface.cpp` sizes the play area by height only; also limit it by width, or portrait phones would cut it off.
- **Hidden tab:** open the game menu and suspend audio.
- **Keys:** fire is left Ctrl and "up" is also W, so **Ctrl+W would close the tab**. Bomb is left Alt, which opens browser menus. Web defaults add Space for fire and B for bomb, and the page text names only those.

## Step 5: touch controls

- **Left:** D-pad as on Raptor, sliding between keys, two keys at once for diagonals. **Right:** large Fire, smaller Bomb. **Top:** pause, which opens the game menu.
- **Landscape:** beside the play area, which is only 0.7 times as wide as high, so nothing is covered. **Portrait:** below the picture.
- **Menus:** tap directly, through SDL's touch-to-mouse events. D-pad and fire are hidden.
- **Wiring:** the page calls one exported function with a button mask. `CPlayerManager::CheckKey()` also checks the matching *action*, so changed key bindings never break touch.
- **High score name:** an HTML text field that feeds the game's own field.
- A real key press hides the controls, the next touch brings them back.

## Step 6: saving to localStorage

Everything is in two text files, `../Player/PlayerProfiles.cfg` (volume, keys, current game, saved games) and `HighScores.cfg`, written only in `CMainWindow::Destroy()`. A browser tab never gets there.

- Move the writing into `CMainWindow::SavePlayerData()`. Call it after options, save, level start, checkpoint, lost life and high score, and when the tab is hidden. Native gains too: a crash no longer loses progress.
- On web, copy both files between `localStorage` (`frikingshark.*`) and the in-memory file system. File formats stay the same. "Continue" then works after a reload.
- Blocked or full storage: tell the player once, carry on.

## Step 7: performance

Measured one by one with `--bench`; only what helps stays.

| Found in the code | Applies to |
|---|---|
| `ReloadShaders()` creates every shader combination: by my count 1,728 with 8 texture units. About 1,300 of them get a new matrix **every frame**, through string lookups. Create on first use, and update only shaders in use | both, probably the largest CPU gain |
| `glFlush` and `glFinish` before every swap (`COpenGLViewport::Render`) | both |
| Particle, line and point buffers (36 to 57 kB each) are allocated and freed each frame. Reuse them, and stream particles through a vertex buffer | both |
| Matrices read back with `glGetDoublev` | both |
| `glPushAttrib(GL_ALL_ATTRIB_BITS)` for single lines and clears | both |
| Every texture also stays in normal memory: up to 124 MB if all are loaded. Keep only fonts and terrain colour maps | both, important on phones |
| No default build type, `-fPIC` in static builds, no LTO | both |
| Shadow map: 1024² with 5 samples per pixel; "Phong" and normal maps | phones only, as reduced defaults |
| `printf` for each loaded file | web, loading time |

## Verification

Independent scenarios and builds run in parallel, each about a minute; benchmarks run alone so that results are reliable.

1. **Native:** SDL, X11 and address-sanitizer builds. Play through all dialogs, death, game over, high score, level change. Each editor still starts. Screenshots against step 1.
2. **Web:** `web/test.mjs` drives `thorium-browser`: load → options → key binding → start → fire, bomb → pause → save → game over → name → high scores. Fails on console errors, WebGL errors or aborts. Screenshots of all 5 levels against native: shadows, water, fog, sky shadow.
3. **Phone emulation**, both orientations and rotation: D-pad diagonals with fire held, bomb, pause, menus, name field.
4. **Saves** survive a reload: volume, key, saved game, "Continue", high score. Also with storage blocked.
5. **No ASYNCIFY or JSPI** in the link flags.
6. **Numbers** in `docs/web-performance.md`: native before/after; web against `build-old/` (download, wasm, load time, frame time, draw calls).
7. **By hand (you):** a round on a real phone.

Finally, a "Web" section in `Readme.txt`.

## Risks

- **Shader conversion** must match the built-in lighting values exactly, hence the screenshot comparison per level.
- **Dialog conversion** touches the whole menu flow on native as well. It is its own commit and tested before rendering work starts.
- **Phone memory:** if it is still too much after step 7, phones can use half-size textures.

## Not included

Editors on web, dragging to steer, gamepads, lossy assets, and deployment to midzer.de.
