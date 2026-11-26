# P2 — Rules and first playable (gate)

Size L. Needs P1 (tasks 1 to 4 need only P0).

**Goal.** The game can be played: shards fall, turn, lock; rows light and burst on the beat of a click track; pieces
break and fall; chains happen; GAIN fills and the Drop fires. On a phone by touch, in the browser by keys and touch.
No screens, no music, one Track. The owner plays it and says whether the core is fun.

## Read first

`GAME_DESIGN.md` 2 to 6, 9, 12, 13. `TECH_SPEC.md` 3, 4, 6, 7.1, 7.2, 7.4, 8.2.

## Tasks

1. **The simulation** (TECH_SPEC 3): shapes from the table of strings, turns and shifts, the bag and rosters, gravity,
   lock delay, KEEP, the beat phase, lit rows and bursts, break and fall, chains, GAIN, the Drop, sections, the top,
   scoring, levels, events. Integers only, no allocation.
2. **Tests** (8.2's list). Write the break-and-fall wells as small pictures in the test file, before the code that has
   to pass them. PLAN 0.7: the turn and shift rules come from GAME_DESIGN 3.2 and nothing else.
3. **The bot** (GAME_DESIGN 13) and the headless tool's `--sim determinism`, `soak`, `stats`.
4. **Look at the rules through the bot** before a person does: `--sim stats --seeds 20` for each `fragmentRule` and
   `burstGrid`: rows a minute, chains by length, how long `play` and `sloppy` survive at each level. Put the table in
   `PROGRESS.md`. A chain of two or more should follow roughly one burst in four with `piece`; if it is under one in
   ten or over one in two, say so at the checkpoint.
5. **The song clock** (7.2) with a click: the mixer plays a tick on every beat and a higher one on the bar from its own
   beat phase; the game's ticks follow the heard samples. Test: after ten minutes the band's phase equals the
   simulation's.
6. **Input** (TECH_SPEC 4): touch gestures and keys, GAME_DESIGN 4's numbers as tweakables.
7. **The view** (TECH_SPEC 6): the falling shard's smoothing, lock, lit rows, bursts from real events, pieces falling
   and landing, chain callouts, the landing light, the rails' strips showing GAIN and rows, the DROP button, the Drop.
   Placeholder sounds through 7.4's timed commands: a knock on a lock, a noise burst on a burst, so the timing can be
   judged.
8. **A minimal run loop**: launch straight into a run on Track 1 with roster A; at the top, a two-second hold and a new
   run. A debug line: score, rows, level, GAIN.
9. **Sync check.** A scripted burst with the screen recorded is not possible on shared phones; instead log, for each
   burst, the heard-clock time the picture changed and the sample time its sound was mixed at. They must agree within
   one frame. The owner's ears judge the rest (the SYNC tweakable exists for it).
10. **Phone and browser.** The dev APK on the Moto and the tablet; the browser build by `web_check.mjs play` (the bot)
    and by keys in headless Chrome. `bench_play` and `bench_burst` on the Moto on the tier P1 chose.

## Exit checks

- [ ] `scripts\test.ps1` exits 0, with the simulation's tests and determinism (PC; and the Moto's hash equal to the
      PC's for seed 1 after 10,000 ticks).
- [ ] `--sim soak --minutes 30 --policy play` ends without a fault; `sloppy` tops out and the run restarts.
- [ ] Strips from real play: `burst4`, `chain3`, `drop`.
- [ ] The Moto: the contract holds in `bench_burst` with real rules; the simulation's tick under 0.2 ms P95.
- [ ] The browser: `web_check.mjs play` at 55 frames a second or more, no console error, late audio callbacks counted.
- [ ] The stats table of task 4 is in `PROGRESS.md`.

## Owner checkpoint — the game gate

Hand over the Moto with the dev APK, and the browser address. Say in three lines how to play. Ask:

1. Do bursts on the beat feel right, or late? (`burstGrid half` and `off` are a restart away: offer to switch live.)
2. Break and fall: fun, or chaos? Too easy? (`fragmentRule joined` and `slide` likewise.)
3. Is the well the right size, are the shards right, is the speed right at the start?
4. The gestures: does the shard go where the thumb means? Buttons instead?
5. The Drop: worth firing? Too strong?

This is the most important answer in the plan. Do not build P3 to P5 on a core the owner has not played. While
waiting: P4's tasks 1 and 2 (the band's code, offline) depend on nothing here.

## Not in this phase

Screens, save, music, other Tracks, hints, haptics, the updater.

## Notes

- If a rule in GAME_DESIGN turns out ambiguous, decide the simplest reading, write a test that pins it, and record it
  under "Choices made for the owner".
- Feel is in three numbers before anything else: the lock delay, the drag's cell fraction, the flick's threshold. Keep
  them one `--set` away and tell the owner they can be changed on the spot.
- A burst must never be heard late. If a sound cannot be sent ahead (the event was not announced), that is a bug in the
  simulation's events, not a reason to shorten `minFuse`.
