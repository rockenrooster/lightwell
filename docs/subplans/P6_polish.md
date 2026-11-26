# P6 — Polish

Size M. Needs P5.

**Goal.** The last tenth: every effect at its final amount, the tier probe, REDUCE FLASHING, the icon, the full device
matrix, a heat soak. The owner signs off on feel.

## Read first

`GAME_DESIGN.md` 8.6, 9, 10. `TECH_SPEC.md` 5.9, 5.10, 8. `PROGRESS.md`'s open questions and every checkpoint answer
the owner has given: this phase is where they are all closed.

## Tasks

1. **The owner's list.** Everything the owner asked for at P1 to P5's checkpoints that is still open, first.
2. **The effects pass**, event by event down GAME_DESIGN 9's table, a strip each: nothing missing, nothing doubled,
   amounts as specified or as the owner changed them. The Drop gets the most care: the beat of near silence, the
   impact, the flood of the shaft, the confetti.
3. **The marched shaft** on High (TECH_SPEC 5.6): the stack's shadows through the haze, light through a burst row.
4. **The tier probe** (TECH_SPEC 5.9) behind the loading card; `tier.txt`; SETTINGS, LOOK. Check on the Moto and the
   tablet that the tier it picks holds the contract, three cold launches each.
5. **REDUCE FLASHING** (GAME_DESIGN 8.6): every beat amount halved, no Drop bloom burst, no aberration, no shake over
   2 px. The flash audit on the `burst4`, `drop` and `track_change` strips with it on and off.
6. **Top-out and results**: the lights going out, the tape stop, the results' count-up, NEW BEST.
7. **The icon** (`tools/make_icon.py`, redrawn): one lit glass cell with its core, on the vault's dark, in Track 1's
   palette; adaptive layers; the browser's icons and manifest.
8. **Text pass**: every string in one table, upper case in the stroke font, nothing clipped at the eight frames.
9. **The browser**: the wide layout, keys shown on the title on a computer, the loading screen, the "tap to start
   sound" moment, a phone held sideways (a cover asking for portrait), iOS's home-screen app.
10. **The device matrix** (`scripts\matrix-android.ps1`): the Moto and the tablet; with the owner's yes, the OnePlus
    12R and the S25 Ultra: install, flow, pictures against the PC's, back key, save, cold start, lifecycle, both
    benchmarks, refresh rate.
11. **Soak**: 20 minutes of `bench_play` on the heaviest Track on the Moto: temperature and memory a minute; the late
    share in the last five minutes against the first five.
12. **Sanitizers** (GLOWTIDE's `-Sanitize`): the tests and a ten-minute headless soak under ASan and UBSan.

## Exit checks

- [ ] Every row of GAME_DESIGN 9 has a strip in `captures\p6\` and a sound in the build.
- [ ] The probe's tier holds the contract on the Moto and the tablet; the matrix files are in `captures\matrix\`.
- [ ] The flash audit passes with REDUCE FLASHING on, and its numbers with it off are recorded.
- [ ] The soak: no late-share rise of more than two points, memory flat, no crash.
- [ ] Sanitizers: no report. The flow test and the lints pass everywhere.
- [ ] `PROGRESS.md` has no open question without an owner's answer or a recorded choice.

## Owner checkpoint — sign-off on feel

The release candidate on the phone and the browser address. Ask for a play of at least one whole run and for anything
that is still wrong. Fix, then ask again. P7 starts on "ship it".

## Not in this phase

New content, new rules, new screens.

## Notes

- Polish is subtraction as often as addition: if two effects fight for one moment, the quieter one goes.
- A change after the matrix has run means the matrix runs again on the Moto at least.
