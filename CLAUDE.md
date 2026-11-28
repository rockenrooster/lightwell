# LIGHTWELL — notes for Claude sessions

Read `docs/PLAN.md` first (its section 0 is the briefing), then `docs/PROGRESS.md` (phase status, measured numbers, choices
made for the owner, open questions), then the subplan of the phase at hand (`docs/subplans/P0..P7`). `docs/GAME_DESIGN.md`
and `docs/TECH_SPEC.md` by section. The look target is `docs/concept/concept_gameplay.png`.

## Commands (PowerShell 7, repository root; every script dot-sources `scripts\env.ps1`: 4 cores, the tool paths)

| Task | Command |
|---|---|
| Third-party sources (SDL cloned from the local GLOWTIDE/RAVEFORM checkout at the pinned commit; Khronos headers from the NDK) | `scripts\fetch-deps.ps1` |
| Build desktop (`dev` = RelWithDebInfo, `debug` = Debug + GL debug context) | `scripts\build-desktop.ps1 [-Config dev\|debug] [-Clean]` |
| Run desktop (silent and off screen unless `-Sound` / `-Watch`) | `scripts\run-desktop.ps1 [-Config dev] [-NoBuild] [-AppArgs '...'] [-Screenshot x.png] [-Frames N] [-Res WxH] [-Small]` |
| Every check without a device: design data current, unit tests (rules, mixer timing, gestures, save), determinism, a 10-minute bot soak | `scripts\test.ps1 [-NoBuild] [-Quick]` |
| The flow test on the PC (every screen and control) | `build\desktop-dev\lightwell.exe --flow-test --silent --offscreen --res 540x1200` (exit 6 on a failure) |
| A picture or a strip (PC) | `scripts\run-desktop.ps1 -NoBuild -Res 1080x2400 -Screenshot captures\x.png -Frames 40 -AppArgs '--picture concept --tier high [--strip 8 --strip-step 4]'`; strips tiled by `python -I -B tools\contact.py strip out.png x.png` |
| Light numbers of a picture (dark share, luminance) | `python -I -B tools\look_stats.py x.png [--compare docs\concept\concept_gameplay.png]` |
| The rules without a window | `build\desktop-dev\lightwell_headless.exe --sim determinism\|soak\|stats [--minutes M] [--seeds N] [--policy play\|sloppy\|fast] [--track T] [--set name=value]` |
| Offline audio and its numbers (the band is RAVEFORM's voices and mix, `src/audio/band.cpp`; three sounds as RAVEFORM's) | `lightwell_headless --render-audio track\|sfx\|slams\|chain\|danger\|over\|click --track N [--take club\|arcade\|velvet] --out x.wav`; `python -I -B tools\wav_metrics.py x.wav` |
| The ten songs' data (RAVEFORM's format: per chord bass, pad, stab and a 16-step arpeggio; velocity patterns; bass lines) into `src/audio/songs.inc`; `--check` in `scripts\test.ps1` | `python -I -B tools\songs.py [--check]` |
| Design data from RAVEFORM's files (`design/`) into `src/game/design_data.h` | `python -I -B tools\design_data.py [--check]` |
| Build the APK (`$env:LW_APP_ID_SUFFIX = '.dev'`: `dev.lightwell.game.dev`, installs beside a GitHub build) | `scripts\build-android.ps1 [-Config dev\|debug\|release] [-Offline]` |
| Install and launch on a device (lock, foreground checks) | `scripts\deploy-android.ps1 -Serial moto\|tablet\|<serial> [-NoBuild] [-AppArgs '...']` |
| Benchmark on a device | `scripts\bench-android.ps1 -Serial moto -Scenario bench_idle\|bench_burst\|bench_play [-Seconds 60] [-Warmup 180] [-AppArgs '--tier low']` |
| Screenshot of a device (LIGHTWELL in front only) | `scripts\capture-android.ps1 -Serial moto [-Out x.png]` |
| 20 background/foreground cycles | `scripts\lifecycle-android.ps1 -Serial moto` |
| The browser build (Emscripten from `D:\Stuff\DevFolder\emsdk`, shared: only read it) -> `build\web\site\` | `scripts\build-web.ps1 [-Clean]` |
| Publish it to GitHub Pages (free; the `gh-pages` branch, replaced whole) -> https://rockenrooster.github.io/lightwell/ | `scripts\pages-web.ps1` |
| Serve it on port 8093 (RAVEFORM 8080, GLOWTIDE 8091, PAPERMARCH 8092) | `scripts\serve-web.ps1` (or `python -I -B tools\serve_web.py --port 8093`) |
| The browser build in a headless, muted Chrome at an iPhone's size with touch | `node tools\web_check.mjs http://localhost:8093/ captures\web boot\|play\|flow\|reload` |
| The release key (once; the owner runs it) | `scripts\release-key.ps1 [-SecretsOnly] [-NoBuild]` |
| The layout lint on a screen (exit 7 on a problem). Frames: 1080x2400 540x1200 1080x2640 1080x1920 600x1024 1200x1920 1080x1440 1264x2780, and landscape windows with `--dp-scale 1` to `2` | `build\desktop-dev\lightwell.exe --picture screen_settings --lint --frames 20 --silent --offscreen --res 1080x1440` |
| The flashing audit of a strip (150 frames at 60 Hz) | `lightwell.exe --picture drop --tier high --silent --offscreen --res 360x800 --frames 150 --strip 150 --strip-step 1 --screenshot captures\p6\flash\drop.png [--reduce-flashing]`, then `python -I -B tools\flash_audit.py drop captures\p6\flash` |
| ASan + UBSan (tests and headless only) | `scripts\build-desktop.ps1 -Sanitize`; run `build\desktop-asan\lightwell_tests.exe` with llvm-mingw's `bin` first on PATH |
| App icon and the browser's icons | `python -I -B tools\make_icon.py` |

