# P1 — Look proof (gate)

Size L. Needs P0.

**Goal.** The concept frame, drawn by the engine: the vault, the well filled as in `docs/concept/concept_gameplay.png`,
a shard falling with its landing light, a row lit; and a burst as a strip of frames. On all three tiers, inside the
performance contract on the floor phone. No rules: the well's contents come from a table. The owner looks and says
whether this is the spectacle they asked for.

## Read first

`GAME_DESIGN.md` 8 and 9 (the burst rows). `TECH_SPEC.md` 5 (all), 6, 8, 10. `..\Raveform\design\look.md` sections 1
to 3 and 7 (where the borrowed numbers come from), `..\Raveform\src\gfx\web\renderer_gl.cpp` (how its passes are
written for this API).

## Tasks

Build in this order; take a picture on the PC after each and keep them in `captures\p1\` (they are the record of what
each part adds). Run the Moto after tasks 4, 8 and 11, not only at the end.

1. **Camera, the frame's boxes, the wall and the floor** as flat-shaded geometry at GAME_DESIGN 8.2's numbers. Check
   against the concept at 1080 × 2400: the well's corners within 4 px.
2. **HDR target, bloom, composite** from P0 moved onto the 3D scene (TECH_SPEC 5.2 passes 7 and 8).
3. **The environment cube** for Track 1 (5.4) and metal shading on the frame.
4. **The cell**: the bevelled mesh, fused sides, reflection, the analytic core (5.3). The picture's well from a table
   (`--picture concept`). First Moto measurement: this shader is most of the frame's cost.
5. **Refraction**: the opaque copy and its read; Low's variant.
6. **The light grid** (5.5): cores light the wall, the floor and each other.
7. **The mirror floor** (pass 3) and ripples.
8. **The hall, blurred** (pass 2) and the shaft's strips with motes. Second Moto measurement.
9. **The lattice** on the wall (RAVEFORM's, adapted), the landing light, the strips in the rails, the top line.
10. **The shadow map** (Medium and High), the neighbour occlusion, the contact term for Low.
11. **A burst** from a script: lit row → debris, sparks, ring, pools, lattice impulse, shake (GAME_DESIGN 9). Strips
    `burst1` and `burst4` at one frame a step. Third Moto measurement with `bench_burst` (its bursts scripted for now).
12. **Tiers** (5.9) as one table of switches; `--tier`; the picture `tiers`. FXAA, grain, aberration.
13. **The stroke-font HUD** at GAME_DESIGN 8.5's places with dummy numbers, after the tone map.
14. **Checks.** The readability check (GAME_DESIGN 8.4) on `concept` in greyscale; the dark-pixel share (principle 4);
    the flash audit on `burst4`; the layout lint on the HUD.
15. **The browser.** The same pictures through `tools\web_check.mjs` at a phone's size; note the HDR format it got.
16. **The contract.** `scripts\bench-android.ps1 -Serial moto -Scenario bench_burst -Seconds 60 -Warmup 180 -AppArgs
    '--tier low'`, then `medium`, then `high`; the tablet the same. Per-pass GPU times into `PROGRESS.md`. If Low
    misses, walk TECH_SPEC 5.10's cut order, measuring after each cut, and stop when it passes.

## Exit checks

- [ ] `--picture concept` on the PC at High beside the concept frame: same composition, same light levels within the
      eye's judgement of the executor's numbers (mean luminance within 15%, dark share at least a quarter).
- [ ] The same picture captured on the Moto at Low and at the tier that passes the contract; on the tablet; in the
      browser.
- [ ] `burst1` and `burst4` strips as contact sheets, PC and Moto.
- [ ] The contract on the Moto: the tier that holds it is named, with late share, worst frame, CPU and per-pass GPU
      times. Zero heap allocations a frame.
- [ ] Lifecycle on the Moto: 20 cycles; every GPU object comes back (the cube, the meshes, the targets).
- [ ] Readability, dark share, flash audit and layout lint pass, or their numbers are in the note to the owner.

## Owner checkpoint — the look gate

Send: the Moto's captures at Low and at the best passing tier, the PC's High, the two strips, all beside the concept
frame; the benchmark table; and the dev APK on the Moto to hold. Ask:

1. Is this the spectacle you asked for? What is missing or wrong?
2. Is Low still good enough to be the game on a weak phone?
3. Glass, colour, the amount of glow: more, less, different?

Do not start P2's view work on a look the owner has not approved. While waiting, P2's tasks 1 to 4 (the simulation,
its tests and the headless tool) depend on nothing here: do those.

## Not in this phase

Rules, input, sound, Tracks 2 to 10, the marched shaft's final tuning (P6), screens.

## Notes

- The cell's fragment shader decides the frame rate. Keep it to one environment read, one refraction read (three on
  High), one light-grid read, one shadow read. Measure before adding anything.
- The hall is never seen sharp. Do not model it; forty boxes and a gradient are the whole of it.
- If the glass reads as plastic: more contrast in the environment cube (a bright oculus against a dark hall), a
  sharper highlight, a darker body. If it reads as flat neon: the core is too big or the refraction too weak.
- Every number moved from the spec goes into `PROGRESS.md` ("Deviations") with the picture that justified it.
