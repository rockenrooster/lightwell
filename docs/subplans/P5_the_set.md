# P5 — The set

Size L. Needs P3 and P4.

**Goal.** All ten Tracks: each with its palette, glass, vault, roster and song; the change from one to the next; SET
COMPLETE and the encore; starting on any Track reached; the bot's run behind the title. After this the game is whole.

## Read first

`GAME_DESIGN.md` 3.4, 6, 7, 8.2, 8.3, 9 (Track change), 11. `TECH_SPEC.md` 5.4, 5.6, 7.3.

## Tasks

1. **A Track is one row of data**: palette id, tempo, song, roster, glass (tint rule, roughness, bevel, metal, core
   colour rule, dispersion), vault (hall parameters, the shaft's width and colour, the floor's kind, one feature). Track
   1 moves into that table unchanged; its pictures must not change (`--picture track_1` before and after, compared).
2. **Glass** for Tracks 2 to 10 (GAME_DESIGN 7's column) as parameters of the one cell shader. No new shader unless a
   Track cannot be said in parameters; Track 9's mirror cells are metal 1 with `F0` from the tint.
3. **Vault features**, one a Track, each a small addition to the hall or floor shader behind a parameter: 2 the swell
   and caustics, 3 strip lights, 4 light curtains, 5 embers and floor seams, 6 the wide shaft, 7 the sun disc, 8 the
   grid floor, 9 the mirrorball's dots, 10 the low sun and long shafts. Each is drawn into the blurred hall or the
   light grid, so none costs full-resolution fill. Measure each on the Moto as it lands.
4. **Songs 4 to 10** from GAME_DESIGN 7's lines, in the owner's chosen taste: sheets, patches, renders, the metrics
   table. Track 10's Drop brings back Track 1's arpeggio.
5. **The Track change** (GAME_DESIGN 9): on the bar line after the 40th row, two bars of cross-fade (palette, glass
   parameters, two environment cubes, hall parameters), the new song in under a filter sweep, the new tempo taken by
   the simulation and the band on the same bar line, the name card. The new cube is built ahead, sliced over frames,
   starting at row 30. Strip `track_change`.
6. **Rosters** by Track (GAME_DESIGN 3.4); the five-cell shards' first appearance gets a one-time callout.
7. **SET COMPLETE and the encore** (GAME_DESIGN 6): the card, levels 41 and up, the shrinking lock delay.
8. **The Track strip** on the title: the Tracks reached, each in its palette; PLAY starts there. Bests per start Track.
9. **The attract run**: the bot plays Track 1 behind the title at half sound, restarting quietly at the top; the first
   touch anywhere brings the menu forward.
10. **Balance through the bot**: `--sim stats --seeds 20` from each start Track: minutes survived by `play` and
    `sloppy`, rows a minute, chains, Drops. The curve should fall steadily; a cliff between two Tracks (survival more
    than halved) is a roster or speed step to soften. Table in `PROGRESS.md`.
11. **Pictures**: `track_1` … `track_10` on the PC at High and on the Moto at its tier; `scripts\review.ps1 -Set
    tracks` as one sheet. The readability check and the dark share on each Track (pale glass on a pale hall, Track 6,
    is the one to watch).
12. **Benchmarks**: `bench_burst --track N` for every N on the Moto; a `bench_play` run started four rows short of a Track change, for
    each change (no frame over 50 ms); the tablet; the browser.

## Exit checks

- [ ] The bot plays from Track 1 through SET COMPLETE into the encore in the headless tool and in the app
      (`--bot play --fast-forward`), without a fault.
- [ ] Ten Track pictures, PC and Moto; the readability check passes on all ten or the exceptions are listed.
- [ ] The contract holds on the Moto on every Track and across every change. The APK is under 20 MB.
- [ ] Ten songs rendered, measured, in `captures\p5\`.
- [ ] The flow test covers the Track strip, a Track change and SET COMPLETE. Save keeps the furthest Track.

## Owner checkpoint (soft)

The whole set on the phone. Ask:

1. Which Tracks are the best to look at and to hear; which should be redone? (`mirage` and `toybox` are spare
   palettes.)
2. Is the order right? Does it get hard at the right speed?
3. The Track change: an event, or an interruption?

## Not in this phase

New rules, new modes, the tier probe and the last effects pass (P6), the icon (P6).

## Notes

- Ten Tracks are ten rows. If a Track needs code only it uses, look again at whether the feature is worth it.
- Cross-fading two environment cubes doubles the cell's environment reads for two bars: measure the change itself.
- Tempo changes are the one place the simulation and the band can part: test the phase equality across a change.
