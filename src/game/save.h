#pragma once
// The save (TECH_SPEC 9): save.txt in the preferences path, key=value lines, written atomically (tmp + rename). A missing
// or damaged file means defaults and never stops the game.

#include "core/types.h"

namespace lw {

struct SaveData {
    int version = 1;
    int furthestTrack = 1;      // the furthest Track reached (1..10): the Track strip offers 1..this
    int startTrack = 1;         // the Track PLAY starts on
    i64 best[10] = {};          // best score by start Track
    int longestChain = 0, largestBurst = 0;
    bool sound = true, haptics = true, reduceFlashing = false;
    int musicPct = 100;         // SOUND, MUSIC: the music's volume, percent (0 off; the owner, 2026-11-26: full by default,
                                // where full is the old scale's 20%: game.cpp kMusicFull)
    bool buttons = false;       // CONTROLS: false gestures, true on-screen buttons
    int dragPct = 100;          // drag sensitivity, percent
    int syncMs = 0;             // SOUND, SYNC (-150..150)
    int tier = -1;              // LOOK, EFFECTS: -1 auto, 0 low, 1 medium, 2 high
    int probedTier = -1;        // what the first launch's probe chose
    bool noticeSeen = false;
    bool refresh60 = false;     // the one-way 60 Hz fallback
    u32 hints = 0;              // bit per hint shown
};

bool loadSave(const char* path, SaveData& out);  // false (and defaults) if missing or damaged
bool writeSave(const char* path, const SaveData& s);

}  // namespace lw
