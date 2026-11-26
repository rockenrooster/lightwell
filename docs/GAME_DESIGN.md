# LIGHTWELL — Game Design

Read `PLAN.md` first. Every number here is a starting value (PLAN 0.6) and lives in a table or a tweakable
(section 12). Times are in simulation ticks (60 a second) unless a unit is given.

| Section | Holds |
|---|---|
| 1 | The reference, and what this game is not |
| 2 | The well and a run |
| 3 | Shards: the set, turning, the bag, rosters |
| 4 | Controls and timings |
| 5 | Rules: locking, bursts on the beat, break and fall, chains, GAIN, the Drop, the top |
| 6 | Scoring, levels, Tracks |
| 7 | The set: ten Tracks |
| 8 | Look |
| 9 | Juice: every event's picture, sound and touch |
| 10 | Screens |
| 11 | Sound and music |
| 12 | Tweakables |
| 13 | The bot |

---

## 1. The reference

The owner asked for a game "similar to Tetris" that is "visually impressive, pretty" with "awesome audio": "think
Crysis graphics". The reference is the kind of play (shapes fall, you turn and place them, full rows go), not any one
game. LIGHTWELL keeps that kind of play and changes what happens around it:

| The genre's habit | LIGHTWELL |
|---|---|
| A full row vanishes at once | It lights, hums, and **bursts on the next beat** |
| Rows above slide down as one slab | **Pieces break and fall**: each fragment drops on its own, and chains follow |
| The game speeds up and that is all | The player **conducts the song**: GAIN is the Build, the Drop is theirs to fire |
| Seven four-cell shapes, a colour each | **Thirteen shards** of three, four and five cells; colour belongs to the Track, not the shape |
| A ten-wide board | A **nine by eighteen** well |

Never used anywhere in the game, its code's user-facing strings or its store text: another game's name, its piece
names or letters, its terms for moves, its tunes.

---

## 2. The well and a run

- The well is 9 columns by 18 rows, with 4 hidden rows above for arriving shards. Column 0 is the left, row 0 the floor.
- One shard falls at a time. The player moves it, turns it, drops it. It locks when it rests.
- A full row lights. On the next beat it bursts. What is left of each piece above falls as its own fragment. New full
  rows burst half a beat later, as a chain.
- Bursts fill GAIN. At full GAIN the DROP button lights; pressed, the bottom four rows blow out on the next beat and
  the next eight bars score double.
- Every 10 rows the shards fall faster; every 40 rows the Track changes: a new palette, vault, glass and song.
- The run ends when a shard cannot enter the well or locks wholly above it.

A first run should last three to six minutes; a good one, twenty.

---

## 3. Shards

### 3.1 The set

Thirteen shards, each drawn in the square box it turns in, as it arrives (top row first):

```
ROD      ELBOW   BEAM     SLAB   TEE    HOOK-L  HOOK-R  STEP-L  STEP-R  FLAG-L  FLAG-R  CUP    CROSS
...      X.      ....     XX     .X.    X..     ..X     .XX     XX.     XX.     .XX     X.X    .X.
XXX      XX      XXXX     XX     XXX    XXX     XXX     XX.     .XX     XX.     .XX     XXX    XXX
...              ....            ...    ...     ...     ...     ...     X..     ..X     ...    .X.
                 ....
```

Three cells: ROD, ELBOW. Four: BEAM, SLAB, TEE, HOOK-L, HOOK-R, STEP-L, STEP-R. Five: FLAG-L, FLAG-R, CUP, CROSS.

### 3.2 Turning

A shard turns a quarter turn about the centre of its box (2 × 2, 3 × 3 or 4 × 4), clockwise or counter-clockwise. The
four positions of each shard are a table generated from the pictures above at start-up; nothing is typed by hand.

If the turned position is blocked, try these shifts in order and take the first that fits; if none fits the turn does
not happen:

