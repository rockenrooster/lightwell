#pragma once
// Every tweakable number (GAME_DESIGN 12): `--set name=value` overrides one at start-up in the app and the headless tool.
// Values are floats here; the simulation takes the ones it needs as integers once, when a run starts (sim::Rules).

#define LW_TUNING(X)                                                                                                  \
    /* ---- rules (GAME_DESIGN 4.3, 5) ---- */                                                                       \
    X(wellW, 9.0f)                                                                                                    \
    X(wellH, 18.0f)                                                                                                   \
    X(minFuse, 12.0f)           /* ticks: the least a lit row waits */                                               \
    X(burstGrid, 0.0f)          /* 0 the beat, 1 the half beat, 2 off (minFuse after the lock) */                    \
    X(chainGrid, 1.0f)          /* 0 the beat, 1 the half beat */                                                    \
    X(fragmentRule, 0.0f)       /* 0 by piece, 1 everything joined falls as one, 2 rows slide as a slab */           \
    X(gainSize, 16.0f)                                                                                                \
    X(gainBuildAt, 11.0f)                                                                                             \
    X(dropRows, 4.0f)                                                                                                 \
    X(dropBars, 8.0f)                                                                                                 \
    X(breakBars, 4.0f)                                                                                                \
    X(rowsPerLevel, 10.0f)                                                                                            \
    X(rowsPerTrack, 40.0f)                                                                                            \
    X(fallBase, 48.0f)          /* ticks a row at level 1 */                                                         \
    X(fallFactor, 0.90f)        /* each level */                                                                     \
    X(lockDelay, 30.0f)                                                                                               \
    X(lockResets, 12.0f)                                                                                              \
    X(dasDelay, 10.0f)                                                                                                \
    X(dasRepeat, 2.0f)                                                                                                \
    X(arriveDelay, 6.0f)        /* ticks after a lock with no full row */                                            \
    X(afterBurst, 12.0f)        /* ticks after the last burst */                                                     \
    /* ---- touch (GAME_DESIGN 4.1) ---- */                                                                          \
    X(dragCell, 0.9f)           /* a column for this fraction of a cell's width */                                   \
    X(flickCells, 3.0f)                                                                                               \
    X(flickMs, 120.0f)                                                                                                \
    X(flickRef, 45.0f)          /* cells a second: a flick down this fast is the default SLAM; faster hits harder */ \
    X(tapMs, 200.0f)                                                                                                  \
    X(tapCells, 0.3f)                                                                                                 \
    X(softCells, 1.0f)          /* soft drop while the finger is this far below where it went down */                \
    /* ---- light and juice (GAME_DESIGN 8, 9) ---- */                                                               \
    X(restCore, 1.5f)                                                                                                 \
    X(fallCore, 4.6f)                                                                                                 \
    X(litCore, 6.0f)                                                                                                  \
    X(coreSize, 0.11f)          /* half of the core's cross-section */                                                           \
    X(shaftLevel, 0.25f)                                                                                              \
    X(floorReflect, 0.55f)                                                                                            \
    X(grain, 1.5f)                                                                                                    \
    X(debrisPerCell, 0.0f)      /* 0: the tier's (4, 7, 10) */                                                       \
    X(sparksPerCell, 16.0f)                                                                                           \
    X(shakeScale, 1.0f)                                                                                               \
    X(hallLevel, 1.0f)                                                                                                \
    X(latticeLevel, 1.0f)                                                                                             \
    /* ---- sound (GAME_DESIGN 11) ---- */                                                                           \
    X(audioLatencyMs, 0.0f)     /* SETTINGS, SOUND, SYNC adds to this */                                             \
    X(musicLevel, 0.5f)         /* the music and its reverb (the owner, 2026-11-26: half volume) */                  \
    X(effectsLevel, 1.0f)                                                                                             \
    X(debugReadout, 0.0f)

namespace lw {

struct Tuning {
#define LW_TUNING_FIELD(name, def) float name = def;
    LW_TUNING(LW_TUNING_FIELD)
#undef LW_TUNING_FIELD
};

extern Tuning tune;

// Sets one value by name; false if the name is unknown or the value is not a number.
bool setTuning(const char* name, const char* value);
// "name=value"
bool setTuningPair(const char* pair);

}  // namespace lw
