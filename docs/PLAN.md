# LIGHTWELL — Master Plan

Status: written 2026-11-26 by a planning session for a different executor (a coding agent). Nothing is built: only this
`docs/` folder and a stub `CLAUDE.md` exist. The decisions in section 2 are the planner's proposals; the owner has not
confirmed them. Phase P0 starts by getting that confirmation.

| Doc | Purpose | When to read |
|---|---|---|
| `PLAN.md` (this) | Decisions, environment, what comes from GLOWTIDE and RAVEFORM, performance contract, phases, working rules | Start of every session |
| `GAME_DESIGN.md` | What the game is: rules, shards, scoring, the song's shape, Tracks, look, juice, screens, sound | Sections named by the phase |
| `TECH_SPEC.md` | How it is built: the fork, simulation, renderer, tiers, view, audio, tooling | Sections named by the phase |
| `subplans/P0_fork_bootstrap.md` … `P7_release_web.md` | One work order per phase: tasks, files, exit checks, owner checkpoint | The phase you are executing |
| `concept/concept_gameplay.png` | The look target (drawn by `concept/make_concept.py`; its palette and layout numbers are the starting values) | P1, and whenever a screenshot is judged |
| `PROGRESS.md` | Create in P0. Phase status, measured numbers per device, deviations, choices made for the owner, open questions | Start of every session; update at the end |

---

## 0. Executor briefing

1. **You cannot see motion or hear audio.** Verify with numbers, screenshots and frame strips. The owner is the eyes,
   ears and thumbs. Never report that something "looks", "sounds" or "feels" good unless the owner said so; report what
   you measured and what still needs their judgment.
2. **No subagents.** The owner asked for this plan to be executed by one coding agent working directly, phase after
   phase. Do not spawn coding, review or research subagents.
3. **Fork, do not rebuild.** GLOWTIDE (`..\Glowtide\`) has the engine shell this game needs: one OpenGL ES 3.0 code base
   that builds for Windows, Android and the browser, the app loop, UI, text, save, mixer, the release pipeline, the
   device scripts. RAVEFORM (`..\Raveform\`) has the look this game borrows (palettes, the stroke font, the line and
   glow primitives, bloom, tone map, the lattice) and the updater the owner asked for. Section 4 lists what to copy
   from each. Copy first, rename, delete what this game does not use, and only then write new code. Never edit, build
   or commit inside `..\Glowtide\` or `..\Raveform\` (the shared device lock folder is the one exception, section 3).
4. **Keep it small.** Before writing anything, ask in this order: does it need to exist; is it already in this repo or
   in the two source projects; does the standard library or the platform do it; can it be one line. No interface with
   one implementation, no configuration for a value that never changes, no scaffolding for later. A deliberate shortcut
   with a known ceiling gets a `// ceiling:` comment naming the limit and the upgrade path.
5. **De-risk first.** Two things can sink this: a picture that is not the spectacle the owner asked for at 60 FPS on
   the floor phone (P1 gate), and a core that is not fun (P2 gate). Nothing else is built until both have the owner's
   word.
6. **Specs are starting points, the contract is not.** Numbers in `GAME_DESIGN.md` and `TECH_SPEC.md` are initial
   values; measurement and the owner's play override them. Log each deviation in `PROGRESS.md` with the reason. Section
   2 (decisions) and section 5 (performance contract) change only with the owner's explicit OK.
7. **Originality.** LIGHTWELL is an original game in the falling-block genre. The owner's reference ("similar to
   Tetris") is a reference for the kind of play only. Do not use any existing game's name, piece names, terms, colours
   per shape, music, sounds, user interface, rotation tables or trademarks, and do not rebuild any one of them under a
   new name. The well's size, the shard set, the rules (bursts on the beat, pieces that break and fall, GAIN and the
   Drop), the vault, the palettes and every name in GAME_DESIGN are ours. Write the rotation and kick rules from
   GAME_DESIGN 3, not from memory of another game.
8. **Best judgment over questions.** On GLOWTIDE the owner asked for best judgment instead of questions. Outside the
   gates named in section 7, decide, record the choice in `PROGRESS.md` ("Choices made for the owner") and move on;
   collect what only the owner can judge (fun, ears, looks) in the checkpoint lists.