| Turn | Shifts tried, in cells (x, y) |
|---|---|
| Clockwise | (0,0), (−1,0), (+1,0), (0,+1), then for BEAM only (−2,0), (+2,0) |
| Counter-clockwise | (0,0), (+1,0), (−1,0), (0,+1), then for BEAM only (+2,0), (−2,0) |

The upward shift (0,+1) is allowed only while the shard rests on something, and once per shard.

### 3.3 Arriving

A shard arrives in the position drawn above, its box centred (box left edge at column `(9 − box width) / 2`, rounded
down), its lowest cells in row 18, the first hidden row. If any of its cells is taken, the run ends.

### 3.4 The bag and the rosters

Shards are dealt from a bag: the Track's roster says how many copies of each shard go in; the bag is shuffled with the
simulation's random stream, dealt to the end, and refilled. The run's first shard is never a STEP or a CROSS (re-deal).
Three coming shards are shown.

| Roster | Tracks | ROD | ELBOW | Each of the seven four-cell shards | FLAG-L | FLAG-R | CUP | CROSS |
|---|---|---|---|---|---|---|---|---|
| A | 1–2 | 2 | 2 | 1 | – | – | – | – |
| B | 3–4 | 1 | 1 | 2 | – | – | – | – |
| C | 5–7 | 1 | 1 | 2 | 1 | 1 | 1 | – |
| D | 8–10, encore | 1 | 1 | 2 | 1 | 1 | 1 | 1 |

### 3.5 KEEP

One shard can be kept aside: the falling shard goes to the KEEP slot and the kept one (or, the first time, the next
one) arrives. Once per shard: after a keep, the slot is locked until a shard locks.

---

## 4. Controls and timings

### 4.1 Touch (phones; the browser on a touch screen)

The whole screen below the top bar is the gesture area. Gestures are relative: the thumb can be anywhere.

| Gesture | Does |
|---|---|
| Drag sideways | Moves the shard one column for every 0.9 of a cell's width the finger travels |
| Tap (under 200 ms, under 0.3 of a cell of travel) | Turns: right half of the screen clockwise, left half counter-clockwise |
| Drag down and hold | Soft drop while the finger is a cell or more below where it went down |
| Flick down (3 cells of travel inside 120 ms) | SLAM: the shard drops to the landing light and locks at once |
| Flick up | KEEP (so does a tap on the KEEP slot) |
| DROP button, bottom centre | Fires the Drop when GAIN is full |
| Pause ring, top right | Pause |

A gesture is sideways or vertical by its dominant direction over its last 80 ms; a sideways drag never ends in a SLAM.
SETTINGS, CONTROLS offers BUTTONS instead: left and right bottom left, the two turns bottom right, SLAM above them.

### 4.2 Keys (the browser on a computer; the PC build)

Left / Right move, Down soft drop, Space SLAM, Up or X turn clockwise, Z counter-clockwise, C or Shift KEEP, Enter or
D the Drop, Esc or P pause. Held Left or Right repeats: first after 10 ticks, then every 2.

### 4.3 Timings

| Thing | Value |
|---|---|
| Fall | One row every `max(1, round(48 × 0.90^(level − 1)))` ticks: level 1 48, 10 19, 20 6, 30 2, 40 1 |
| Soft drop | The fall interval divided by 20, at least one row every 2 ticks |
| Lock delay | A resting shard locks after 30 ticks. A move or turn that succeeds restarts the delay, 12 times at most; reaching a new lowest row gives the 12 back |
| After a lock with no full row | The next shard arrives 6 ticks later |
| Encore (level 41 and up) | The lock delay shrinks one tick a level from 30 to 15 |

---

## 5. Rules

### 5.1 The song's clock

The simulation carries the Track's tempo as a beat phase advanced every tick (fixed point; TECH_SPEC 3.3). A bar is
four beats. Everything below that says "beat" or "bar" means that phase, which the music follows (TECH_SPEC 7.2).

### 5.2 Lit rows and bursts

