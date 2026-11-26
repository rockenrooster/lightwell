// The rules' tests (TECH_SPEC 8.2, P2 task 2): shapes and turns, shifts, the bag, the lock delay, bursts on the beat at three
// tempos, break and fall on hand-made wells, chains, GAIN, the Drop with a shard in flight, the top, scoring, determinism,
// no allocation in a step.
#include <cstdio>
#include <cstring>

#include "core/tuning.h"
#include "sim/bot.h"
#include "sim/world.h"
#include "tools/tests_sim.h"

using namespace lw;
using namespace lw::sim;

namespace {

World g_w;  // big (the event log): not on the stack

// A world with its first shard in the well, the well then replaced by `rows` (top row first, '.' empty, a letter a piece).
void setWell(World& w, const char* const* rows, int n) {
    std::memset(w.grid, 0, sizeof w.grid);
    for (int i = 0; i < n; ++i) {
        const int y = n - 1 - i;
        for (int x = 0; x < kW && rows[i][x]; ++x)
            if (rows[i][x] != '.') w.grid[y][x] = Cell{u16(rows[i][x] - 'a' + 1), 0, 0};
    }
}

void startWorld(World& w, int track = 1) {
    w.init(1, track, rulesFromTuning());
    for (int t = 0; t < 10 && !w.hasActive; ++t) w.step(Input{});
}

// Puts the active shard at (x, y) turned r, then slams it.
void slamAt(World& w, int shape, int r, int x, int y) {
    w.shape = u8(shape);
    w.rot = u8(r);
    w.ax = i8(x);
    w.ay = i8(y);
    w.hasActive = true;
    w.landY = i8(w.dropY(shape, r, x, y));
    Input in;
    in.presses = kPressSlam;
    w.step(in);
}

// Steps until a burst happens (or `limit` ticks); returns how many bursts the run saw and the last one's chain step.
int runBursts(World& w, int limit, int* lastStep = nullptr) {
    int n = 0;
    for (int t = 0; t < limit; ++t) {
        w.step(Input{});
        for (int e = 0; e < w.eventCount; ++e)
            if (w.events[e].type == EvBurst) {
                ++n;
                if (lastStep) *lastStep = w.events[e].b;
            }
        if (w.hasActive && !w.litMask) break;
    }
    return n;
}

bool taken(const World& w, int x, int y) { return w.grid[y][x].piece != 0; }

}  // namespace

void testShapes() {
    for (int s = 0; s < kShapes; ++s) {
        const ShapeDef& d = shapeDef(s);
        LW_CHECK(d.count >= 3 && d.count <= 5);
        for (int r = 0; r < 4; ++r)
            for (int k = 0; k < d.count; ++k) LW_CHECK(d.x[r][k] >= 0 && d.x[r][k] < d.box && d.y[r][k] >= 0 && d.y[r][k] < d.box);
        // Four turns come back to the start; the four-cell and five-cell counts are GAME_DESIGN 3.1's.
        for (int k = 0; k < d.count; ++k) {
            int x = d.x[0][k], y = d.y[0][k];
            for (int t = 0; t < 4; ++t) {
                const int nx = y, ny = d.box - 1 - x;
                x = nx;
                y = ny;
            }
            LW_CHECK(x == d.x[0][k] && y == d.y[0][k]);
        }
    }
    LW_CHECK(shapeDef(Rod).count == 3 && shapeDef(Elbow).count == 3 && shapeDef(Beam).count == 4 && shapeDef(Cross).count == 5);
    LW_CHECK(shapeDef(Slab).box == 2 && shapeDef(Beam).box == 4 && shapeDef(Tee).box == 3);
}

void testArrivalAndBag() {
    World& w = g_w;
    startWorld(w);
    LW_CHECK(w.hasActive);
    LW_CHECK(w.shape != StepL && w.shape != StepR && w.shape != Cross);  // the run's first shard
    // Its lowest cells in row 18, its box centred.
    const ShapeDef& d = shapeDef(w.shape);
    int lowest = 99;
    for (int k = 0; k < d.count; ++k) lowest = minv(lowest, w.ay + d.y[w.rot][k]);
    LW_CHECK(lowest == kH);
    LW_CHECK(w.ax == (kW - d.box) / 2);
    // Roster A (Tracks 1-2): ROD and ELBOW twice a bag, the seven four-cell shards once, nothing of five cells.
    int counts[kShapes] = {};
    World& v = w;
    v.init(3, 1, rulesFromTuning());
    for (int i = 0; i < 11 * 4; ++i) {
        ++counts[v.next[0]];
        v.next[0] = v.next[1];
        v.next[1] = v.next[2];
        // deal() is private: draw through arrivals instead.
        Input in;
        in.presses = kPressSlam;
        for (int t = 0; t < 30 && !v.hasActive; ++t) v.step(Input{});
        if (v.phase == Phase::Over) break;
        v.step(in);
    }
    for (int s = 0; s < kShapes; ++s) {
        if (s >= FlagL) LW_CHECK(counts[s] == 0);
    }
}

