# LIGHTWELL — Progress

Read `PLAN.md` first. This file is the running record: phase status, what was measured, choices made for the owner,
deviations from the specs, open questions. Newest information first within each section.

## Phase status (2026-11-26)

The owner set the goal "implement the plan to completion" on 2026-11-26 in the planning session; the executor is Opus 5.5
working directly (no subagents).

| Phase | Status | Notes |
|---|---|---|
| P0 Fork and bootstrap | Done on the PC and in the browser; **the device checks wait for a phone** | No phone was attached on 2026-11-26 (`adb devices` empty, no mDNS service): the Moto and tablet steps (install, capture, `bench_idle`, lifecycle) are not run. The dev APK builds |
| P1 Look proof | The engine draws the concept frame on all three tiers on the PC and in the browser; strips of a 1-row and a 4-row burst, a chain and the Drop. **The look gate (the owner's eyes) and the Moto contract wait** | `captures/p1/tiers_vs_concept.png` |
| P2 Rules and first playable | Rules, bot, tests, gestures, keys, song clock, view: playable on the PC and in the browser. **The game gate waits for the owner's play** | |
| P3 Game loop and updater | Screens, HUD, save, hints, haptics hooks, flow test done; the repository, pipeline and the update's end-to-end proof wait for the owner's yes | |
| P4 Audio | The band (ten songs), the glass set, timed one-shots, reverb, offline renders. **The owner's ears** | `captures/p4/*.wav` |
| P5 The set | Ten Tracks as data (palette, glass, vault, song, vault feature); the attract run; the palette cross-fades over two seconds at a Track change | `captures/p5/tracks_sheet.png` |
| P6 Polish | PC and browser parts done: icon, REDUCE FLASHING and the flash audit, the first-launch tier probe (Android), the marched shaft on High, the top (cores out top-down over a bar, shaft narrowing), the empty well's ring, the keys on a computer's title, the layout lint over every screen at the eight frames and four landscape windows (SETTINGS gets a short layout), sanitizers. **The device matrix, the probe's check and the soak wait for a phone; the feel sign-off waits for the owner** | `captures/icon_512.png`, `captures/p6/flash/` |
| P7 Release and web | 1.0.0 (b25f0fe). Public repository https://github.com/rockenrooster/lightwell pushed 2026-11-27 with `[skip ci]` (no debug-signed release). The browser build is live at **https://lightwell-game.netlify.app** (site `lightwell-game`, "lightwell" was taken; one production deploy 2026-11-27 of build 1.0.0, 1.49 MB; draft and live pass `web_check.mjs` flow/play/reload). The release key made 2026-11-27 with `scripts\release-key.ps1 -Generate` at the owner's ask (a random password in `keys\lightwell-release.password.txt`, never printed; the owner backs `keys\` up): certificate CN=LIGHTWELL, SHA-256 `6057c745876b87afe9b5ef95e18848c678b09410b101b6eb53db1739ca2f9f6f`. **First release `build-40`, "LIGHTWELL 1.0.0 build 40"**, signed with it (APK 3.21 MB; the latest-download link answers). Not done: the Moto checks (install, release-check, the in-app update). Also on **GitHub Pages**, https://rockenrooster.github.io/lightwell/ (2026-11-27, the build of 1e782a5: a phone's first touch asks for full screen, an iPhone gets an Add to Home Screen hint; `scripts\pages-web.ps1`, free; flow/play/reload pass headless there). Netlify still has b25f0fe's build, without the full-screen request: another production deploy is the owner's call | |

## Fable passes (2026-11-26/27; the owner made Fable 5.2 the creative lead with full say over look and sound)

One Fable agent did all of these; Opus briefed facts, verified (diff, tests, flow test, flash audit both ways, layout
lint) and committed. All judged from stills and audio numbers; the owner listened on a phone through the PC's server.
- The hardest SLAM's crack, v5 (approved: "sounds good"): v2's dry crackle in avalanches, no resonators. Then the hard
  impact's visuals matched to it (cold-white hairline cracks only in glass, a glint per snap, no embers, one shallow
  shock wave, a rigid stack) and made heavier (full thud under the crack, a 50-110 ms hold, a harder camera kick).
- Bursts on one force ladder (rows, plus half a row a chain step): 1 a clean pop; 2 a 25 ms hold and the thud; 3 50 ms
  and a ring; 4 75 ms and two rings; 5 or a chain 100 ms and three. The Drop tops it, with its own haptic (90 ms full,
  40 ms gap, 60 ms aftershock). The Drop's flash is softer and longer and still at the audit's limit (3 swings a second).