When a shard locks, every full row becomes **lit**. No new shard arrives while a row is lit. The lit rows burst
together on the first beat that is at least 12 ticks away (`minFuse`), so the wait is between 0.2 s and a beat.
A burst removes every cell of its rows.

### 5.3 Break and fall

Each locked cell remembers which piece it came from. After a burst:

1. For every piece that lost cells, what is left is split into groups of cells joined side to side; each group is now
   a piece of its own (a fragment).
2. Every piece in the well, bottom-most first, falls one row if nothing is under any of its cells; repeat until nothing
   moves. Fragments fall straight down and never turn.
3. If there are full rows now, they are lit and burst half a beat later (at least `minFuse` ticks): the chain's next
   step. Go to 1.
4. Otherwise the next shard arrives 12 ticks after the last burst.

A resting well therefore never has a floating piece. The rules work the falls out at once; the view shows them falling
(section 9).

### 5.4 GAIN

GAIN holds 16. A burst of `n` rows at chain step `k` (the first burst is step 1) adds `n × k`, and one more if `n` is
4 or more. At 11 the song goes into its Build. At 16 the Drop is armed: the DROP button lights and GAIN stops filling.

### 5.5 The Drop

Pressed while armed, the Drop fires on the first beat at least 12 ticks away on which no row is lit:

- every cell in rows 0 to 3 is destroyed, and break and fall (5.3) runs from its step 1; a chain may follow;
- a shard that was falling goes back to where it arrived, as it arrived;
- GAIN returns to 0 and stays there for **Drop Time**: 8 bars in which every score is doubled;
- then the **Break**: 4 bars. Then the Groove again. GAIN fills from the Break on.

The song's section is therefore: **Groove** (GAIN under 11), **Build** (11 and up, armed or not), **Drop** (Drop
Time), **Break**.

### 5.6 The top

A red line marks the top of row 17. The run ends when a shard arrives on taken cells (3.3) or locks with every cell
above the line. Height 14 and up (the highest taken row, counted from 1) is **danger**; 16 and up is **last call**
(section 9).

Stretch, only if the owner asks (PLAN 10): IN TIME, a bonus for a SLAM within a sixteenth of a beat. It needs each
device's sound latency calibrated (a sync screen, as RAVEFORM has), which is why it is not in version 1.

---

## 6. Scoring, levels, Tracks

| For | Points |
|---|---|
| A burst of 1, 2, 3, 4, 5 rows | 100, 300, 600, 1000, 1500 (600 more for each row past 5), × the chain step, × the level |
| A SLAM / a soft drop | 2 / 1 for each row fallen |
| The Drop | 10 for each cell destroyed, × the level |
| An empty well after a burst | 2000 × the level |
| Drop Time | Everything above × 2 |

