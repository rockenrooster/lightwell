#pragma once
// The rules (GAME_DESIGN 2 to 6, TECH_SPEC 3): no SDL, no GL, no audio, no floating point, no allocation, no clock. One
// World, stepped once a tick (60 a second); the song's beat is a phase the World carries, so bursts land on beats.

#include "core/rng.h"
#include "core/types.h"

namespace lw::sim {

constexpr int kW = 9, kH = 18, kRows = kH + 4;  // 4 hidden rows above the well
constexpr int kTicksPerSecond = 60, kSamplesPerTick = 800;  // 48 kHz
constexpr int kShapes = 13, kTracks = 10, kMaxEvents = 64, kMaxBurstCells = kRows * kW;

enum Shape : u8 { Rod, Elbow, Beam, Slab, Tee, HookL, HookR, StepL, StepR, FlagL, FlagR, Cup, Cross };
const char* shapeName(int s);

struct ShapeDef {
    u8 box, count;
    i8 x[4][5], y[4][5];  // the cells of each turn, in the box (x right, y up); cell k is the same glass in every turn
    u8 grad[5];           // where cell k sits along the shard's longer side, 0..255 (its colour)
};
const ShapeDef& shapeDef(int s);

enum Section : u8 { Groove, Build, DropTime, Break };

// The rules' numbers as integers, from the tuning when a run starts (GAME_DESIGN 12).
struct Rules {
    int minFuse = 12, burstGrid = 0, chainGrid = 1, fragmentRule = 0, gainSize = 16, gainBuildAt = 11, dropRows = 4, dropBars = 8,
        breakBars = 4, rowsPerLevel = 10, rowsPerTrack = 40, lockDelay = 30, lockResets = 12, dasDelay = 10, dasRepeat = 2,
        arriveDelay = 6, afterBurst = 12;
    u16 fall[64] = {};  // ticks a row by level (capped at 63)
};
Rules rulesFromTuning();
int trackBpm(int track);  // 1..10

enum Press : u8 { kPressCW = 1, kPressCCW = 2, kPressSlam = 4, kPressKeep = 8, kPressDrop = 16 };

struct Input {
    bool left = false, right = false, soft = false;  // held
    u8 presses = 0;                                    // Press bits this tick
    i8 dragCols = 0;                                   // columns a touch drag asks for this tick
};

struct Cell {
    u16 piece = 0;  // 0 empty
    u8 hue = 0;     // 0..2
    u8 grad = 0;    // along the shard, 0..255
};

enum EvType : u8 {
    EvArrived, EvMoved, EvTurned, EvBlocked, EvLocked, EvLit, EvBurst, EvFell, EvGain, EvArmed, EvDropQueued, EvDropFired,
    EvSection, EvLevelUp, EvTrack, EvDanger, EvEmpty, EvKeep, EvOver, EvSetComplete
};

struct Event {
    u8 type = 0;
    u8 a = 0, b = 0, c = 0;  // by type (Locked: slam, rows fallen; Burst: rows, chain step; Fell: rows; Section: section; ...)
    i32 v = 0;               // score points, piece id, track, level ...
    i32 atTick = 0;          // when it lands (a scheduled burst, chain, Drop, section, Track): the tick ...
    i32 atSub = 0;           // ... and the sample inside it (0..799) where the beat falls
    u32 mask = 0;            // rows (bit r = row r)
    i32 first = 0, count = 0;  // Burst / DropFired: its cells in burstCells
};

struct BurstCell {
    i8 x, y;
    u8 hue, grad;
    u16 piece;
};

enum class Phase : u8 { Falling, Waiting, Over };

class World {
public:
    void init(u64 seed, int startTrack, const Rules& rules);
    void step(const Input& in);
    u64 hash() const;

    // The state the view and the bot read.
    Rules R;
    Cell grid[kRows][kW];
    Phase phase = Phase::Waiting;
    bool hasActive = false;
    u8 shape = 0, rot = 0, hue = 0;
    i8 ax = 0, ay = 0;  // the active shard's box, bottom-left corner
    i8 landY = 0;       // where it would land (the landing light)
    u8 next[3] = {};
    bool hasKeep = false, keepLocked = false;
    u8 keepShape = 0, keepHue = 0;
    i32 tick = 0;
    u32 beatPhase = 0, beatInc = 0;
    i32 beats = 0;            // beats since the run began
    u32 litMask = 0;
    i32 burstAt = -1, arriveAt = -1, dropAt = -1, trackAt = -1;
    u8 chainStep = 0;
    u8 gain = 0;
    bool armed = false, dropQueued = false;
    Section section = Groove;
    i32 sectionBeats = 0;     // beats left in the Drop or the Break
    i64 score = 0;
    i32 rows = 0, startRows = 0, level = 1, track = 1, startTrack = 1;
    i32 longestChain = 0, largestBurst = 0, drops = 0, shardsDealt = 0;
    u8 danger = 0;            // 0, 1 danger (height 14+), 2 last call (16+)
    bool setComplete = false;
    Event events[kMaxEvents];
    int eventCount = 0;
    BurstCell burstCells[kMaxBurstCells * 2];
    int burstCellCount = 0;

    // Helpers for the view and the bot.
    bool fits(int s, int r, int x, int y) const;
    int dropY(int s, int r, int x, int y) const;  // the lowest y the shard reaches from (x, y)
    int height() const;                           // the highest taken row, counted from 1 (0 empty)
    bool cellTaken(int x, int y) const { return x < 0 || x >= kW || y < 0 || (y < kRows && grid[y][x].piece != 0); }
    i32 ticksToNext(int grid, int minTicks, i32* sub = nullptr) const;  // grid 0 the beat, 1 the half beat

private:
    void emit(const Event& e);
    void deal();
    bool arrive(int s, int hue);
    bool tryMove(int dx, int dy);
    bool tryTurn(int dir);
    void lock(bool slam, int rowsFallen);
    u32 fullRows() const;
    void scheduleBurst(bool chain);
    void burst();
    void settle();
    void afterSettle(bool fromDrop);
    void fireDrop();
    void addScore(i64 pts);
    void updateDanger();
    void advanceBeat();
    void startSection(Section s);
    int fallInterval() const;

    Rng rng_;
    u8 bag_[32] = {};
    int bagN_ = 0, bagPos_ = 0;
    u16 nextPiece_ = 1;
    i32 fall_ = 0, rest_ = 0;
    u8 resets_ = 0;
    i8 lowest_ = 0;
    bool kickedUp_ = false;
    i8 dasDir_ = 0;
    i32 dasTimer_ = 0;
    int roster_ = -1;
};

}  // namespace lw::sim