- Sound: clears no longer cut off (shatter and crash tails fade, the chord stab releases over 0.25 s, a stolen voice
  fades over 30 ms); every pitched one-shot follows the bar's chord with whole-number glass overtones; the turn pluck is
  about 5 dB quieter.
- The HUD's Track line and the KEEP/NEXT labels are larger. The music slider's 100% (the default) is the old 20% (the
  owner). The title shows `V<version>  BUILD <commit count>  <commit>` on local builds.

## Effects pass (2026-11-26, the owner: "everything's a visual effect", "go nuts", bursts 1x/2x/4x/8x by rows, no rings)

- Every move is drawn: a shard grows in out of a beam from the oculus; glints off it; a move leans it, smears an afterimage,
  throws sparks off its trailing edge and scrapes sparks along the stack; a push into a wall shoves it and springs back; a
  turn spins it round (a spring) with a swirl of light; a blocked turn shudders; a soft drop stretches it and streams flame
  off its top; KEEP pulls light in.
- A SLAM is heavy by how far it fell: streaks a column collapsing onto it, the piece squashing white-hot on its foot, the
  stack shuddering under it (a wave of light down to the floor, spray off the plinth), sparks, impact streaks, chips,
  embers, glass dust, the wall dented and lit, the camera jolted and punched in, a pulse of aberration and bloom, a
  refractive shock wave (the composite bends the image, its colours split at the front), the floor's mirror rippling.