- **Rows** counts rows burst (not the Drop's four). **Level** is `1 + rows / 10`, rounded down.
- A **Track** is 40 rows: levels 1–4 are Track 1, 5–8 Track 2, and so on. After Track 10 (400 rows) the card SET
  COMPLETE shows for two bars and the **encore** begins: the Tracks again in order, levels 41 and up.
- A run may start on any Track the player has reached: Track `N` starts at level `4N − 3` with 0 points.
- Kept per start Track: best score. Kept overall: the furthest Track reached, the longest chain, the largest burst.

---

## 7. The set

Each Track takes one of RAVEFORM's palettes (`design/palettes.json`, by id), its own glass, its own vault and its own
song. The names are this game's.

| # | Track | Palette | BPM | Key | The song | The glass | The vault |
|---|---|---|---|---|---|---|---|
| 1 | OCULUS | `ultraviolet` | 100 | D minor | Deep house: a soft kick, a warm pad, glass plucks | Clear violet glass | The reference: a round oculus, one shaft |
| 2 | UNDERTOW | `reef` | 106 | F minor | Dub techno: off-beat chords, a deep sub | Sea glass, frosted (roughness 0.25) | The floor is water with a slow swell; caustics crawl on the wall |
| 3 | HALOGEN | `solar` | 112 | A minor | Electro: a square bass, crisp hats | Clear, amber cores, chrome rails | Strip lights down the hall, warm haze |
| 4 | BOREALIS | `aurora` | 118 | E minor | Arpeggios over long pads | Clear, strong dispersion | Curtains of light drift behind the well |
| 5 | KILN | `furnace` | 124 | G minor | Techno: a driving kick, a growling bass | Smoked glass, orange cores | Embers rise; seams glow in the floor |
| 6 | NOON | `zenith` | 128 | C lydian | Bright house: stabs, a rising lead | Ice: white, frosted | The shaft at full width, a pale hall |
| 7 | AFTERIMAGE | `afterglow` | 134 | B minor | Synthwave: a gated pad, a wide snare | Rose glass, chrome edges | A sun disc low in the hall behind |
| 8 | ARCADE | `arcadia` | 140 | D minor | Breakbeat with square-wave leads | Hard-edged clear glass (bevel 0.06) | A lit grid floor to the horizon |
| 9 | MIRROR ROOM | `mirrorball` | 146 | F# minor | Disco house: an octave bass, open hats | Mirror: chrome cells, white cores | A mirrorball's dots sweep the hall and the wall |
| 10 | LIGHTS OUT | `lastlight` | 150 | D minor | The set's themes together; the finale | Clear, gold cores | The oculus is a low sun; long shafts |

Chords, one a bar, four bars round (the Drop may turn them; section 11.4): 1 Dm9, B♭maj7, Fmaj7, C6 · 2 Fm7, Fm7,
D♭maj7, E♭ · 3 Am, F, C, G · 4 Em, C, G, D · 5 Gm, Gm, E♭, F · 6 C, D, Em, D · 7 Bm, G, D, A · 8 Dm, C, B♭, A ·
9 F♯m7, B7, Emaj7, C♯m7 · 10 Dm, B♭, F, C.

The remaining palettes (`mirage`, `toybox`) are spares for a Track the owner wants redone.

---

## 8. Look

The target is `concept/concept_gameplay.png`. One sentence: **RAVEFORM's light, given mass.** Its neon lines are now
inside thick glass, in a real room, seen through a real lens.

The concept frame is a 2.5D painting made with numpy (`concept/make_concept.py`), not a render. It fixes the
composition, the colours, the light levels and how much of the frame is dark. Its glass is a stand-in: the engine's
must be better than it (true reflections of the vault, what is behind bent through each cell, the core with parallax,
shadows, a sharper floor mirror). Where the painting and this section differ on shading, this section wins.

### 8.1 Principles

1. **Light has mass.** Every glow has a source that is a thing: a core inside glass, a strip in metal, a shaft in haze.
2. **Hot cores, coloured halos** (RAVEFORM's rule 2). A core is white-hot; its colour is in its bloom and in the glass
   around it. Brighter never means fatter.
3. **Nothing is one flat colour** (its rule 6). A shard runs from its hue at one end to the hue's partner at the other.
4. **Black is part of the picture.** In play at least a quarter of the frame is dark (brightest channel under 48 of
   255; the concept frame measures 0.27).
   The vault is seen by what the well lights.
5. **The falling shard wins the eye.** It is the only thing at full light; the stack rests.
6. **Everything breathes with the song**, a little all the time and a lot on the Drop.
7. **Danger has its own colour**, `#fd3f5c`, and nothing else ever wears it: the top line, last call.
8. **A real lens.** A shallow depth of field, soft shadows, reflections, haze, a little grain. No effect that a camera
   in that room could not have made, except the HUD.

### 8.2 The vault

Reference frame 1080 × 2400. The camera looks straight at the well, pitched 4° down, 30° of vertical view, placed so
the well's nine cells span 80% of the frame's width (a cell is 96 px; the well's floor is at y = 2060, its top at 332).

| Part | What it is |
|---|---|
| The well's frame | Two rails half a cell wide, a plinth 0.6 of a cell tall, a lintel carrying the oculus ring. Dark anodised metal (roughness 0.35) with inset light strips: the left rail's strip is the GAIN meter, the right rail's the Track's 40 rows |
| The back wall | 0.6 of a cell behind the cells: dark stone carrying RAVEFORM's lattice, one line a cell, at rest 0.30 in the palette's `grid`; it ripples and heats toward `gridHot` under impacts |
| The floor | A black mirror at the plinth's foot: reflects the well, blurred with distance; rings spread on it from impacts |
| The shaft | A cone of light from above the lintel to the floor, 5 cells wide at the top and 9 at the floor: the palette's `accent` half toward white at 0.25, with slow noise and 150 dust motes |
| The hall | Two rows of pillars receding, a far wall glowing `bg1` into `bg0`, forty small lights. Always out of focus |

The camera breathes: zoom × (1 + 0.005 × kick), a sway of ±0.4° over eight bars, a lean of 0.6° toward the falling
shard's column, shake of at most 6 reference px.

### 8.3 The glass

A cell is a cube with rounded edges (bevel 0.12 of a cell). Cells of one piece are fused: no bevel and no gap between
them. Inside each cell hangs its core, a box 0.56 of the cell across, seen through the glass with true parallax.

| State | Core light (HDR ×) | Glass |
|---|---|---|
| Falling | 4.6, white at the centre to the cell's colour at its faces | Clear, full reflections |
| Locked | 1.8 | The same glass; it rests |
| Just locked | 4.6 falling to 1.8 over 12 ticks, with a white rim flash | — |
| Lit row | 6.0 rising to 8.0 at the burst, white | Veins of white through the glass |
| Fragment's broken face | 3.0 along the break, for a second | Rough |
| Landing light | A 1.5 px line round the shard's footprint at 1.3, a faint curtain of light from the shard down to it at 0.10 | — |

Colour: a Track's palette gives three hues and their partners: of its five `enemyCandidates`, the three farthest
apart round the hue wheel among those that pass RAVEFORM's `selectionRule` (the danger hue and the golds avoided, as
there), so a well is never one colour family. Track 1: magenta `#db6ffb` to `#fc8bb4`, blue `#6589fc` to `#22b0e2`,
teal `#2bdcb3` to `#57e3fd`. Each shard dealt takes the next of the three in turn; its gradient runs along its longer
side from hue to partner. A fragment keeps its cells' colours.

Light between things: every core lights the glass, wall and floor near it in its own colour (TECH_SPEC 5.5, the light
grid). A burst lights the whole vault for a moment.

### 8.4 Readability

- The falling shard's mean luminance is at least twice a locked cell's (checked in greyscale, P1).
- The lattice's vertical lines sit on the column edges, so a column can be followed up from the landing light.
- A lit row cannot be mistaken for anything else: it is the only white thing, and it hums.
- Coming shards and the KEEP slot are drawn small in the same glass, unlit (core 1.8).
- The top line is a dashed danger line at 0.35, see-through (a tell, as in RAVEFORM), solid at 0.9 in danger.

### 8.5 HUD (portrait, reference px)

Stroke font ("RF Cut") for everything large, drawn after the tone map, never bloomed. Everything in the top bar sits
above y = 216, clear of the well's lintel.

| Element | Place | Style |
|---|---|---|
| KEEP slot | Top left, 152 × 112 at (48, 100) | A thin frame in `accent`; the kept shard inside; dim while locked |
| Score | Top centre, cap height 44, baseline at y = 122 | White running to `accent` at the baseline |
| Level, rows | Under the score, cap height 18 | `accent` |
| Track name and tempo | Under them, cap height 14 | `accent` |
| Phrase bar | Under the name, 420 wide | Four segments (Groove, Build, Drop, Break), the current one lit, a playhead; in Drop Time "×2" and the bars left |
| Coming shards | Top right under NEXT | The first at 36 px a cell, the other two at 19 px side by side beneath it |
| Pause | Top right corner, a 28 px ring with two bars | — |
| GAIN | The left rail's strip, filling upward, gold `#fdca38`; its top segment pulses on the beat in the Build | Part of the scene: it blooms |
| DROP button | Bottom centre, a ring of radius 92 at (540, 2236) | Idle: a dashed outline at 0.3. Armed: gold, pulsing on the beat, the word DROP at cap 30. Pressed: filled at 0.45, outline thicker |
| Callouts | Over the well, cap 40–64 | `×3 CHAIN`, `4 ROWS`, `EMPTY WELL`, `DROP TIME`: white to gold, 0.8 s, never over the falling shard |

In a wide window (the browser on a computer) the well keeps its height, the KEEP slot and score move to its left, the
coming shards and the phrase bar to its right; the hall fills the rest.

### 8.6 The lens

RAVEFORM's composite, with its numbers from `design/look.json`: six-scale bloom (strength 0.95, no threshold), the
hue-preserving tone map, the grade, the vignette (0.18; the Build tightens it to 0.40), dither. Added: depth of field
(the hall only), a grain of ± 1.5 code values, chromatic aberration on the snare (1.5 px) and on bursts.

Beat amounts (halved by REDUCE FLASHING, which also removes the Drop's burst of bloom):

| Driven | Amount |
|---|---|
| Exposure | × (1 + 0.08 × kick) |
| Bloom strength | × (1 + 0.10 × kick); the Drop + 60% falling over 400 ms |
| Every core | × (1 + 0.15 × kick) |
| The shaft | × (1 + 0.25 × bass) |
| The lattice | A ripple from the floor upward on each kick; ± 6% shimmer on hats |

---

## 9. Juice

What each event shows, plays and (on a phone) taps. Sounds are section 11's; haptics use GLOWTIDE's three strengths.

| Event | Picture | Sound | Haptic |
|---|---|---|---|
| Move | The shard slides in 3 frames; its light crosses the wall | A soft tick, panned by column | — |
| Turn | It turns in 4 frames with a slight overshoot | A glass pluck on the chord's next note | — |
| Lock | Rim flash, the lattice dents 7 px under it, 4 sparks at each foot, a ring on the floor if it reached row 0 | A glass knock pitched to the chord's root, lower the lower it lands | Light |
| SLAM | A streak of light down its path for 6 frames, the camera drops 3 px, a harder dent, 10 sparks | The knock an octave down with a thud | Medium |
| Row lit | The row's cores go white in 4 frames, veins spread, the rails' strips flash | A rising hum to the beat, a tone higher for each lit row | — |
| Burst, 1 row | Each cell breaks into shards that fly and tumble for 0.6 s, a white flash across the row, 14–20 sparks a cell in the cells' colours, a shock ring along the row, a pool of the row's colour on wall and floor, a lattice impulse of 140 | A shatter and the chord as a stab, on the beat | Medium |
| Burst, 2 / 3 rows | The same, larger: impulse 220 / 300, shake 1.5 / 3 px | A fuller shatter, the chord an inversion higher | Medium |
| Burst, 4 rows or more | Plus: a distortion ring, the shaft flares to double for 200 ms, chromatic aberration, shake 5 px, the callout | The biggest shatter, a crash, the chord with its octave | Heavy |
| Fragments fall | Each drops with gravity and lands with a small bounce (8% of a cell, once) and 2 sparks | A small glass clink each, at most six a step, pitched upward | — |
| Chain step `k` | As a burst, with the callout `×k CHAIN` and the camera a little closer each step (1% a step, back over a bar) | The stab steps up the chord: third, fifth, octave | As the burst |
| GAIN rises | The rail's strip climbs with a spark at its top | A soft click, higher as it fills | — |
| The Build starts | The vignette tightens, the lattice warms, the strip's top pulses | The song's Build: a riser, a snare roll | — |
| Armed | The DROP button turns gold and pulses; the rails glow gold | A held shimmering note | Light |
| The Drop | The bottom four rows burst at once upward and outward (the 4-row recipe doubled), every lattice line whips, the shaft floods the well for a bar, bloom + 60%, confetti of sparks from above over two bars, `DROP TIME` | A beat of near silence before it (the press cuts the kick), then the impact and the song's Drop | Heavy, then a pulse a beat for a bar |
| Drop Time ends | The light settles over a bar | The Break: drums out, pad and plucks | — |
| Level up | The right rail's strip steps; the fall is visibly faster | A two-note rise | — |
| Track change | The row count's 40th row bursts in the new palette's colours; over two bars the palette, glass and vault cross-fade and a name card (`TRACK 2  UNDERTOW  106 BPM`) rises through the shaft | The new song comes in on the bar line under a filter sweep | Light |
| Danger | The top line goes solid; the hall dims 30%; the top rows' lattice tints toward danger | The song loses its highs (a low-pass), a heartbeat kick | — |
| Last call | The frame's edge pulses in danger on each beat | The heartbeat doubles | Light, each bar |
| The top (run over) | Every core goes out from the top down over a bar, the shaft narrows to nothing, the glass stays, dark and reflecting | The song winds down like a tape stopping, into reverb | Heavy |
| Empty well | A white ring from the floor to the oculus, the callout | A wide major chord | Medium |
| New best | The score turns gold at the moment it passes | A bright four-note figure | — |

Budgets: debris pieces 1,200 alive, sparks 2,000, shock rings 6, pools 12; a newer one replaces the oldest.

---

## 10. Screens

Flow: (first launch: NOTICE) → TITLE → play → PAUSE or RESULTS → play or TITLE. Every screen is drawn over the vault.

| Screen | Holds |
|---|---|
| NOTICE | Once: a photosensitivity notice (flashing lights, the REDUCE FLASHING setting), one button |
| TITLE | The vault with the bot playing Track 1 quietly (after P5); LIGHTWELL in the stroke font, lit by the shaft; PLAY; the Track strip (the Tracks reached, the one to start on); SETTINGS; the best score; bottom right the version and build; the gold `UPDATE: BUILD n` pill when GitHub has a newer build (RAVEFORM's, PLAN 2) |
| Play | Section 8.5's HUD. A new player's first shards show three hints, one at a time, each gone after it is done once: DRAG, TAP TO TURN, FLICK DOWN |
| PAUSE | RESUME (a count-in of one bar on the beat), RESTART, SETTINGS, QUIT RUN. The song drops to its pad |
| RESULTS | Score (and NEW BEST), rows, Track reached, longest chain, largest burst, Drops fired, time; RETRY, HOME |
| SETTINGS | SOUND (music, effects, SYNC ± 150 ms), CONTROLS (GESTURES or BUTTONS, drag sensitivity, haptics), LOOK (EFFECTS: AUTO, LOW, MEDIUM, HIGH; REDUCE FLASHING), CREDITS |

Every control has a pressed state (filled at 0.45 in its colour, outline thicker, label brighter: RAVEFORM's rule) and
is at least 48 dp. Back (Android) and Esc: play → PAUSE → resume; a screen → the one before; TITLE → leave the app.

---

## 11. Sound and music

### 11.1 The signature

Glass. Knocks, clinks, plucks and shatters are one family of synthesized sounds: a few inharmonic partials that ring
and die (ratios near 1, 2.76, 5.40, 8.93 with decays of 0.6 s down to 0.08 s) under a short noise burst. Everything the
player does is pitched to the chord of the bar, so play is never out of key.

### 11.2 The band

Nine layers, sequenced on a sixteenth-note grid on the audio thread (TECH_SPEC 7.3): kick, snare or clap, hats,
percussion, bass, pad, arpeggio, lead, effects (risers, crashes). The pad and bass duck under the kick. Pad, plucks,
snare and every glass sound send to the reverb (RAVEFORM's).

### 11.3 The song follows the play

| Section | When | Layers |
|---|---|---|
| Groove | GAIN under 11 | Kick, hats, bass, pad; the arpeggio joins above height 6; percussion above level 2 of the Track |
| Build | GAIN 11 to armed | The kick thins to beats 1 and 3, a snare roll doubles every two bars, a riser, the pad's filter opens, no bass in the last bar |
| Drop | Drop Time, 8 bars | Everything: the full kick, the bass an octave fuller, the lead, open hats, a crash on bar 1 and 5 |
| Break | 4 bars after | Pad and arpeggio only, long reverb; the kick returns in the last bar |

Height adds tension inside any section: in danger the master's low-pass falls to 1.8 kHz and a heartbeat kick plays;
at the top the tape stops. PAUSE keeps the pad alone.

### 11.4 A song sheet

Each Track's song is a small table in `design/songs/trackNN.h` (TECH_SPEC 7.3 has the struct): tempo, key, the four
chords, a patch for each layer, and for each section a 16-step pattern a layer (`x` a hit, `X` an accent, `.` a rest;
notes as chord degrees 1 3 5 7 and octave marks). Track 1, OCULUS, as the worked example; the other nine follow
section 7's line each and are written in P4 and P5:

```
tempo 100   key D minor   chords Dm9 | Bbmaj7 | Fmaj7 | C6      swing 54%
kick   groove  X...x...x...x...      drop  X...x...x...x..x     build  X.......x.......
clap   groove  ....x.......x...      drop  ....X.......X...
hats   groove  ..x...x...x...x.      drop  x.x.x.x.x.x.x.xx     (open hat on the off-beats in the drop)
bass   groove  1.....1...1.....      drop  1..1..1.1..1..1.     (root; the drop adds the octave on accents)
pad    every section: the chord held a bar, voiced 1 3 5 7 9, attack 0.4 s, filter opening with GAIN
arp    groove  1.3.5.7.5.3.5.7.      break 1...5...3...7...     (glass pluck, an octave up, into the delay)
lead   drop    5...7.5.3...1...      (a sine-and-saw voice with portamento; rests on bars 4 and 8)
```

Loudness targets: the music bed −18 LUFS, effects peaking 6 dB over it, the master limited at −1 dBFS.

### 11.5 Three takes

The executor cannot hear. Track 1 is rendered offline in three takes that differ in patches and drum weight (warm,
bright, hard); the owner picks one at P4's checkpoint and the other Tracks are written in that taste.

---

## 12. Tweakables (`--set name=value`)

`wellW 9`, `wellH 18`, `minFuse 12`, `burstGrid beat|half|off` (off: a row bursts 12 ticks after it is lit),
`chainGrid half|beat`, `fragmentRule piece|joined|slide` (`joined`: everything touching falls as one; `slide`: rows
above slide down as a slab, the genre's habit), `gainSize 16`, `gainBuildAt 11`, `dropRows 4`, `dropBars 8`,
`breakBars 4`, `rowsPerLevel 10`, `rowsPerTrack 40`, `fallBase 48`, `fallFactor 0.90`, `lockDelay 30`, `lockResets
12`, `dasDelay 10`, `dasRepeat 2`, `dragCell 0.9`, `flickCells 3`, `flickMs 120`, `restCore 1.8`, `audioLatencyMs`,
and every amount in sections 8.6 and 9.

---

## 13. The bot

Tests, benchmarks, pictures and the title's attract run need a player. For each shard the bot tries every position and
column (a straight drop only), scores the well that would result and plays the best with a person's hands (one input
every 3 ticks): `−8 × holes − 1 × summed column heights − 2 × bumpiness + 10 × rows filled`, where a hole is an empty
cell under a taken one. It fires the Drop when armed and the height is 10 or more.

Policies: `play` (as above), `sloppy` (one of the five best at random: it tops out, for the end-of-run tests), `fast`
(one input a tick, for benchmarks at high levels).