void testTurnShift() {
    World& w = g_w;
    startWorld(w);
    std::memset(w.grid, 0, sizeof w.grid);
    // A TEE against the left wall pointing right: turned clockwise it points down and needs the shift (+1, 0).
    w.shape = Tee;
    w.rot = 1;
    w.ax = -1;
    w.ay = 5;
    LW_CHECK(w.fits(Tee, 1, -1, 5));
    LW_CHECK(!w.fits(Tee, 2, -1, 5));
    Input in;
    in.presses = kPressCW;
    w.step(in);
    LW_CHECK(w.rot == 2 && w.ax == 0);
    // The BEAM against the right wall turned flat: the two-column shift.
    w.shape = Beam;
    w.rot = 1;
    w.ax = 6;
    w.ay = 5;
    LW_CHECK(w.fits(Beam, 1, 6, 5));
    in.presses = kPressCCW;
    w.step(in);
    LW_CHECK(w.rot == 0 && w.fits(Beam, 0, w.ax, w.ay));
}

void testLockDelay() {
    World& w = g_w;
    startWorld(w);
    std::memset(w.grid, 0, sizeof w.grid);
    w.shape = Slab;
    w.rot = 0;
    w.ax = 3;
    w.ay = 0;  // resting on the floor
    int locked = -1;
    for (int t = 1; t <= 40 && locked < 0; ++t) {
        w.step(Input{});
        for (int e = 0; e < w.eventCount; ++e)
            if (w.events[e].type == EvLocked) locked = t;
    }
    LW_CHECK(locked == w.R.lockDelay);
    // Moves restart the delay, 12 times at most.
    startWorld(w);
    std::memset(w.grid, 0, sizeof w.grid);
    w.shape = Slab;
    w.rot = 0;
    w.ax = 3;
    w.ay = 0;
    int ticks = 0;
    bool lockedEarly = false;
    for (int k = 0; k < 20 && w.hasActive; ++k) {
        for (int t = 0; t < 20 && w.hasActive; ++t, ++ticks) w.step(Input{});
        Input in;
        in.dragCols = (k & 1) ? -1 : 1;
        if (w.hasActive) w.step(in), ++ticks;
        lockedEarly = lockedEarly || (!w.hasActive && k < 11);
    }
    LW_CHECK(!lockedEarly);
    LW_CHECK(ticks < 20 * 21 + 40);  // the resets ran out: it locked
}

void testBurstOnTheBeat() {
    // At 100, 128 and 150 BPM (Tracks 1, 6, 10) a lit row bursts in the tick that holds a beat, at least minFuse ticks on.
    const int tracks[3] = {1, 6, 10};
    for (int tr : tracks) {
        World& w = g_w;
        startWorld(w, tr);
        for (int warm = 0; warm < tr * 7; ++warm) w.step(Input{});  // a different phase each time
        std::memset(w.grid, 0, sizeof w.grid);
        const char* well[1] = {"aaaaaaaa."};
        setWell(w, well, 1);
        slamAt(w, Rod, 1, 7, 6);  // a vertical ROD fills column 8
        const i32 lockTick = w.tick;
        LW_CHECK(w.litMask == 1u);
        const i32 at = w.burstAt;
        LW_CHECK(at - lockTick >= w.R.minFuse);
        LW_CHECK(at - lockTick <= w.R.minFuse + 60 * 60 / trackBpm(tr) + 1);
        while (w.tick < at - 1) w.step(Input{});
        const u32 before = w.beatPhase;
        w.step(Input{});
        LW_CHECK(w.beatPhase < before);  // the beat wrapped in the burst's tick
        bool burst = false;
        for (int e = 0; e < w.eventCount; ++e) burst = burst || w.events[e].type == EvBurst;
        LW_CHECK(burst);
    }
}

void testBreakAndFall() {
    World& w = g_w;
    // A TEE above the burst row falls one row whole; the ROD's two cells above the row fall as one fragment.
    startWorld(w);
    const char* well[3] = {"....b....", "...bbb...", "aaaaaaaa."};
    setWell(w, well, 3);
    slamAt(w, Rod, 1, 7, 8);  // x 8, rows 0-2
    runBursts(w, 200);
    LW_CHECK(taken(w, 3, 0) && taken(w, 4, 0) && taken(w, 5, 0) && taken(w, 4, 1) && !taken(w, 4, 2));
    LW_CHECK(taken(w, 8, 0) && taken(w, 8, 1) && !taken(w, 8, 2));
    LW_CHECK(w.grid[0][8].piece == w.grid[1][8].piece);  // one fragment
    LW_CHECK(w.grid[0][3].piece == w.grid[1][4].piece);  // the TEE stays one piece
    LW_CHECK(!taken(w, 0, 0) && !taken(w, 7, 0));

    // A piece cut by the burst breaks in two: c, a bar through row 1, leaves a cell below and two above, which fall onto it
    // as their own piece; the ROD that filled row 1 likewise.
    startWorld(w);
    const char* well2[4] = {"c........", "c........", "caaaaaaa.", "c........"};
    setWell(w, well2, 4);
    slamAt(w, Rod, 1, 7, 8);  // x 8, rows 0-2
    runBursts(w, 200);
    LW_CHECK(taken(w, 0, 0) && taken(w, 0, 1) && taken(w, 0, 2) && !taken(w, 0, 3));
    LW_CHECK(w.grid[0][0].piece != w.grid[1][0].piece && w.grid[1][0].piece == w.grid[2][0].piece);
    LW_CHECK(taken(w, 8, 0) && taken(w, 8, 1) && !taken(w, 8, 2));
    LW_CHECK(w.grid[0][8].piece != w.grid[1][8].piece);
}

