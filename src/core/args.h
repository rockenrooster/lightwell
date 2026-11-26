#pragma once
// Command-line arguments (TECH_SPEC 2). Desktop argv; on Android the `args` intent extra (debuggable builds only); in a
// browser the page's ?args= query.

#include "core/types.h"

namespace lw {

struct Args {
    char scenario[24] = "play";    // play | bench_idle | bench_burst | bench_play | sim_hash
    int track = 0;                 // 0: the saved start Track (1..10)
    i64 seed = -1;                 // -1: from the clock (play) or 1 (tests, benchmarks)
    char bot[12] = "";             // play | sloppy | fast
    char picture[40] = "";
    char screenshot[260] = "";
    int frames = 0;
    int strip = 0;
    int stripStep = 1;
    float seconds = 10.0f;
    float warmup = 2.0f;
    bool fixedStep = false;
    float speed = 1.0f;
    int resW = 540, resH = 1200;
    bool resGiven = false;
    float dpScale = 0.0f;          // 0: from the matrix or the display
    float safeTop = 32.0f, safeBottom = 16.0f;  // dp, desktop only
    bool silent = false;
    bool noAudio = false;
    bool offscreen = false;
    bool noHud = false;
    bool reduceFlashing = false;
    int rebuildGlAt = -1;
    bool flowTest = false;
    float fps = 0.0f;
    bool tone = false;
    bool lint = false;             // layout lint on this run's screens (exit 7 on failure)
    bool fresh = false;            // ignore the save file (pictures and tests)
    int tier = -1;                 // -1: the saved or probed tier; 0 Low, 1 Medium, 2 High
    float fastForward = 0.0f;      // seconds of play before the first frame (pictures)
    char script[160] = "";         // --script: scripted placements for pictures
    char mute[160] = "";           // --mute: analysis pictures (hall, shaft, wall, floor, cells, lines, debris, bloom, hud)
    int setCount = 0;
    char sets[24][64] = {};
};

// Returns false (and logs why) on a bad argument.
bool parseArgs(int argc, char** argv, Args& out);

}  // namespace lw
