# P0 — Fork and bootstrap

Size M. Needs nothing.

**Goal.** GLOWTIDE's engine shell, renamed and with GLOWTIDE's game taken out, builds and runs as LIGHTWELL on the PC,
on a phone and in the browser, with RAVEFORM's design data and line primitives in. It shows a dark frame in Track 1's
palette, `LIGHTWELL P0` in the stroke font with its glow, a spark where the screen is touched, and every tool of the
fork works: screenshots, strips, benchmarks, the test executable, the device scripts, the browser check.

## Read first

`PLAN.md` (all). `TECH_SPEC.md` 1, 2 and 10. `..\Glowtide\CLAUDE.md` (the commands you are about to inherit),
`..\Glowtide\docs\PLAN.md` 3 (the PC's traps, the devices), `..\Raveform\docs\WEB.md` (what broke in a browser).

## Ask the owner first (one message, then start: tasks 1 to 6 need no answer)

1. PLAN 2's decisions: the name LIGHTWELL, the vault and glass look of `docs/concept/concept_gameplay.png`, the four
   rules that make it ours (bursts on the beat, break and fall, GAIN and the Drop, the 13 shards). Anything to change?
2. `git init` inside `Lightwell\` (local only until P3)?

## Tasks

1. **Check the ground.** `..\Glowtide` on `main` at `dff405a`, `..\Raveform` on `main` at `6759ff5` (if either has
   moved on, record the commit you copy from). The tools GLOWTIDE PLAN 3.1 names answer with those versions.
   `D:\Stuff\DevFolder\emsdk` has `upstream\emscripten\emcmake.exe`.
2. **Copy GLOWTIDE's shell** per TECH_SPEC 1.2. `git init`, commit "GLOWTIDE's shell at dff405a" before changing a
   byte, so the diff of everything after is readable.
3. **Rename** per TECH_SPEC 1.1 (files, identifiers, strings, the package folder). Version 0.1.0 in CMake and Gradle.
4. **Take the game out.** Delete GLOWTIDE's simulation, view, HUD, renderer, meshes, camera, palette, every shader not
   on TECH_SPEC 1.2's keep list, the bake and recipe commands of the headless tool, its pictures, its flow checks and
   the LEVELS screen. `Game` keeps its screens as stubs.
5. **Bring RAVEFORM's pieces in** per TECH_SPEC 1.3: the three design files (embedded), the JSON reader and palette
   loader, the stroke font reader, the capsule and soft-light batches, the bloom chain and the composite. Commit
   "RAVEFORM's look at 6759ff5" separately. What draws now: the back buffer cleared to `ultraviolet`'s `bg0`, a
   radial `bg1` glow, the title in capsules through bloom and the tone map, a burst of sparks at each touch.
6. **The updater's Java.** RAVEFORM's `ApkUpdater.java` and `ApkInstallReceiver.java` over GLOWTIDE's, renamed;
   `cleanup` called at start. It stays unreachable until P3 (no build number, no repository).
7. **Desktop.** `scripts\build-desktop.ps1`, `scripts\run-desktop.ps1 -Screenshot captures\p0.png`: silent, off screen,
   exit 0; open the PNG. `scripts\test.ps1` passes with what is left (core tests, the PNG check, a palette test: all
   ten Track palettes load and give three hues each).
8. **Third-party.** `scripts\fetch-deps.ps1` clones SDL from `..\Glowtide\third_party\SDL` at the pinned commit and
   verifies it. No download.
9. **Android.** `$env:LW_APP_ID_SUFFIX = '.dev'`, `scripts\build-android.ps1 -Config dev`,
   `scripts\deploy-android.ps1 -Serial moto` (the lock, the foreground check), `scripts\capture-android.ps1`. Log
   `GL_VENDOR`, `GL_RENDERER`, `GL_VERSION`, the surface size, the refresh rates and **which HDR colour format the
   device took** (TECH_SPEC 5.1) into `PROGRESS.md`. Then the tablet.
10. **The browser.** `scripts\build-web.ps1`, `scripts\serve-web.ps1` on 8093 (localhost is enough: do not add a
    firewall rule), `node tools\web_check.mjs http://localhost:8093/ captures\web reload`: the page loads, the canvas
    has the device's pixel size, no console error, the HDR format is logged, a value written to the save survives a
    reload.
11. **Benchmark plumbing.** `scripts\bench-android.ps1 -Serial moto -Scenario bench_idle -Seconds 30 -Warmup 10`:
    present timestamps are available, an `LWBENCH` JSON line comes back, zero heap allocations a frame.
12. **Lifecycle.** `scripts\lifecycle-android.ps1 -Serial moto`: 20 background and foreground cycles, no crash, no GL
    error, the picture back each time.
13. **Docs.** Rewrite `CLAUDE.md` with the commands that really exist now, the owner's rules and the conventions.
    Create `docs/PROGRESS.md` (phase status, "Forked from", "Choices made for the owner", "Measured device facts",
    "Benchmarks", "Deviations", "Open questions for the owner"). `docs/LICENSES.md` (SDL, the font). A short
    `README.md`.

## Exit checks

- [ ] One command builds and runs on the PC; one builds, installs and launches on the Moto; one builds the browser
      site. All three show the same picture.
- [ ] `scripts\test.ps1` exits 0. The rename `rg` of TECH_SPEC 1.1 finds only credit lines.
- [ ] `bench_idle` on the Moto and the tablet: late share and worst frame recorded (trivially inside the contract; if
      not, the fork is broken: fix before P1).
- [ ] The lifecycle run passes. The browser check passes.
- [ ] `CLAUDE.md`, `PROGRESS.md`, `LICENSES.md` exist and are true. Committed.
- [ ] No file was changed in `..\Glowtide` or `..\Raveform` (`git status` there is as you found it), except lock files
      that came and went.

## Owner checkpoint

None beyond the two questions. If they are unanswered when the checks pass, record PLAN 2 as kept and `git init` as
done locally (the owner's standing preference is best judgment over waiting), and start P1.

## Not in this phase

Any 3D, any rule, any sound beyond the mixer's test tone, the GitHub repository, Netlify.

## Notes

- Copying is the work here; resist improving either project's code on the way in. A file you do not understand yet is
  copied whole and trimmed when its phase comes.
- Keep the device scripts' lock, foreground and keep-awake code exactly as it is.
- The stub `CLAUDE.md` in the repository's root was written by the planner; replace it.