App arguments: `--scenario play|bench_idle|bench_burst|bench_play|sim_hash`, `--track N`, `--seed N`, `--bot
play|sloppy|fast`, `--picture concept|track_N|danger|burst1..4|chain3|drop|slam|slam_soft|slam_hard|moves|track_change|hud_wide|screen_<notice|title|
title_update|pause|results|settings>`, `--tier low|medium|high`, `--screenshot x.png`, `--frames N`, `--strip K`,
`--strip-step S`, `--res WxH`, `--dp-scale`, `--safe top,bottom`, `--set name=value` (`src/core/tuning.h`), `--silent`,
`--no-audio`, `--offscreen`, `--flow-test`, `--lint`, `--fresh`, `--reduce-flashing`, `--mute bloom,lines`, `--no-hud`.
On Android they come from the `args` intent extra (debuggable builds); in a browser `?args=...`. Desktop exit codes: 0 ok,
1 start-up failed, 2 bad arguments, 3 GL errors, 4 benchmark invalid, 5 capture failed, 6 flow test failed, 7 a lint
failed. Log tags: `LIGHTWELL`, `LWBENCH`, `LWSIM`, `LWLIFE`, `FLOW`.

## Owner's rules (they hold for every run)

- **No subagents**: one agent works directly, except creative work: **Fable 5.2 is the creative lead** (the owner,
  2026-11-26) with full say over the visuals and the sounds it designs. A Fable subagent gets facts only (the owner's
  words, code and lines, commands, these rules), never another model's guesses or taste; the main agent verifies and
  relays.
- **PC runs are silent and off screen** (`--silent --offscreen`), on **at most 4 CPU cores**. Phones keep their sound.
- **Shared devices** (PLAN 3): every adb command with `-s <serial>`; nothing device-wide; check the foreground app
  first; take the lock file in `D:\Stuff\DevFolder\Android_Games\Raveform\captures\locks\`; force-stop only
  `dev.lightwell.game` (and `.dev`).
- Never edit, build or commit inside `..\Glowtide\` or `..\Raveform\` (the fork's sources: read and copy).
- Downloads, the public GitHub repository, pushes, the Netlify project and every production deploy need the owner's yes.
  The release key is the owner's to make. No destructive git or shell commands. Short chat replies.
- An original game (PLAN 0.7): no other game's name, piece names, terms, colours per shape, music or interface.

## Conventions

- C++20, no exceptions, no RTTI, warnings are errors. `src/sim` is integers only, deterministic, no allocation after
  `World::init`; the rules' beat phase is the band's (a tick is 800 samples at 48 kHz).
- OpenGL ES 3.0 / WebGL 2; shaders `#version 300 es` with the prelude (`shaders/prelude*.glsl`; `src/gfx/frame.h` mirrors
  its Frame block), validated by glslangValidator at build time and embedded. A uniform used in both stages needs the same
  precision. No constant arrays indexed by a variable (the 12R trap). No heap allocation in the steady-state frame.
- Python scripts that edit files: write them with the Write tool, not a bash heredoc (backslashes get mangled).
- Git: `C:\Program Files\Git\cmd\git.exe` (the PATH git is MSYS2's). Commit at working checkpoints. No remote until the
  owner's yes (P3).