void testChain() {
    World& w = g_w;
    startWorld(w);
    // Row 0 has a gap at 8 (the ROD fills it); row 1 one at 7 and 8; a loose cell d over column 7 falls into row 0's
    // column 7 after the burst, completing row 0 again: a chain of two.
    const char* well[3] = {".......d.", "cccccee..", "aaaaaaaa."};
    setWell(w, well, 3);
    // After the first burst row 1 (c, e and the ROD's (8,1)) comes down to row 0 with its gap at 7; d fills it.
    slamAt(w, Rod, 1, 7, 8);
    int last = 0;
    const int n = runBursts(w, 400, &last);
    LW_CHECK(n == 2);
    LW_CHECK(last == 2);
    LW_CHECK(w.longestChain == 2);
    LW_CHECK(w.gain == 1 * 1 + 1 * 2);  // rows x step: 1 + 2
}

void testScoreAndGain() {
    World& w = g_w;
    startWorld(w);
    const char* well[1] = {"aaaaaaaa."};
    setWell(w, well, 1);
    const i64 before = w.score;
    slamAt(w, Rod, 1, 7, 8);
    runBursts(w, 200);
    // SLAM 2 a row fallen, one row 100 x step 1 x level 1, and the empty-well bonus is not due (the ROD's rest stands).
    LW_CHECK(w.score - before == 100 + 2 * 8);
    LW_CHECK(w.gain == 1);
    LW_CHECK(w.rows == 1);
}

void testDropAndTop() {
    World& w = g_w;
    startWorld(w);
    // Armed: the Drop destroys rows 0-3 on the next beat and sends a falling shard back to where it arrived.
    const char* well[6] = {"..a......", ".aaa.....", "bbbbbb.bb", "bbbbbbb.b", "bbbb.bbbb", "bbbbbbbb."};
    setWell(w, well, 6);
    w.gain = u8(w.R.gainSize);
    w.armed = true;
    w.shape = Slab;
    w.rot = 0;
    w.ax = 3;
    w.ay = 10;
    w.hasActive = true;
    Input in;
    in.presses = kPressDrop;
    w.step(in);
    LW_CHECK(w.dropQueued);
    bool fired = false;
    for (int t = 0; t < 120 && !fired; ++t) {
        w.step(Input{});
        for (int e = 0; e < w.eventCount; ++e) fired = fired || w.events[e].type == EvDropFired;
    }
    LW_CHECK(fired);
    LW_CHECK(w.gain == 0 && !w.armed && w.section == DropTime);
    LW_CHECK(w.ay >= kH - 2);  // back where it arrived
    // The TEE that stood on row 4 fell to the floor.
    LW_CHECK(taken(w, 2, 0) && taken(w, 2, 1));
    // The top: a shard that cannot arrive ends the run.
    startWorld(w);
    for (int y = 0; y < kRows; ++y)
        for (int x = 0; x < kW; ++x)
            if (x != 0) w.grid[y][x] = Cell{1, 0, 0};
    w.hasActive = false;
    w.arriveAt = w.tick + 1;
    w.phase = Phase::Waiting;
    for (int t = 0; t < 5; ++t) w.step(Input{});
    LW_CHECK(w.phase == Phase::Over);
}

void testDeterminismAndAllocation() {
    static World a, b;
    Bot ba, bb;
    a.init(9, 1, rulesFromTuning());
    b.init(9, 1, rulesFromTuning());
    ba.init(BotPolicy::Play, 9);
    bb.init(BotPolicy::Play, 9);
    const u64 allocs = allocationCount();
    bool same = true;
    for (int t = 0; t < 60 * 120; ++t) {
        a.step(ba.think(a));
        b.step(bb.think(b));
        same = same && a.hash() == b.hash();
    }
    LW_CHECK(same);
    LW_CHECK(allocationCount() == allocs);
    LW_CHECK(a.rows > 0);
}

void runSimTests() {
    testShapes();
    testArrivalAndBag();
    testTurnShift();
    testLockDelay();
    testBurstOnTheBeat();
    testBreakAndFall();
    testChain();
    testScoreAndGain();
    testDropAndTop();
    testDeterminismAndAllocation();
}