9. **Permissions.** Downloading anything needs the owner's explicit yes in the current session (name, source, version,
   licence, size first); the plan needs no download. Creating the GitHub repository, pushing, creating the Netlify
   project and every production deploy need the owner's yes (sections 2 and 7). Keystores and passwords are the owner's
   to handle: the owner runs `scripts\release-key.ps1`, never you. No system settings or system environment variables.
10. **The owner's standing rules.** Short chat replies. Prefer `rg`. Small focused changes. No destructive git or shell
    commands unless asked. Do not revert unrelated changes. A manual backup before major or breaking changes (use
    `D:\Stuff\DevFolder\_backups\Lightwell\`). Builds and tests only when needed to verify. Measure before optimizing.
    UI readable, space-efficient, with clear high-contrast pressed states.
11. **PC rules.** Everything run on this PC is **silent** (`--silent`), **off screen** (`--offscreen`) and uses **at
    most 4 CPU cores** (`scripts\env.ps1` confines the process tree, as GLOWTIDE's does). The owner is at the machine.
12. **The test devices are shared** with other agent sessions running at the same time. Section 3 is to the letter.

---

## 1. What we are building

LIGHTWELL is a portrait falling-block game for Android and the browser, played inside a shaft of light. In a dark vault
stands the well: nine cells wide, eighteen tall. Shards of thick glass with burning cores fall into it. Fill a row and
it lights white-hot; on the next beat of the music it bursts. What stood above it does not slide down as one slab:
every piece breaks where it was cut and its fragments fall on their own, so one burst can set off the next, a chain
landing on the off-beats with a rising run of notes. Bursts fill GAIN; at full GAIN the player fires the Drop: the
bottom of the well is blown out on the downbeat and the song lets go for eight bars at double score.

It plays like the falling-block games everyone knows (move, turn, drop, fill rows) and is its own game in three ways:
bursts happen on the beat, pieces break and fall, and the player conducts the song's Build and Drop.

Pillars, in priority order:

1. **A spectacle.** The owner's words: "visually impressive, pretty", "think Crysis graphics". Physically lit glass
   with light inside it, reflections, a volumetric shaft, depth of field, shards that fly. RAVEFORM's neon lives inside
   it: hot cores, coloured halos, the lattice, the stroke font, the bloom.
2. **Awesome audio.** Every Track is a song the play arranges: bursts land on the beat, chains run up the chord, GAIN
   is the Build, the Drop is the Drop. Glass is the signature sound.
3. **Plays right in the hand.** One or two thumbs, playing within two seconds of launch, forgiving controls, and a
   landing light that says where the shard will fall.
4. **Never drops a frame.** 60 FPS on the floor phone, measured in every phase; stronger devices get more light, not a
   different game.

---

## 2. Decisions (proposed by the planner; the owner confirms or changes them in P0)

| Topic | Decision | Reason |
|---|---|---|
| Genre | A falling-block puzzle: one shard at a time falls into a 9 × 18 well; full rows burst | The owner: "similar to Tetris" |
| What makes it ours | (1) A full row lights and **bursts on the next beat**. (2) **Pieces break and fall**: after a burst every fragment of every piece falls on its own, so chains happen. (3) **GAIN and the Drop**: bursts fill a meter; the player fires it to blow out the bottom four rows and score double for eight bars. (4) A set of 13 shards of three, four and five cells, dealt from a roster that changes by Track | Original rules (briefing 7); each one is also a reason for a picture and a sound |
| Name | LIGHTWELL (working title): a lightwell is the shaft that brings daylight down into a building | Three web searches on 2026-11-26: no game of this name found; "Prismfall" and "Glassfall" exist and were dropped. Not a trademark clearance |
| Theme | The vault: a dark hall of polished stone and metal, an oculus overhead, a shaft of light falling into the well, a black mirror floor. Shards are glass with a burning core | Realistic materials and light are what "Crysis graphics" means for a game with 200 objects; see `concept/concept_gameplay.png` |
| From RAVEFORM, the look | Its palettes (`design/palettes.json`, one per Track), "RF Cut" stroke font, capsule and soft-light primitives, six-scale bloom, tone map, grade, vignette, beat envelopes, the lattice, the phrase bar, the gold UPDATE pill, reduce-flashing | The owner: "you can take visual design elements from Raveform too" |
| From RAVEFORM, the updater | Its in-app updater as built: `ApkUpdater.java`, `ApkInstallReceiver.java`, the activity's `checkForUpdate` / `startUpdate`, a GitHub release per push to `main`, the title's `UPDATE: BUILD n` pill | The owner: "also use raveform's updater" |
| Engine | GLOWTIDE's shell, forked by copy: C++20, SDL 3.4.20, OpenGL ES 3.0, one CMake tree, Gradle for the APK, Emscripten for the browser. A new 3D renderer, a new simulation, a new music engine on GLOWTIDE's mixer | One renderer for phone, PC and browser. RAVEFORM itself is Vulkan plus a second WebGL renderer and five times the code; its look is ported, not its engine |
| Targets | Android arm64 (minSdk 29, targetSdk 36) and the browser (WebAssembly, WebGL 2, built and checked in every phase from P0). Windows desktop build for development only | The owner asked for an APK and a web version |
| Orientation, input | Phone: portrait only, touch gestures (drag, tap, flick), optional on-screen buttons. Browser: any window shape, keyboard and touch | One thumb on a phone; a desktop browser has a keyboard |
| Quality | Three effect tiers (Low, Medium, High) chosen by a first-launch probe, changeable in SETTINGS. Native resolution on every tier | The floor phone and a desktop GPU cannot share one setting if the top is to look like the owner's ask |
| Performance | 60 FPS P95 at native resolution on the Motorola One 5G Ace on the tier the probe picks; higher refresh on stronger devices | The owner's standard on GLOWTIDE and RAVEFORM |
| Scope | One mode, THE SET: ten Tracks of 40 rows, then an encore that loops. Start on any Track reached. Persisted: best score, Tracks reached, settings | Small and whole. Section 10 lists what is out |
| Repository | `git init` locally in P0. A **public** GitHub repository `rockenrooster/lightwell` only when the owner says yes (asked in P3); the release key is made by the owner **before** the first public build | The updater needs public releases; a build signed before the key exists cannot be updated |
| Web hosting | Netlify project `lightwell` on the owner's free account, **once, at the very end (P7), on the owner's explicit yes**. Until then: this PC (port 8093) and free draft deploys | The owner: "published to netlify when fully complete". A production deploy costs 15 of the account's 300 monthly credits, shared with the other sites |
| Money, network | No advertisements, purchases, analytics or accounts. The INTERNET permission only for the update check | Sideloaded APK and a static web page |
| Assets | Procedural: meshes, environments, effects, sounds and music are generated in code. Design data copied from RAVEFORM (palettes, font, look numbers). Small text: GLOWTIDE's baked atlas (Roboto Black, Apache 2.0) | No art pipeline, no download, small APK |
| Dependencies | SDL and nothing else in the app | As GLOWTIDE |

---

## 3. Environment

`..\Glowtide\docs\PLAN.md` section 3 is the verified description of this PC, its toolchain traps and the test devices
(checked 2026-11-19; the browser toolchain was added 2026-11-24). It holds for this project. Read it in P0 and re-check
the versions it names (`scripts\env.ps1` does most of it). What differs or was added since:

| Item | Fact |
|---|---|
| Emscripten | 7.0.1, the emsdk in `D:\Stuff\DevFolder\emsdk`, shared with RAVEFORM and GLOWTIDE: **only read it** |
| Ports on this PC | 8080 RAVEFORM's web server, 8091 GLOWTIDE's, 8092 PAPERMARCH's. LIGHTWELL uses **8093**. Opening it to phones needs a Windows Firewall rule, which takes an administrator and the owner's yes; headless checks use `localhost` and need none |
| Netlify | The CLI is `npx -y netlify-cli@27.20.1`, already signed in (Windows Credential Manager), telemetry off. Draft deploys are free; `--prod` costs 15 credits and needs the owner's yes each time. When the account's credits run out every site on it is paused |
| Test devices | Floor phone: Motorola One 5G Ace `ZY22BXMJG3` (Adreno 619; the contract is graded here). Tablet: Galaxy Tab A11+ `R5GL362BEHX`. **Ask the owner before using the OnePlus 12R** (`a0e622a5`; left out of testing since 2026-11-20) **or the Galaxy S25 Ultra** (`R5CYA2CTX2Z`; it has a Secure Folder, so `pm` and `adb install` need `--user 0`). Pairing codes are the owner's to type |
| Git | `C:\Program Files\Git\cmd\git.exe` with `-c http.sslBackend=schannel` (the `git` on PATH is a broken MSYS one); the full push command is in `..\Glowtide\CLAUDE.md` (Conventions) |
| Fork points | GLOWTIDE `main` at `dff405a` (2026-11-25); never its `margin-pass` branch. RAVEFORM `main` at `6759ff5` (2026-11-25). Copy from the working trees; record the commits you really copied from |

**Shared test devices** (the owner's rule; other sessions use the same phones). GLOWTIDE PLAN 3.3 applies word for
word with this project's names:

1. Nothing device-wide: no `adb kill-server` or `start-server`, no reboot, no `adb logcat -c` (read with `logcat -d
   --pid=<our pid>`), no settings changes, and no clear, uninstall or force-stop of any package but
   `dev.lightwell.game` (and its `.dev` twin).
2. Every adb command passes `-s <serial>`.
3. Before launching, benchmarking, sending key events or taking a screenshot, check the foreground activity. If an app
   that is neither the launcher nor ours is in front, someone else is using the device: wait and re-check, or use
   another device. Never start our activity over someone else's app.
4. Locks: before using a device, write `D:\Stuff\DevFolder\Android_Games\Raveform\captures\locks\<hardware
   serial>.lock` containing `lightwell-<phase> <date and time>`, and delete it when the run ends. A lock under 30
   minutes old whose first word is not yours means the device is busy. GLOWTIDE's device scripts already do this; keep
   that code when you copy them. Never stop a device script mid-step: a stale lock blocks every session.
5. Keep device runs short; after any run `adb -s <serial> shell am force-stop dev.lightwell.game`.
6. A benchmark is valid only if LIGHTWELL kept focus for the whole run. Numbers come from shared devices: say so.
7. During long adb work keep the screen awake yourself the way GLOWTIDE's scripts do; do not ask the owner.
8. Phones keep their sound; only PC runs are silent.

---

## 4. Architecture, and what comes from where

```
            ┌──────────────────── main thread ─────────────────────┐      ┌─ audio thread (SDL callback) ─┐
 touch ───▶ │ events → input → sim ticks (60 Hz, integers,          │ cmds │ band (sequencer, synth voices) │──▶ device
 keys       │   driven by the song clock) → sim events              │ ───▶ │ + one-shots → reverb → limiter │
            │   → view (animation, debris, lights, lattice, camera) │ ◀─── │ song position (atomic)         │
            │   → renderer (shadow, reflection, scene, bloom, post) │ clock└────────────────────────────────┘
            └───────────────────────────────────────────────────────┘
```

The song is the clock. The audio thread counts samples; the main thread asks how far the song has been heard and runs
that many simulation ticks, so a burst the rules place on a beat is on the beat the player hears. The simulation sees
only tick numbers: it stays deterministic, and with no audio device the frame clock feeds it the same way.

| Layer | Choice |
|---|---|
| Language | C++20, clang on every platform, no exceptions, no RTTI, warnings are errors in our code |
| Platform | SDL 3.4.20; Android through `SDLActivity`; the browser through Emscripten (one thread) |
| Simulation | `src/sim`: no SDL, no GL, no audio, no floating point, no allocation. The well, shards, the bag, rules, fragments, scoring, the bot |
| Renderer | OpenGL ES 3.0 / WebGL 2, forward, HDR. Rounded glass cells with an analytic inner core, a prefiltered environment cube, a planar floor reflection, a shadow map, the background hall drawn small and blurred (depth of field for free), RAVEFORM's line and soft-light primitives, its bloom and composite. Three tiers (TECH_SPEC 5.9) |
| Audio | GLOWTIDE's device and mixer; a new band (step sequencer and synth voices on the audio thread), RAVEFORM's reverb, one-shots scheduled by song time |
| UI | GLOWTIDE's layer (rounded rectangles, signed-distance text, dp units, safe area) for panels and small text; RAVEFORM's stroke font drawn as capsules for everything large |
| Tooling | GLOWTIDE's: scenarios, scripted pictures, frame strips, the flow test, the layout lint, the headless tool, the offline audio renderer, the device scripts, the browser check |

From GLOWTIDE (TECH_SPEC 1 has the file-level list and the rename map):

| GLOWTIDE | Here |
|---|---|
| `scripts\`, `cmake\`, `CMakeLists.txt`, `android\`, `web\`, `.github\workflows\release.yml`, `tools\*.py`, `tools\web_check.mjs`, `.gitignore`, `.gitattributes` | **Copy and rename** (`glowtide` → `lightwell`, `GT_` → `LW_`, port 8091 → 8093). Delete what belongs to GLOWTIDE's levels (bake and recipe commands, the `-MoveTo` save migration) |
| `src\core\`, `src\platform\` (haptics, frame timestamps, the updater's native side, the browser glue), the activity | **Copy and rename** |
| `src\gfx\gl*`, `shader*`, `target*`, `text*`, the font atlas and metrics, `debug_draw*` | **Copy** |
| `src\audio\mixer*`, `synth*`, `src\game\audio_out*` | **Copy**; the pad music goes, the band comes (TECH_SPEC 7) |
| `src\game\app*`, `ui*`, `save*`, `input*`, `bench*`, `feedback*`, `pictures*`, `screens.cpp` | **Copy and adapt**: HOME, PAUSE, results, SETTINGS, the flow test; LEVELS goes |
| `src\gfx\renderer*`, `mesh*`, `camera*`, `palette*`, every shader but the text, panel and debug ones | **Replace** (TECH_SPEC 5) |
| `src\sim\`, `src\game\view*`, `hud*`, `game*` | **Replace**, keeping `Game`'s screen skeleton |

From RAVEFORM:

| RAVEFORM | Here |
|---|---|
| `android\...\ApkUpdater.java`, `ApkInstallReceiver.java`, `RaveformActivity`'s `checkForUpdate`, `startUpdate`, `nativeUpdateFound`, `nativeUpdateProgress` | **Copy** over GLOWTIDE's copies (they are the same updater; RAVEFORM's has `cleanup`, called at start). The native side stays GLOWTIDE's `platform::checkForUpdate / startUpdate / updateProgress`; the GitHub-only manifest overlay stays GLOWTIDE's |
| `design\palettes.json`, `design\vector_font.txt`, `design\look.json` (bloom, tone map, grade, vignette, beat, shake) | **Copy** into `design\`, embedded at build time; numbers are read, never retyped |
| `src\core\json*`, `src\content\palette*`, `src\game\oklch.h` | **Copy and rename**: the palette loader |
| `src\gfx\web\renderer_gl.cpp` and `shaders\capsule.*`, `glow.*`, `bloom_*.frag`, `composite.frag` | **Port the passes**: this file is RAVEFORM's look already written for OpenGL ES 3.0 (capsules, soft lights, bloom, composite). Take the passes, not the class |
| `src\game\lattice.*` | **Copy and adapt**: the spring lattice becomes the well's back wall |
| `src\audio\reverb.*`, `dsp.h` | **Copy**: the reverb send |
| `src\audio\audio_device_web.cpp` | **Reference**, only if the browser's sound has gaps (TECH_SPEC 7.6) |
| `docs\RELEASE_PIPELINE.md` | **Model** for ours (written in P3) |

Repository layout:

```
Lightwell/
  CLAUDE.md            real commands and conventions (rewrite in P0)
  docs/                PLAN.md, GAME_DESIGN.md, TECH_SPEC.md, subplans/, concept/, PROGRESS.md, LICENSES.md, RELEASE_PIPELINE.md
  design/              palettes.json, vector_font.txt, look.json (from RAVEFORM), songs/ (ours)
  src/core/ sim/ gfx/ audio/ game/ platform/ tools/
  shaders/  assets/font/  tools/  android/  web/  scripts/  cmake/
  third_party/SDL/     local clone of the pinned SDL (git-ignored; clone it from ..\Glowtide\third_party\SDL, no download)
  captures/            screenshots, strips, benchmark results (git-ignored)
```

---

## 5. Performance contract

The definition is GLOWTIDE's (its PLAN 5): over a 60-second run after a 3-minute warm soak, frames timed on the panel
side from the display's present timestamps, a frame is **late** when it was shown two or more refresh periods after the
one before it. The contract is two numbers: the **late share**, at most 5%, and the **worst frame**, at most 50 ms.

The graded scene is `bench_burst` (TECH_SPEC 8.1): the well filled to row 14, a four-row burst with a three-step chain
every two bars, the Drop every eight bars, debris and sparks at their budgets, the bot playing between them.

| Device | Refresh target | Required |
|---|---|---|
| Motorola One 5G Ace | 60 Hz | Late share ≤ 5%, worst frame ≤ 50 ms, on the tier the probe picks — **the gate** |
| Galaxy Tab A11+ | 90 Hz when it holds, else 60 Hz | The same at 90 Hz, or at 60 Hz with the reason recorded |
| The browser (headless Chrome at 390 × 844 CSS px, 3×) | — | At least 55 frames a second in `tools\web_check.mjs play`; reported, not a gate |

| Budget on the floor phone | Value |
|---|---|
| Main thread CPU | ≤ 4 ms P95 |
| GPU | ≤ 11 ms P95 |
| Audio callback | ≤ 25% of its period P99, no late callback in a run |
| Heap allocations per frame | 0 in steady state |
| A Track change (environment cube, palette) | Spread so that no frame exceeds 50 ms |
| Memory / APK | < 250 MB RSS / < 20 MB |
| Start-up | Cold start to an interactive title ≤ 2.5 s (the first-launch probe adds 3 s once) |

Every phase ends with the benchmark on the floor phone and the tablet and the browser check; numbers go in
`PROGRESS.md`. A regression blocks the phase: the late share up by more than two points, or main-thread CPU P95 up by
more than 10%, against the previous phase's run. What gives way when the budget is missed is an ordered list
(TECH_SPEC 5.10); resolution is its last line and needs the owner's OK.

---

## 6. Assets

Everything is procedural and lives in code or build-time scripts: the rounded cell mesh and its fracture pieces, the
vault, the environment cubes, noise textures, every sound and all music, the app icon (`tools/make_icon.py`, redrawn).

Copied data: RAVEFORM's `palettes.json`, `vector_font.txt` and `look.json` (the owner's own work, from the owner's own
project); GLOWTIDE's baked font atlas. `docs/LICENSES.md` gets rows for SDL and Roboto Black (Android SDK, Apache 2.0);
the credits screen is generated from that file, as in GLOWTIDE.

---

## 7. Phases

Sizes are relative (S, M, L). Every phase ends with: the benchmark on the floor phone and the tablet, the browser
check, an update to `PROGRESS.md`, a short note to the owner saying what to try, and the owner checkpoint. While waiting
for the owner at a soft checkpoint, record your own choice and continue; at a **gate**, continue only with work that
does not depend on the answer.

| Phase | Size | Needs | Outcome | Subplan |
|---|---|---|---|---|
| P0 Fork and bootstrap | M | — | The fork builds and runs on the PC, a phone and the browser with GLOWTIDE's game removed and RAVEFORM's data and line primitives in: an empty dark frame, stroke text, pictures, strips, benchmarks | `subplans/P0_fork_bootstrap.md` |
| P1 Look proof — **gate** | L | P0 | The concept frame drawn by the engine on all three tiers, a burst strip, inside the contract on the floor phone. The owner approves the look | `subplans/P1_look_proof.md` |
| P2 Rules and first playable — **gate** | L | P1 | The simulation, the bot, touch and keys, the song clock with a click track, bursts on the beat, chains. Playable on a phone and in the browser | `subplans/P2_rules_first_playable.md` |
| P3 Game loop and updater | M | P2 | Title, HUD, pause, results, settings, save, haptics, lifecycle; the public repository, the release pipeline and the UPDATE pill (on the owner's yes) | `subplans/P3_game_loop_updater.md` |
| P4 Audio | L | P2 | The band, the sound set, Track 1's song arranged by the play, two more songs, the reverb, sync | `subplans/P4_audio.md` |
| P5 The set | L | P3, P4 | Ten Tracks: palettes, vaults, glass, rosters, songs; Track changes; the encore; the title's attract run | `subplans/P5_the_set.md` |
| P6 Polish | M | P5 | The effects pass, the tier probe, accessibility, the icon, the device matrix, the soak | `subplans/P6_polish.md` |
| P7 Release and web | S | P6 | The release checklist, the final APK through the pipeline, the browser build on Netlify on the owner's yes | `subplans/P7_release_web.md` |

Order: P0 → P1 → P2 → P3 → P4 → P5 → P6 → P7, one phase at a time (no subagents, so nothing runs in parallel).

Gates and checkpoints (the full exit lists are in the subplans):

- **P0, ask once:** the section 2 decisions (name, theme, the four rules that make it ours); `git init`.
- **P1 is the look gate.** The owner looks at the phone next to the concept frame: is this the spectacle they asked
  for? Low and High side by side. If the contract is missed, bring measured options.
- **P2 is the game gate, the most important checkpoint.** The owner plays: do bursts on the beat feel right or late,
  are chains fun or chaos, is the well's size right, are the gestures right? Do not build P3–P5 on a core the owner
  has not played.
- **P3, ask:** create the public repository and push? The owner then runs `scripts\release-key.ps1`.
- **P4 soft checkpoint:** rendered WAV files (three takes of Track 1) and the live build.
- **P5 soft checkpoint:** play the set; difficulty curve, Track order, which songs to redo.
- **P6:** sign-off on feel, then the final device matrix.
- **P7, ask:** the one production deploy to Netlify.

---

## 8. Working agreements

- **Verification loops.** Looks: a scripted picture on the PC with `--screenshot`, then open the PNG; on a device
  `scripts\capture-android.ps1`. Motion: `--strip N` tiled into one sheet. Rules: unit tests, the determinism hash, the
  bot's long runs in the headless tool. Sound: offline renders to WAV, measured with `tools\wav_metrics.py`, then the
  owner's ears. Performance: only numbers from the devices count.
- **PC first, then phone, then browser.** Develop against the Windows build; run on the floor phone, the tablet and the
  headless browser check before calling anything done.
- **Tooling is part of the product.** Pictures, strips, the flow test, the lints and the headless tool are what make an
  executor that cannot see or hear effective. They come with the fork: keep them working from P0.
- **Content is data.** Shards, rosters, Tracks, palettes, songs, sound recipes, tuning numbers and strings live in
  tables. Tunable numbers are overridable from the command line (`--set name=value`, GLOWTIDE's `Tuning`).
- **Owner-facing steps.** Say plainly when you need them: accept an install or debugging prompt, look, listen, play,
  say yes to the repository, run the release key script, say yes to the Netlify deploy.
- **Checkpoints are real.** Do not mark a gate passed without the owner's word. Report failures with the numbers.
- **Git.** Commit at working checkpoints with plain messages. No remote and no push until the owner's yes in P3; after
  that, pushes to `main` build releases (`docs/RELEASE_PIPELINE.md`, written in P3), so documentation-only and
  browser-only commits carry `[skip ci]` or touch only ignored paths. The repository is public: nothing secret or
  personal in a commit; `keys/` is git-ignored.

---

## 9. Risks and fallbacks

| # | Risk | Level | Mitigation / fallback |
|---|---|---|---|
| 1 | The picture the owner imagines ("Crysis graphics") is more than a phone can draw at 60 FPS | High | P1 is a gate before any game exists; three tiers; the expensive ideas are cheap tricks here (few objects, a static blurred hall, an analytic core, a planar mirror); the cut order of TECH_SPEC 5.10 |
| 2 | "Impressive" is subjective and the executor cannot judge it | High | The concept frame is the target; P1 ends with phone captures beside it on Low and High; juice is specified in numbers (GAME_DESIGN 9) |
| 3 | Bursts that wait for the beat feel like lag | High | The wait is at most one beat and at least 0.2 s; the row is visibly lit and humming while it waits; `burstGrid` is a tweakable (beat, half beat, off); P2's gate is played before anything is built on it |
| 4 | Break-and-fall makes the well chaotic or the game too easy | Medium | `fragmentRule` is a tweakable (by piece, by connection, rows slide); the bot's long runs report chain lengths and survival; P2's gate |
| 5 | Sound out of time with the picture (output latency differs by device and browser) | Medium | The song clock is the heard position; scheduled sounds are sent ahead by song time; a SYNC slider; measured with a click-and-flash capture in P4 |
| 6 | The browser: one thread, WebGL 2 float targets missing, audio gaps on phones | Medium | Built and checked from P0; RAVEFORM's `docs/WEB.md` lists what broke there and the fixes (8-bit fallback, queued Web Audio, no SIMD, canvas cap) |
| 7 | GPU driver differences (Adreno 619, Mali, ANGLE, iOS Safari) | Medium | ES 3.0 core only, shaders validated at build time, GLOWTIDE's precision rules and traps list (its TECH_SPEC 10); devices and the browser checked every phase |
| 8 | Synthesized music is thin or grating; the executor cannot hear | Medium | Offline renders with measured loudness, three takes of the first song for the owner to pick from, every layer mutable by a tweakable, RAVEFORM's reverb |
| 9 | Glass over glass is hard to read: the active shard gets lost in the stack | Medium | Locked cells rest at 40% core light, the active shard is the only full-bright thing, the landing light, GAME_DESIGN 8.4's readability rules, a greyscale check in P1 |
| 10 | Shared devices | Medium | Section 3; the app detects focus loss; invalid runs are repeated |
| 11 | Photosensitivity | Safety | No full-screen white flashes; bloom pumps are bounded; a first-launch notice and REDUCE FLASHING (halves every beat amount, as RAVEFORM); GLOWTIDE's flash audit kept |
| 12 | Scope creep (modes, versus, a second renderer) | Medium | Section 10's out-of-scope list; briefing rule 4 |

---

## 10. Assumed defaults (the owner can change any of these)

- Working title LIGHTWELL; `applicationId` `dev.lightwell.game` (the dev APK `dev.lightwell.game.dev`, beside a
  GitHub build); versionName starts at 0.1.0.
- Portrait only on phones. English only, strings in one table.
- The well is 9 × 18; a Track is 40 rows; the speed level rises every 10 rows; GAIN holds 16.
- Out of scope for version 1, not scheduled: other modes (timed, zen, puzzles), versus or any multiplayer,
  leaderboards, accounts, cloud saves, daily anything, advertisements, purchases, a level selector, gamepad support,
  iOS as an app, localisation, landscape on phones, a judged on-the-beat bonus for the player's own taps.
- Stretch, built only if the owner asks after playing: a judged IN TIME bonus for slams on the beat (needs latency
  calibration, GAME_DESIGN 5.6), a ZEN mode without a top, gamepad support.

---

## 11. Sources used while planning

- RAVEFORM's `CLAUDE.md`, `docs/WEB.md`, `docs/RELEASE_PIPELINE.md`, `design/look.md` (v2.5), `design/palettes.json`,
  `look.json`, `vector_font.txt`, its updater's Java and native hooks; GLOWTIDE's `CLAUDE.md`, mixer and audio device
  headers, its source tree; PAPERMARCH's plan (the same fork of GLOWTIDE, planned the same day, not built). Read
  2026-11-26. `diff` of the two projects' `ApkUpdater.java`: the same but for RAVEFORM's `cleanup`.
- Three web searches for the name (2026-11-26).
- API signatures and library behaviour in the specs come from the planner's knowledge and from the two projects' code.
  Check them against the forked code and the pinned headers rather than against this text.
