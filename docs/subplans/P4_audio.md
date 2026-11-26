# P4 — Audio

Size L. Needs P2 (tasks 1 and 2 need only P0).

**Goal.** The game sounds like one thing: a band that plays Track 1's song and follows the play through Groove, Build,
Drop and Break; the glass sound set; every scheduled sound on the beat; a reverb that puts it all in the vault. Then
two more songs (Tracks 2 and 3) in the taste the owner picked.

## Read first

`GAME_DESIGN.md` 9 (the Sound column), 11. `TECH_SPEC.md` 7 (all), 8.2. `..\Raveform\src\audio\reverb.h`, `dsp.h`.
`..\Glowtide\docs\TECH_SPEC.md` 6 (the mixer as built, the bank's recipes).

## Tasks

1. **The band's code** (TECH_SPEC 7.3) in the mixer: the sequencer on sixteenths with swing, the `Song` struct, the
   voices (drums, bass, pad, pluck, lead), patches as rows of numbers, the kick's ducking, sections, the commands.
   Offline first: `lightwell_headless --render-audio track1 --out x.wav` with a scripted run of sections.
2. **The reverb send and the delay** (RAVEFORM's `reverb.*`); the master limiter stays GLOWTIDE's. Measure the
   callback's cost offline (samples a second of CPU) before a phone hears it.
3. **Track 1's song sheet** (GAME_DESIGN 11.4) as data, in **three takes** (warm, bright, hard: patches and drum
   weight differ, notes do not). Render each: 32 bars walking Groove, Build, Drop, Break. `tools\wav_metrics.py` on
   each: loudness at the targets of GAME_DESIGN 11.4, no clipping, spectrum bands recorded.
4. **The glass set** (GAME_DESIGN 11.1) as recipes baked into the bank: tick, pluck, knock, deep knock with thud, hum,
   shatter in four sizes with three variants each, clink, GAIN click, the armed shimmer, the Drop's impact, crash,
   the level-up rise, the new-best figure, the empty-well chord, UI press and back. Render `sfx` as one file with a
   second between sounds, in order, and list the order in `PROGRESS.md` so the owner can name a sound by its number.
5. **The song follows the play** (GAME_DESIGN 11.3): sections from the simulation's `Section` events sent ahead by
   time; layers by height and level; danger's low-pass and heartbeat; the top's tape stop; pause's pad.
6. **Every event's sound** (GAME_DESIGN 9) from the view, pitched to the bar's chord (TECH_SPEC 7.5): the burst's stab
   through the band, chain steps climbing, clinks capped at six a step.
7. **On the beat.** The mixer test (a timed command lands on its sample). Then render `chain`: a scripted four-row
   burst with a three-step chain over the song, and check in the file that each shatter's onset is within 2 ms of its
   beat.
8. **The click goes.** P2's click track and placeholder sounds are removed.
9. **SETTINGS, SOUND**: music and effects levels, SYNC.
10. **Phones.** The Moto and the tablet: the callback's histogram in `bench_burst` (under 25% of its period at P99, no
    late callback), heap allocations zero, the contract unchanged.
11. **The browser.** `web_check.mjs play` with the CPU slowed four times at a phone's size: late callbacks counted. If
    there are any, do TECH_SPEC 7.6's replacement now, not later.
12. **Tracks 2 and 3** (UNDERTOW, HALOGEN), after the owner's pick: their sheets and patches from GAME_DESIGN 7's
    lines, rendered and measured the same way.

## Exit checks

- [ ] WAV files in `captures\p4\`: `track1_warm`, `track1_bright`, `track1_hard`, `sfx`, `chain`, `danger`, `over`,
      then `track2`, `track3`; a table of their loudness, peak and bands.
- [ ] The onset check of task 7 passes. The mixer and band tests pass.
- [ ] A run on the Moto with sound: no late callback in ten minutes of the bot (`bench_play --seconds 600`).
- [ ] The browser: no late callback in the slowed run, or 7.6's device is in and the same run is clean.
- [ ] PC runs stayed silent: `--silent`'s count of non-zero samples handed to the device is 0 in every PC run's log.

## Owner checkpoint (soft)

Send the three takes of Track 1 and the `sfx` file, then the build on the Moto. Ask:

1. Which take? What should the others borrow from it?
2. Is a burst on the beat as you hear it? (If early or late on your phone: SETTINGS, SOUND, SYNC, and tell me the
   number that fixed it.)
3. Any sound that grates, or that you never noticed?
4. The Drop: does it land?

Until the owner answers, take `warm` and go on; write Tracks 2 and 3 after the answer if it comes within the phase,
otherwise in `warm`'s taste and redo on request.

## Not in this phase

Songs 4 to 10 (P5), a judged on-the-beat bonus (out of scope, PLAN 10), voice, recorded samples.

## Notes

- The executor cannot hear. Every claim about sound in a report is a number (loudness, onset time, callback cost) or a
  question to the owner.
- Fewer, better voices beat many thin ones: a pad of three saws through a moving filter and the reverb is the body of
  every song. Spend the tuning there and on the kick.
- Nothing is downloaded: no samples, no libraries. If a sound cannot be synthesized well, say so at the checkpoint.
- Phones keep their sound; anything run on the PC is `--silent`.
