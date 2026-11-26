# LIGHTWELL — Technical Specification

Read `PLAN.md` first. The engine shell is GLOWTIDE's, and `..\Glowtide\docs\TECH_SPEC.md` (called **GT-TS** below)
still describes every part that is copied. Where this file is silent, GT-TS and the forked code hold. Signatures here
are sketches: the forked code and the pinned headers are the truth.

| Section | Holds |
|---|---|
| 1 | The fork: what to copy from GLOWTIDE and RAVEFORM, the rename map, what to delete |
| 2 | Build, scripts, app arguments |
| 3 | Simulation |
| 4 | Input |
| 5 | Renderer, tiers, the cut order |
| 6 | The view |
| 7 | Audio and the song clock |
| 8 | Verification and performance |
| 9 | Game layer: states, save, the updater |
| 10 | Traps |

---

## 1. The fork

Sources: `D:\Stuff\DevFolder\Android_Games\Glowtide` (`main`, `dff405a`) and `...\Raveform` (`main`, `6759ff5`). Copy
from their working trees (check each is on `main` first; never GLOWTIDE's `margin-pass`). Do not copy `.git`, `build`,
`captures`, `keys`, `.netlify`, `node_modules`, `third_party`, or `docs` (except GLOWTIDE's `LICENSES.md` as a base).

### 1.1 Rename map

| GLOWTIDE / RAVEFORM | LIGHTWELL |
|---|---|
| `glowtide`, `Glowtide`, `GLOWTIDE` (project, targets, strings, file names) | `lightwell`, `Lightwell`, `LIGHTWELL` |
| namespace `gt` (and `rf` in files taken from RAVEFORM), libraries `gt_core`, `gt_sim`, `gt_audio` | `lw`, `lw_core`, `lw_sim`, `lw_audio` |
| Prefix `GT_` (`GT_ROOT`, `GT_BUILD_NUMBER`, `GT_APP_ID_SUFFIX`, `GT_KEYSTORE*`, …) and `RF_` | `LW_` |
| `dev.glowtide.game`, `GlowtideActivity` | `dev.lightwell.game`, `LightwellActivity` |
| Log tags `GLOWTIDE`, `GTBENCH`, `GTSIM`, `GTLIFE` | `LIGHTWELL`, `LWBENCH`, `LWSIM`, `LWLIFE` (`FLOW` stays) |
| `rockenrooster/glowtide` (`platform::kReleasesUrl`, the Java updater, the workflow, the scripts); asset names `glowtide.apk` | `rockenrooster/lightwell`; `lightwell.apk`, `lightwell.apk.sha256`, `lightwell-symbols.zip` |
| Web port 8091, storage keys `glowtide:*`, the Netlify project `glowtide` | 8093, `lightwell:*`, `lightwell` |
| Lock file's first word `glowtide-<phase>` | `lightwell-<phase>` |
| Version 0.2.0 | 0.1.0 (CMake `project()` and `android/app/build.gradle` kept equal) |

After the rename, `rg -i "glowtide|raveform|\bgt_|GT_|RF_|gt::|rf::" --glob '!docs/**' --glob '!design/**'` finds
nothing but the lines that credit the sources (README, LICENSES, file headers saying where a file came from).

### 1.2 From GLOWTIDE, file by file

| Path | Action |
|---|---|
| `CMakeLists.txt`, `cmake/*` | Copy, rename; source lists rewritten as files arrive; add the embedding of `design/*` (RAVEFORM's CMake shows how it embeds its design data) |
| `scripts/*.ps1`, `fetch-deps.sh` | Copy, rename. `fetch-deps.ps1` clones SDL from `..\Glowtide\third_party\SDL` at the pinned commit. Drop `simhash-android.ps1`'s level list (point it at `--sim determinism`), `serve-web.ps1`'s `-MoveTo`, `review.ps1`'s picture sets (new ones, 8.1) |
| `android/` (Gradle project, manifests, the `github` manifest overlay, `game_mode_config.xml`, styles) | Copy, rename the package and the activity; portrait stays; icons regenerated in P6 |
| `.github/workflows/release.yml` | Copy, rename (job, asset names, secrets `LW_KEYSTORE_BASE64` …); dormant until the repository exists (P3) |
| `web/shell.html`, `manifest.webmanifest`, icons | Copy, rename; remove the `#import=` save migration; a dark loading screen in the palette of Track 1 |
| `tools/*.py`, `tools/web_check.mjs` | Copy (`band_table.py` not); `make_icon.py` redrawn in P6 |
| `src/core/*`, `src/platform/*` | Copy |
| `src/gfx/gl.*`, `shader.*`, `target.*`, `text.*`, `font_atlas.inc`, `font_metrics.inc`, `debug_draw.*`, `frame_uniforms.h` | Copy |
| `shaders/prelude*.glsl`, `text.*`, `panel.*`, `debug.*`, `fullscreen.vert` | Copy; every other shader is new or from RAVEFORM |
| `src/audio/mixer.*`, `synth.*`, `src/game/audio_out.*` | Copy; `PadSet`, `musicStep`, `setWorld` go; section 7 comes |
| `src/game/app.*`, `ui.*`, `save.*`, `input.h`, `bench.*`, `feedback.*` | Copy, adapt |
| `src/game/screens.cpp`, `game.*`, `pictures.cpp` | Copy as the skeleton (screens, the flow test, the picture table), then rewrite; `drawLevels` and everything about levels goes |
| `src/gfx/renderer.*`, `mesh.*`, `camera.*`, `palette.*`, `src/game/view.*`, `hud.*`, `src/sim/*` | Not copied: new |
| `src/tools/headless.cpp`, `tests.cpp`, `audio_render.cpp` | Copy as skeletons |

### 1.3 From RAVEFORM, file by file

| Path | Action |
|---|---|
| `android/app/src/main/java/dev/raveform/game/ApkUpdater.java`, `ApkInstallReceiver.java` | Copy over GLOWTIDE's copies, rename the package, the repository and the asset names. Call `ApkUpdater.cleanup(this)` from the activity's `onCreate`, as `RaveformActivity` does |
| `RaveformActivity.java`: `checkForUpdate`, `startUpdate`, `nativeUpdateFound`, `nativeUpdateProgress` | Compare with `GlowtideActivity`'s; keep GLOWTIDE's activity (it is the OpenGL one) with RAVEFORM's updater methods where they differ. The native side stays `platform::checkForUpdate / startUpdate / updateProgress` |
| `design/palettes.json`, `vector_font.txt`, `look.json` | Copy to `design/`, unchanged; embed at build time |
| `src/core/json.h`, `json_doc.*`, `src/content/palette.*`, `src/game/oklch.h` | Copy, rename: the palette loader. From `content/look.*` take only the fields section 5.8 reads |
| `src/gfx/vector_font.*` | Copy, rename: it turns `vector_font.txt` into line segments. Its drawing calls go to this renderer's capsule batch |
| `src/gfx/web/renderer_gl.cpp`; `shaders/capsule.*`, `glow.*`, `bloom_down.frag`, `bloom_up.frag`, `bloom_final.frag`, `composite.frag` (with their `#ifdef RF_WEB` parts; `cmake/GlslToEs.cmake` shows the conversion) | Port the capsule batch, the soft-light batch, the bloom chain and the composite into this renderer (5.6, 5.8). Not the class, not the afterglow, distortion or priority layer |
| `src/game/lattice.*` | Copy, adapt to a 10 × 23 node wall (5.6) |
| `src/audio/reverb.*`, `dsp.h` | Copy, rename |
| `src/audio/audio_device_web.cpp`, `docs/WEB.md` | Read; port only if 7.6 says so |
| `docs/RELEASE_PIPELINE.md` | The model for ours (P3) |

Record in `PROGRESS.md` ("Forked from") what was copied and at which commits.

---

## 2. Build, scripts, app arguments

GT-TS 2 holds: one CMake tree; desktop by llvm-mingw clang; Android by Gradle with the pinned NDK; the browser by
Emscripten from the shared emsdk; PowerShell scripts wrap all three and dot-source `scripts\env.ps1` (4 cores, silent,
off screen, the tool paths).

- **The browser build exists from P0** and is part of every phase's exit. One thread.
- App arguments: GLOWTIDE's set (GT-TS 2.5), with `--level` gone. New: `--track N` (start Track), `--bot
  play|sloppy|fast`, `--seed N`, `--tier low|medium|high|auto`, `--reduce-flashing`, `--fast-forward S` (S seconds of
  play before the first frame), `--script <moves>` (a scripted list of placements, for pictures), `--mute <names>`
  (analysis pictures: `hall, shaft, wall, floor, cells, cores, lines, debris, bloom, hud`).
- Exit codes and log tags as GLOWTIDE's, renamed.
- Headless tool `lightwell_headless`: `--sim determinism` (two runs of one seed, hashes a tick apart), `--sim soak
  --minutes M --policy P --seed N` (one `LWSIM` JSON line: rows, level, score, chains by length, Drops, minutes
  survived), `--sim stats --seeds 20` (the same over many seeds, a table), `--render-audio <name> --out x.wav`.

---

## 3. Simulation (`src/sim`)

No SDL, no GL, no audio, **no floating point**, no allocation, no clock. One `World`, stepped once a tick. A few
hundred lines.

### 3.1 Data

```cpp
namespace lw::sim {
constexpr int kW = 9, kH = 18, kRows = kH + 4;
enum class Shape : u8 { Rod, Elbow, Beam, Slab, Tee, HookL, HookR, StepL, StepR, FlagL, FlagR, Cup, Cross, Count };
struct Cell   { u16 piece; u8 hue; u8 grad; };            // piece 0 = empty; hue 0..2; grad 0..255 along the shard
enum class Phase : u8 { Falling, Lit, Settled, Over };    // Settled: waiting for the next shard's arrival tick
struct Active { Shape shape; u8 rot; i8 x, y; u8 hue, resets; u16 restTicks; bool kickedUp; };
struct Input  { bool left, right, soft; u8 presses; i8 dragCols; };   // presses: TurnCW, TurnCCW, Slam, Keep, Drop
struct World {
    void init(u64 seed, int startTrack);
    void step(const Input& in);                           // one tick
    u64  hash() const;
    // read by the view: cells, active, landing row, keep, next[3], score, rows, level, track, gain, armed, section,
    // tick, beat phase, and this tick's events
};
}
```

Shapes come from one table of strings (GAME_DESIGN 3.1); the four turns of each are generated at `init`.

### 3.2 The tick

In order: read input (turns, sideways moves with the key repeat, KEEP, soft drop, SLAM, the Drop's press) → gravity →
resting and lock → advance the beat phase → scheduled things whose tick has come (a burst, a chain step, the Drop, an
arrival, a section or Track change) → emit events. `dragCols` moves the shard that many columns, one at a time,
stopping at the first blocked one.

### 3.3 The beat

`beatPhase` is a `u32`; every tick adds `beatInc = round(bpm × 2^32 / 3600)`. A wrap is a beat; the top bit's change is
a half beat; a 2-bit counter of wraps is the beat in the bar. A Track change takes its new `beatInc` on a bar line.
`World::ticksToNext(grid, minTicks)` answers "the first beat (or half beat) at least `minTicks` away" by stepping the
phase forward: bursts, chain steps and the Drop are scheduled with it and stored as tick numbers.

### 3.4 Break and fall

GAME_DESIGN 5.3, exactly. Pieces are numbered from a `u16` counter that restarts when the well is empty (a run cannot
hold 65,535 at once). Splitting is a flood fill over at most 198 cells; falling is the repeat-until-still loop, bottom
row first, left to right. Everything happens in the burst's own tick; the events say how far each piece fell.

### 3.5 Events

A fixed array a tick: `Arrived`, `Moved`, `Turned`, `Locked{slam, rowsFallen}`, `Lit{rows, atTick}`,
`Burst{rows, step, cells…}`, `Fell{piece, rowsDown}`, `Gain`, `Armed`, `DropQueued{atTick}`, `DropFired{cells…}`,
`Section{which, atTick}`, `LevelUp`, `TrackChange{track, atTick}`, `Danger{level}`, `EmptyWell`, `Score{points}`,
`Over`. **Anything that will happen on a beat is announced when it is scheduled, with its tick**: the view sends its
sound ahead (7.4).

### 3.6 Determinism and the bot

Its own random stream (GLOWTIDE's `core/rng.h`), no unordered iteration. `hash()` digests the whole state; the unit
tests and `--sim determinism` compare runs; a phone's hash is compared with the PC's (GLOWTIDE's simhash script).
`sim/bot.*` is GAME_DESIGN 13: it reads a `World` and writes an `Input`.

---

## 4. Input (`src/game/input.*`)

Touch is turned into `sim::Input` by one small state machine a finger (the first finger only; others are ignored
except on the DROP, pause and KEEP controls): down position and time, travel, dominant direction over the last 80 ms,
columns already sent. Sizes are in cells of the well as drawn, so they scale with the screen. Keys go through SDL's
key events; the repeat is the simulation's (3.2), not the system's. UI controls take a touch before the gesture area.

---

## 5. Renderer (`src/gfx`)

### 5.1 Rules

OpenGL ES 3.0 core only, the same shaders on Android, Windows and WebGL 2 (GT-TS 5.1 and its precision rules). Forward
shading, HDR, linear light. No heap allocation in a frame; instance buffers are fixed and orphaned each frame. Every
GPU object can be rebuilt after the context is lost (Android background, a browser's lost context).

HDR colour format, first that the context supports: `GL_R11F_G11F_B10F` (`EXT_color_buffer_float`), `GL_RGBA16F`
(`EXT_color_buffer_half_float`), else `GL_RGBA8` with the scene scaled by 1/8 (the light clips; log it).

### 5.2 Frame structure

| # | Pass | Target | Draws |
|---|---|---|---|
| 1 | Shadow | 1024² depth | Cells and debris from the key light (an orthographic view from the oculus, tipped 8° forward) |
| 2 | Hall | ¼ resolution HDR | The hall (5.6), then a 9-tap blur in each direction: this is the depth of field |
| 3 | Mirror | ½ resolution HDR + depth, mipmapped | The well mirrored in the floor plane: cells (no refraction), frame, wall lines |
| 4 | Scene, opaque | Full resolution HDR + depth | The hall as a full-screen quad; the shaft's far half; the floor (reads 3); the wall; the frame |
| 5 | Copy | ½ resolution HDR | Pass 4's colour, for refraction |
| 6 | Scene, glass and light | The same as 4 | Cells, the falling shard, debris (they read 5); then additive: capsules, soft lights, the shaft's near half, motes |
| 7 | Bloom | ½ down to 1/64 | RAVEFORM's chain: down-sample six times, up-sample with its weights |
| 8 | Composite | An 8-bit target (the back buffer on Low) | Scene + bloom → vignette → exposure → tone map → grade → grain → sRGB encode |
| 9 | Anti-aliasing | The back buffer | FXAA from 8 |
| 10 | HUD | The back buffer | Panels, stroke text, small text; never bloomed |

About 40 draw calls. Cells, debris and lines are instanced.

### 5.3 The cell shader

One mesh: a cube with bevelled edges (about 200 triangles), instanced once a cell. An instance carries its position,
two colours (the gradient's ends at this cell), the core level, a state, and two masks: which of its four sides are
fused to the same piece, which of its eight neighbours are taken.

- **Fused sides.** In the vertex shader a fused side's bevel is pushed flat to the cell's edge, so a piece is one body.
- **Reflection.** `textureLod(envCube, reflect(−V, N), roughness × maxMip) × F`, Schlick's `F` with `F0` 0.04 (glass)
  or the tint (the mirror glass of Track 9); plus the key light's highlight (GGX) times the shadow.
- **Refraction.** The opaque copy (pass 5) read at the fragment's screen position shifted by the view-space normal's
  xy × 0.04 of the screen height, times the tint to the power of the absorption. High: three reads, one a colour
  channel, shifted 0.9, 1.0, 1.1 (dispersion). Low: the hall texture instead of pass 5.
- **The core, analytic.** In the cell's own space (the cube is ±0.5) take the ray from the fragment along the view
  direction refracted at the surface; intersect it with the core box (half-size 0.28, stretched to 0.5 toward each
  fused side, so a piece's core is one continuous bar) by the slab test; `core = coreColour × (1 − exp(−thickness ×
  6))`, white where the thickness is greatest. Add a halo `hue × exp(−d² / 0.05)` from the ray's closest distance `d`
  to the cell's centre. This is the whole "light inside glass" look; it is `highp` and about fifteen operations.
- **Occlusion.** A taken neighbour darkens the faces and bevels beside it (a term from the neighbour mask); no screen-
  space pass.
- **Light from neighbours.** The light grid (5.5) at the fragment's position, times 0.5.
- **States.** Lit rows: the core white, veins from a 3D noise lookup rising with the fuse. Just locked: a rim term.

### 5.4 The environment

One cube map a Track, 128² a face with mips, drawn at the Track's start by a shader from the Track's parameters (the
far wall's gradient, the oculus as a bright disc overhead, strip lights, the palette's colours), then each mip blurred
from the one above (a cheap stand-in for prefiltering; fine for these roughnesses). Building it is spread over frames:
one face or one mip a frame. A Track change cross-fades two cubes over two bars.

### 5.5 The light grid

Two 16 × 32 HDR textures covering the well and a margin. Each frame the CPU writes every cell's core colour × level
into the first (198 texels), plus the falling shard and any burst flash; the second is its 5 × 5 blur. The wall, the
floor, the frame and the cells read the blurred one: cores light what is near them, in their colours, and a burst
lights the room. A third, one-channel texture of the same size holds what is taken, blurred: the wall darkens behind
the stack (contact shadow on Low, where there is no shadow map).

### 5.6 The rest of the scene

- **Wall.** A quad with a dark stone shader (two noise octaves for roughness, the light grid, the shadow). On it the
  lattice: RAVEFORM's spring grid, 10 × 23 nodes on the cell corners, drawn as capsules 3D-placed just off the wall;
  impulses from locks and bursts; colour and heat by GAME_DESIGN 8.2.
- **Frame.** Boxes built in code; metal (roughness 0.35) with emissive strips (GAIN, the Track's rows) as instanced
  quads that feed the bloom.
- **Floor.** A quad; reads the mirror target at a mip chosen by the distance from the well (sharp at its foot, soft
  farther out), times Fresnel; up to four ring ripples (uniforms) bend the lookup; the light grid's bottom row adds
  colour. Track 2's water adds a slow swell to the same normal.
- **Hall.** About forty instanced boxes (pillars, beams), the far wall's gradient, forty light discs; per-Track
  parameters. Drawn small and blurred (pass 2), it costs almost nothing and never needs detail.
- **Shaft.** Eight camera-facing strips inside the cone, additive, two scrolling noise lookups, split into a far half
  (before the cells) and a near half (after), so no depth read is needed. High: a ¼-resolution pass that marches 12
  steps down the cone and reads the shadow map, so the stack throws shadows through the haze and a burst lets light
  through.
- **Lines and soft lights.** RAVEFORM's capsule (two colours, round or flat ends, width in reference px) and Gaussian
  disc, placed in 3D: sparks, rings, the landing light, the streak of a SLAM, pools.
- **Debris.** At start the cube is cut by three jittered planes into eight convex pieces (eight small meshes). A burst
  cell throws 4, 7 or 10 pieces by tier (repeats allowed), each with a velocity away from the row's centre and up,
  gravity, spin, one bounce on the floor, 0.6–1.0 s of life, shrinking to nothing in the last 0.15 s. The cell shader
  without the core, with hot broken faces.

### 5.7 The camera

GAME_DESIGN 8.2. One perspective camera; in a wide window the vertical view stays 30° and the hall fills the sides.
The safe area (notch, gesture bar) moves the HUD, never the well.

### 5.8 Composite

RAVEFORM's, from `design/look.json`: bloom sigmas and weights, the tone map, the grade, the vignette. Its GL code is
`renderer_gl.cpp`'s composite and `composite.frag`'s `RF_WEB` path (the canvas is 8-bit without sRGB encoding there:
keep the shader encode on every platform, so pictures match).

### 5.9 Tiers

| | Low | Medium | High |
|---|---|---|---|
| Refraction | The hall texture | The opaque copy | The opaque copy, with dispersion |
| Mirror (pass 3) | ¼ resolution, cells only | ½ resolution | ½ resolution, with debris and lines |
| Shadow map | None (5.5's contact term) | 1024², 4 taps | 2048², 9 taps |
| Bloom scales | 4 | 5 | 6 |
| Shaft | 4 strips | 8 strips, motes | Marched with shadows, motes |
| Debris a cell | 4 | 7 | 10 |
| Anti-aliasing (pass 9) | Off (pass 8 writes the back buffer) | FXAA | FXAA |
| Aberration, grain, burst distortion | Off | On | On |
| The hall (pass 2) | Every fourth frame | Every frame | Every frame |

Choice: `tier.txt` in the save folder. First launch on Android: behind the loading card, `bench_burst`'s scene runs
one second a tier from High down; the first tier whose late share is under 2% is kept. The browser: Medium on a touch
screen, High otherwise (no timers there; RAVEFORM's rule). SETTINGS, LOOK overrides; `--tier` overrides for a run.
Pictures and tests use High unless told.

### 5.10 The cut order

When the floor phone misses the contract on Low, cut in this order, measure after each, stop when it passes, record it:
shadow taps → mirror to ⅛ → bloom to 3 scales → debris to 3 a cell → the hall every eighth frame → the light grid's
blur on alternate frames → the refraction read (glass shows the environment only) → **last, with the owner's OK:** the
scene at 0.8 of native with the HUD at native.

Starting budget on the floor phone at Medium, in ms: shadow 0.6, hall 0.4, mirror 1.0, scene 5.5, bloom 1.8,
composite and FXAA 1.2, HUD 0.3. Measure each pass with timer queries where the driver has them (GT-TS 8.3).

---

## 6. The view (`src/game/view.*`)

The rules are instant; the view makes them move. It owns everything that is not rules: the falling shard's smoothed
position and turn, each cell's flash, pieces in mid-fall (a `Fell` event starts a fall under gravity that must end
before the next scheduled tick; it lands with the bounce), debris, sparks, rings, pools, the lattice, ripples, the
camera, the HUD's count-ups. It reads the `World` every frame and its events every tick, and fills the renderer's
instance buffers. Scheduled events (3.5) are held until the heard clock reaches their tick, so the picture and the
sound meet. All amounts are GAME_DESIGN 9's and are tweakables. Fixed pools, no allocation.

---

## 7. Audio

### 7.1 Device and mixer

GLOWTIDE's `AudioOut` (an SDL stream, float32 stereo, 48 kHz) and `Mixer` (32 one-shot voices, the command ring, the
limiter), copied. `--silent` and `--no-audio` as there. New in the mixer: the band (7.3), a reverb send (RAVEFORM's
`reverb.*`), a tempo-synced delay, and a time on every command.

### 7.2 The song clock

- The audio thread counts **song samples**: samples mixed while the song runs (not while paused). After each callback
  it publishes the count and the time it was taken (two atomics).
- The main thread's `SongClock::heardSamples()` is that count, moved forward by the time since, less the output
  latency (what SDL has queued, the device's buffer, and the `audioLatencyMs` tweakable that SETTINGS' SYNC sets).
- A tick is exactly 800 samples. Each frame the game runs `heardSamples / 800 − world.tick` ticks, at most 4. More
  than 30 behind (a stall): the band is re-anchored to the simulation with one command and the gap is dropped.
- The band keeps the same beat phase as the simulation (the same `beatInc`, advanced by samples) from a shared anchor,
  so its beats are the simulation's beats, sample-accurate.
- With no device, and in `--fixed-step` and `--screenshot` runs, the frame clock feeds ticks instead; nothing else
  changes.

### 7.3 The band

On the audio thread, a step sequencer on sixteenths with swing, reading a `Song`:

```cpp
struct Pattern { char steps[17]; };                        // "X...x...x...x..." and note patterns (GAME_DESIGN 11.4)
struct Song {
    u16 bpm; u8 root, scale, swingPct; u8 chords[4][5];    // degrees of each bar's chord
    u8 patch[9];                                           // one patch a layer
    Pattern part[4][9];                                    // [section][layer]
};
```

Voices are synthesized live, 24 at most: drums (a swept sine and a click; noise through a band-pass; filtered noise),
the bass (a saw and a square through a low-pass with its envelope), the pad (three detuned saws, a slow filter), the
glass pluck and the lead. Patches are rows of numbers in one table. The kick's envelope ducks the pad and the bass.
Commands from the game: `Section{which, atSample}`, `Intensity`, `Danger`, `Track{song, atSample}`, `Stab{atSample,
size, step}` (the burst's chord), `Pause`, `Anchor`. No allocation, lock or log in the callback.

### 7.4 One-shots on time

Knocks, clinks, shatters, hums and UI sounds are baked into the mixer's bank at start (GLOWTIDE's way; each a recipe
in a table; all of them under 2 s of baking on the floor phone, sliced over the loading frames in the browser). A
command carries `atSample`; 0 means now. For anything the rules scheduled (a burst, a chain step, the Drop, a Track
change) the view sends the command when the event is announced, `atSample = anchor + atTick × 800`, so it is mixed on
the beat whatever the output latency. `minFuse` (12 ticks, 200 ms) exists so there is always time to do so.

### 7.5 Pitch

The band publishes the bar's chord; the view picks a one-shot's pitch from it (GAME_DESIGN 9), as a ratio on the
baked sound.

### 7.6 The browser

The same code on one thread. Start with SDL's Emscripten audio as GLOWTIDE's browser build does. `tools\web_check.mjs
play` reports late callbacks; if it reports any at an iPhone's size with the CPU slowed four times, or the owner hears
gaps on a phone, replace the device with RAVEFORM's `audio_device_web.cpp` approach (blocks queued in Web Audio about
100 ms ahead, timestamps from the context's clock), which fixed the same fault there (`..\Raveform\docs\WEB.md`). Sound
starts on the first tap; until then the clock runs silent.

### 7.7 Offline

`lightwell_headless --render-audio track1|track1_drop|sfx|chain|danger|over --out x.wav [--take warm|bright|hard]`
runs the same mixer with a scripted list of commands. `tools\wav_metrics.py` prints loudness, peak and spectrum bands.

---

## 8. Verification and performance

### 8.1 Scenarios and pictures

Scenarios: `play` (the game), `bench_idle`, `bench_burst` (PLAN 5), `bench_play` (the bot on `--track N`).
Pictures (`--picture <name> --screenshot x.png [--strip N]`): `concept` (the concept frame's well, cell for cell),
`tiers` (the same on each tier, side by side), `burst1`, `burst4`, `chain3`, `drop` (strips), `danger`, `track_1` …
`track_10`, `track_change` (a strip), `screen_notice|title|title_update|pause|results|settings_*`, `hud_wide` (a 16:9
window). `scripts\review.ps1 -Set p1|p2|screens|tracks|strips` makes contact sheets.

### 8.2 Tests and lints

Unit tests: every shape's four turns against the pictures; shifts; the bag's counts; lock delay and its resets; a
burst's timing against the beat phase at 100, 128 and 150 BPM; break and fall on a dozen hand-made wells (each with
its expected result as a picture in the test); chains; GAIN; the Drop with a shard in flight; the top; scoring;
determinism; no allocation in `step`. Mixer tests: a command with `atSample` lands on that sample; the band's beat
phase equals the simulation's after 10 minutes. Lints: GLOWTIDE's layout lint on every screen at its eight frames;
the readability check (GAME_DESIGN 8.4, from a greyscale of `concept`); the flash audit on the `burst4` and `drop`
strips. The flow test walks every screen and control.

### 8.3 Benchmarks

GT-TS 8.3: `scripts\bench-android.ps1` takes the lock, checks the foreground, runs the scenario, pulls the JSON and
grades the contract. The result adds `tier`, per-pass GPU times, the audio callback's histogram and the simulation's
tick time. Only device numbers count.

---

## 9. Game layer

- **States.** NOTICE, TITLE, PLAY, PAUSE, RESULTS, SETTINGS (GLOWTIDE's `Game` skeleton). PAUSE stops the song clock;
  RESUME counts one bar in. Background on Android pauses; the context's loss rebuilds every GPU object.
- **Save.** GLOWTIDE's `save.*` (a small text file in SDL's pref path; the browser's storage through its glue):
  settings, the furthest Track, the best score a start Track, the records, the hints shown. Written at a run's end and
  on a setting's change. Picture and fixed-step runs save nothing.
- **The updater.** As RAVEFORM's `docs/RELEASE_PIPELINE.md` "The updater" describes, through GLOWTIDE's native names: a
  GitHub build carries `LW_BUILD_NUMBER` (the commit count; also the `versionCode`); the first TITLE of a launch calls
  `platform::checkForUpdate()`; while GitHub's latest build number is higher the TITLE shows the gold pill `UPDATE:
  BUILD n`; a tap calls `platform::startUpdate()` and the pill shows `DOWNLOADING n%`, then `INSTALLING BUILD n`;
  Android's own dialog asks. The PC build opens the releases page; the browser build has no pill. `--picture
  screen_title_update` shows the pill as if build 999 existed.

---

## 10. Traps

- **Shaders.** No constant arrays indexed by a variable (it broke on the OnePlus 12R in PAPERMARCH). `mediump` is
  really 16-bit on Mali and some Adreno paths: the core's ray test, world positions and anything multiplied by time are
  `highp`. Validate every shader at build time (GLOWTIDE's glslangValidator step).
- **WebGL 2.** No base instance (offset the attribute pointers); no border clamp; float colour targets need the
  extension; the canvas is 8-bit and not sRGB; one thread; no WebAssembly SIMD (RAVEFORM's phones stopped loading);
  cap the canvas at about 1000 px on its short side; SDL's fill-document mode hides the page's own elements.
- **Android.** The surface must match the display mode (GLOWTIDE's activity already calls
  `setDecorFitsSystemWindows(false)`); a background destroys the context; the Moto's navigation bar and cut-out are
  the safe area.
- **Audio.** The callback never allocates, locks, logs or calls JNI. In the browser a long frame is a gap: nothing
  heavy on the frame (environment builds and bakes are sliced).
- **Updater.** `versionCode` must be the build number or Android refuses the update; the release key before the first
  public build; a build for a store must have neither the pill nor `REQUEST_INSTALL_PACKAGES` (GLOWTIDE's manifest
  overlay does this); GitHub allows 60 unauthenticated requests an hour from an address.
- **Glass on glass.** Cells are drawn as opaque things that read a copy of what is behind them, so they need no
  sorting; a cell never shows another cell through itself. Do not add blending to fix that: it costs fill and order.
- **The PC is not the phone.** Desktop timing is information only; a picture that is right on the PC must be captured
  on the Moto before it is believed (precision, float formats, driver).