- A flick down's speed sets how hard its SLAM hits (the owner: "impact harder depending on how fast you swipe down"; then
  "a standard swipe seems to do max", "a fast human swipe should be max"). The finger's speed over the flick's last 40 ms
  in dp a second (a human measure: a dp is about 0.16 mm), from the touch events' own timestamps (a frame's events used to
  share one time, which read as very fast), against the player's standard flick: force (speed / standard)^1.05, 0.6 to
  2.5, so about 2.4 times the standard hits as hard as it gets. The standard starts at `tune.flickRef` (4500 dp/s, about
  0.7 m/s) and drifts toward this player's own flicks, a tenth of the way a flick, within 0.7 to 1.6 times flickRef. A key,
  the button and the bot hit at 1. The force scales the shock wave (wider, stronger, longer), the stack's shudder, the
  camera, the sparks, impact streaks, chips, embers and dust; over the default the dust rolls out along the stack and sparks
  splash up; from 1.6 to 2.5 (the owner: more at full speed) a freeze-frame of 35 to 70 ms with the shake running through
  it, cracks of light splitting out through the stack, a second shock wave, big shards, embers, a harder camera kick, and
  glass cracking (the owner): `crack` a, b, c in the bank (`synth.cpp` renderCrack), the fourth design. The first rang like
  bells ("bell dings"); the second, dense crackle, was the closest but "more electrical" (centred at 8-10 kHz, 42-54% of its
  energy above 8 kHz, six fixed tones colouring every click, even density); the third, struck fragments ringing 10-45 ms in
  slowing bursts, was "chunky ice cubes falling into a glass cup". Now the second's crackle and snaps with every click
  band-limited (about 1-6 kHz), half of each rung through its own short band-pass (1.5-4 ms, a new frequency each: a glassy
  grain, no tone building up), the run lurching in waves. Measured on `--render-audio slams` (the game's mix, no music):
  centred at 4.7-5.2 kHz, 13-15% above 8 kHz, rings 7-8 ms, spectral flatness 0.27-0.32 (v2 0.32-0.46, v3 0.04-0.09), its
  strongest line 19-24 dB over the median; peak -2.9 dBFS. Cheap resonators: the bank still builds in about 0.52 s on this
  PC. Played at 0.9 to 1.3 by how hard, the variants in turn, over the thud at 0.55, a strong buzz. (The earlier previews
  were cut from the `sfx` render, where a shatter's 1.75 s tail rang under crack a: `sfx` now spaces each sound by its
  length.)
- No dings or bongs on any SLAM (the owner): the slam sound is impact only, the 120-50 Hz thud, a short bright tick and a
  dull thump (its glass ring is gone), and no knock under it. A gravity lock keeps its knock. The thud grows with the
  flick. The light grows only to 1.25 times the default (the flashing audit: `slam_hard` passes both ways). Not yet felt
  or heard on a phone; the sounds are judged by spectrograms and measures (`captures/p4/slams.wav`: a slam, three of the
  hardest, the three cracks alone).
- SETTINGS, SOUND, MUSIC is a volume slider (the owner): 0 to 100% in 5% steps, 0 off, 50% by default (the save's
  `music_volume`; an old save's `music=0` stays off). Heard as it moves (the mixer eases the level over 0.1 s), saved when
  let go. Side by side with EFFECTS in the short layout; the layout lint passes every screen on all twelve frames.
- Bursts scale with the rows at once: one row 1, two 2, three 4, four 8 (sparks, embers; chunks by the square root, as
  they cover the frame). Before the burst the lit rows charge: light sucked in, lightning along them (two rows or more),
  heating white, trembling, the well rumbling and drawing in. Then the flash-bang (a white-hot pop with a lens streak), a
  shock wave, a blade of light along each row, from two rows sparks flung every way and firework shells (2, 5, 10); from
  three a pillar of light up the well and aftershocks along the rows. No rings on explosions (the owner).
- Lit rows crackle; danger drips sparks off the top line; a level or Track change showers embers; GAIN sparks up its rail.
- The music plays at half volume by default (the MUSIC slider's 50%, the music and its reverb; the owner).
- Checked: the flashing audit passes every effect picture both ways and the 4-row burst on all three tiers (at most 3
  swings a second); `bench_burst` 0 heap allocations a frame, 39 draw calls, at most 1128 sparks and 733 chunks; the
  browser 56 frames a second playing; tests, determinism, the flow test on the PC and in the browser. Pictures: `slam`,
  `moves`, `burst2`, `burst3` (strips in `captures/p6/fx/`). Not yet seen on a phone.

## Forked from

- GLOWTIDE `main` at `dff405a` (2026-11-25): `CMakeLists.txt`, `cmake/`, `scripts/`, `tools/` (not `band_table.py`),
  `web/`, `android/`, `.github/workflows/release.yml`, `assets/font/`, `src/core/`, `src/platform/`, `src/gfx/` (gl, shader,
  target, text, the font atlas, debug_draw), `src/audio/` (rewritten since), `src/game/` (app, ui, save, bench, audio_out,
  input, refresh; game, screens and pictures as skeletons), `shaders/` (prelude, text, debug, fullscreen). Committed
  untouched as `1b97fc4`, then renamed (`glowtide` → `lightwell`, `GT_` → `LW_`, `gt` → `lw`, port 8091 → 8093).
- RAVEFORM `main` at `6759ff5` (2026-11-25): `design/palettes.json`, `look.json`, `vector_font.txt` (copied unchanged,
  turned into `src/game/design_data.h` by `tools/design_data.py`); `ApkUpdater.java`, `ApkInstallReceiver.java` (renamed;
  `cleanup` called at start); the capsule, soft-light, bloom and composite designs, ported to OpenGL ES 3.0
  (`src/gfx/lines`, `post`, `shaders/capsule.*`, `glow.*`, `bloom_*.frag`, `composite.frag`); the stroke font reader.

## Choices made for the owner

- PLAN 2's decisions kept as proposed (the owner set the goal without changing them): the name LIGHTWELL, the vault and
  glass look, the four rule twists, the fork. `git init` done locally.
- The palette's three shard hues are the three of five `enemyCandidates` farthest apart round the hue wheel that pass
  RAVEFORM's selection rule. Track 1 got magenta `#db6ffb`, sky blue `#51bcfb` and teal `#2bdcb3` (GAME_DESIGN 8.3 had
  guessed blue `#6589fc`; the rule chose the farther sky blue).
- The floor's mirror is a screen-space reflection in the composite (the image above the floor line, rippled, fading),
  not a mirrored pass (TECH_SPEC 5.2 pass 3): the camera looks almost level, so it is the same picture for no extra pass.
- The reverb is a small 8-line FDN written here (RAVEFORM's design), not RAVEFORM's `reverb.cpp`, which needs its music
  data and FFT.
- Design data is a generated header checked by `scripts\test.ps1` (`tools/design_data.py --check`), not JSON parsed at
  start-up: no parser in the app.
- REDUCE FLASHING also halves the shaft's burst and Drop flood (GAME_DESIGN 8.6 names the beat, the Drop bloom, the
  aberration and the shake; the shaft flood was the next brightest swing).
- The icon is a lit glass elbow (three cells) with its neon core in the shaft, not one cell: one cell read as a plain
  square at 48 px.
- The stroke font has no multiplication sign: the HUD writes `X2 CHAIN` and `X2` in Drop Time.
- The burst's light on the vault is its row's colour, strongest near the row (a global white flash washed the frame grey:
  dark share 0.09 against the concept's 0.27).
- The Drop fires on the next beat (GAME_DESIGN 5.5); the band restarts its bar there, so the song's Drop lands on it.
- A tick of the rules is 800 samples at 48 kHz; the band's beat phase is the rules' (u64, 800 × 2^32 a beat).

## Measured (PC and browser; no device yet)

| What | Value |
|---|---|
| Concept picture, engine at High / Medium / Low (1080 × 2400) | dark share 0.253 / 0.270 / 0.289; mean luminance 0.298 / 0.289 / 0.280 (concept painting 0.266 / 0.259) |
| `bench_play` on the PC (desktop timing is informational; a hidden window is throttled to ~30 Hz) | heap allocations a frame 0, draw calls 39, the rules' tick 0.01 ms P95 |
| Browser (headless Chrome, 390 × 844 CSS px at 3x, this PC's GPU) | 56 frames a second playing; HDR target R11F_G11F_B10F; save in localStorage; flow test 34/34 |
| Rules | `--sim stats --seeds 10 --minutes 15 --policy play`: 44 rows a minute, the play bot reaches level 40 in about 9 minutes; chains follow 8% of bursts (2: 300, 3: 26, 4+: 4 over 10 runs); 2.8 Drops a run; the sloppy bot tops out in about 35 s |
| Audio renders (`captures/p4`), the band in RAVEFORM's sound (2026-11-26, the owner: "music is kind of annoying", then "for audio, think Raveform style") | Tracks 1-10: -14.5 to -16.2 LUFS, no clipping. Track 1 by RAVEFORM's `setlist.py` columns (dB of the mix: below 250 Hz / 250 Hz-2.5 kHz / 2.5-6 kHz / 6-16 kHz / phone band) -2.0 / -4.9 / -14.9 / -19.6 / -4.8 against RAVEFORM's First Light -2.2 / -4.6 / -13.6 / -18.1 / -4.2; Club / Arcade / Velvet -15.7 / -15.7 / -15.0 LUFS; chain -16.6 LUFS. The band renders 52x real time on one PC core |
| Glass bank build | 791 ms in the browser on this PC |
| Flash audit (`tools/flash_audit.py`, 150 frames at 60 Hz, High) | swings in a second, off / on: `burst4` 2 / 2, `drop` 3 / 0 (brightness 0.24-0.54 / 0.24-0.42), `track_change` 0 / 0: passes both ways |
| Sanitizers (`build-desktop -Sanitize`: ASan + UBSan) | no report: 1474 checks, a soak to level 40 (8.8 min), determinism (same hash), an audio render |
| Tests | 1474 checks pass; determinism over 10 minutes; seed 1's hash after 10,000 ticks `18172b38b3b1b6ac` |

## Deviations

- TECH_SPEC 5.2's mirror pass (3) is the composite's screen-space floor (above).
- TECH_SPEC 5.4's environment cube is 8-bit, stored as sqrt(c / 4), mipmapped by the driver; it is drawn in the first
  `prepare()` after `setLook` (WebGL refuses a draw before the Frame block has a buffer).
- The core's half size is 0.11 of a cell (GAME_DESIGN 8.3 said a box 0.56 across): at 0.28 the cores read as white slabs
  over the whole cell; at 0.11 they are neon bars in thick glass, as the concept shows. `restCore` 1.5 (was 1.8).
- The chains share (8% of bursts for the play bot) is under GAME_DESIGN's one in ten: the bot plays flat and leaves few
  holes. Reported for the P2 checkpoint, not changed.

## Open questions for the owner

1. The look gate (P1): is `captures/p1/concept_high.png` (and the build) the spectacle you asked for?
2. The game gate (P2): bursts on the beat, break and fall, the well's size, the gestures, the Drop.
3. The repository (P3): create the public `rockenrooster/lightwell` and push? Then the release key (`scripts\release-key.ps1`).
4. The sound (P4): the band now plays RAVEFORM's three sounds, Club (the default), Arcade and Velvet
   (`captures/p4/track1_club.wav`, `_arcade`, `_velvet`). Keep Club, pick another, or offer all three in SETTINGS as
   RAVEFORM does?
5. The phones: none was attached on 2026-11-26; the device checks run when one is.
