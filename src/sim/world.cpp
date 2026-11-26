#include "sim/world.h"

#include <cstring>

#include "core/tuning.h"

namespace lw::sim {

namespace {

// GAME_DESIGN 3.1: each shard in the box it turns in, as it arrives, top row first.
struct ShapeSrc {
    const char* name;
    const char* rows[4];
};
const ShapeSrc kSrc[kShapes] = {
    {"ROD", {"...", "XXX", "..."}},           {"ELBOW", {"X.", "XX"}},
    {"BEAM", {"....", "XXXX", "....", "...."}}, {"SLAB", {"XX", "XX"}},
    {"TEE", {".X.", "XXX", "..."}},           {"HOOK-L", {"X..", "XXX", "..."}},
    {"HOOK-R", {"..X", "XXX", "..."}},        {"STEP-L", {".XX", "XX.", "..."}},
    {"STEP-R", {"XX.", ".XX", "..."}},        {"FLAG-L", {"XX.", "XX.", "X.."}},
    {"FLAG-R", {".XX", ".XX", "..X"}},        {"CUP", {"X.X", "XXX", "..."}},
    {"CROSS", {".X.", "XXX", ".X."}},
};

// GAME_DESIGN 3.4: copies of each shard in a roster's bag (ROD, ELBOW, the seven four-cell, FLAG-L, FLAG-R, CUP, CROSS).
const u8 kRoster[4][kShapes] = {
    {2, 2, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
    {1, 1, 2, 2, 2, 2, 2, 2, 2, 0, 0, 0, 0},
    {1, 1, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 0},
    {1, 1, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1},
};
int rosterOf(int track) { return track <= 2 ? 0 : track <= 4 ? 1 : track <= 7 ? 2 : 3; }

const int kBpm[kTracks] = {100, 106, 112, 118, 124, 128, 134, 140, 146, 150};

struct ShapeTable {
    ShapeDef d[kShapes];
    ShapeTable() {
        for (int s = 0; s < kShapes; ++s) {
            ShapeDef& sd = d[s];
            int n = 0;
            while (n < 4 && kSrc[s].rows[n]) ++n;
            sd.box = u8(n);
            sd.count = 0;
            for (int r = 0; r < n; ++r)
                for (int c = 0; c < n; ++c)
                    if (kSrc[s].rows[r][c] == 'X') {
                        sd.x[0][sd.count] = i8(c);
                        sd.y[0][sd.count] = i8(n - 1 - r);  // y up
                        ++sd.count;
                    }
            // Clockwise quarter turns about the box's centre: (x, y) -> (y, n - 1 - x). Cell k stays the same glass.
            for (int t = 1; t < 4; ++t)
                for (int k = 0; k < sd.count; ++k) {
                    sd.x[t][k] = sd.y[t - 1][k];
                    sd.y[t][k] = i8(n - 1 - sd.x[t - 1][k]);
                }
            // Its colour runs along its longer side (GAME_DESIGN 8.3).
            int x0 = 9, x1 = -1, y0 = 9, y1 = -1;
            for (int k = 0; k < sd.count; ++k) {
                x0 = minv(x0, int(sd.x[0][k])), x1 = maxv(x1, int(sd.x[0][k]));
                y0 = minv(y0, int(sd.y[0][k])), y1 = maxv(y1, int(sd.y[0][k]));
            }
            const bool alongX = x1 - x0 >= y1 - y0;
            const int span = maxv(1, alongX ? x1 - x0 : y1 - y0);
            for (int k = 0; k < sd.count; ++k) {
                const int p = alongX ? sd.x[0][k] - x0 : y1 - sd.y[0][k];
                sd.grad[k] = u8(255 * p / span);
            }
        }
    }
};
const ShapeTable& table() {
    static const ShapeTable t;
    return t;
}

u32 incFor(int bpm) { return u32(((u64(bpm) << 32) + 1800) / 3600); }  // a beat's share of 2^32 a tick (60 ticks a second)

}  // namespace

const char* shapeName(int s) { return s >= 0 && s < kShapes ? kSrc[s].name : "?"; }
const ShapeDef& shapeDef(int s) { return table().d[s]; }
int trackBpm(int track) { return kBpm[clampv(track, 1, kTracks) - 1]; }

Rules rulesFromTuning() {
    Rules r;
    auto I = [](float v) { return int(v + (v >= 0 ? 0.5f : -0.5f)); };
    r.minFuse = maxv(1, I(tune.minFuse));
    r.burstGrid = clampv(I(tune.burstGrid), 0, 2);
    r.chainGrid = clampv(I(tune.chainGrid), 0, 1);
    r.fragmentRule = clampv(I(tune.fragmentRule), 0, 2);
    r.gainSize = maxv(1, I(tune.gainSize));
    r.gainBuildAt = clampv(I(tune.gainBuildAt), 1, r.gainSize);
    r.dropRows = clampv(I(tune.dropRows), 1, kH);
    r.dropBars = maxv(1, I(tune.dropBars));
    r.breakBars = maxv(0, I(tune.breakBars));
    r.rowsPerLevel = maxv(1, I(tune.rowsPerLevel));
    r.rowsPerTrack = maxv(1, I(tune.rowsPerTrack));
    r.lockDelay = maxv(1, I(tune.lockDelay));
    r.lockResets = maxv(0, I(tune.lockResets));
    r.dasDelay = maxv(1, I(tune.dasDelay));
    r.dasRepeat = maxv(1, I(tune.dasRepeat));
    r.arriveDelay = maxv(0, I(tune.arriveDelay));
    r.afterBurst = maxv(0, I(tune.afterBurst));
    // GAME_DESIGN 4.3: max(1, round(base x factor^(level - 1))), in 16.16 fixed point so every platform agrees.
    const i64 factor = i64(tune.fallFactor * 65536.0f + 0.5f);
    i64 f = i64(tune.fallBase * 65536.0f + 0.5f);
    for (int L = 1; L < 64; ++L) {
        r.fall[L] = u16(maxv<i64>(1, (f + 32768) >> 16));
        f = f * factor >> 16;
    }
    r.fall[0] = r.fall[1];
    return r;
}

void World::emit(const Event& e) {
    if (eventCount < kMaxEvents) events[eventCount++] = e;
}

void World::init(u64 seed, int startTrack_, const Rules& rules) {
    std::memset(grid, 0, sizeof grid);
    R = rules;
    rng_.reseed(seed, 7);
    startTrack = track = clampv(startTrack_, 1, kTracks);
    startRows = rows = (startTrack - 1) * R.rowsPerTrack;
    level = 1 + rows / R.rowsPerLevel;
    beatInc = incFor(trackBpm(track));
    beatPhase = 0;
    beats = 0;
    tick = 0;
    score = 0;
    gain = 0;
    armed = dropQueued = false;
    section = Groove;
    sectionBeats = 0;
    litMask = 0;
    burstAt = dropAt = trackAt = -1;
    chainStep = 0;
    hasActive = hasKeep = keepLocked = false;
    longestChain = largestBurst = drops = shardsDealt = 0;
    danger = 0;
    setComplete = false;
    bagN_ = bagPos_ = 0;
    roster_ = -1;
    nextPiece_ = 1;
    dasDir_ = 0;
    dasTimer_ = 0;
    eventCount = 0;
    burstCellCount = 0;
    // The first three coming shards; the run's first is never a STEP or a CROSS (GAME_DESIGN 3.4).
    for (int i = 0; i < 3; ++i) deal();
    for (int guard = 0; guard < 32 && (next[0] == StepL || next[0] == StepR || next[0] == Cross); ++guard) {
        next[0] = next[1];
        next[1] = next[2];
        deal();
    }
    phase = Phase::Waiting;
    arriveAt = 1;
}

void World::deal() {
    // Shifts the queue and puts a fresh shard from the bag at its end.
    const int r = rosterOf(track);
    if (r != roster_ || bagPos_ >= bagN_) {
        roster_ = r;
        bagN_ = 0;
        for (int s = 0; s < kShapes; ++s)
            for (int k = 0; k < kRoster[r][s]; ++k) bag_[bagN_++] = u8(s);
        for (int i = bagN_ - 1; i > 0; --i) {
            const int j = int(rng_.next() % u32(i + 1));
            const u8 t = bag_[i];
            bag_[i] = bag_[j];
            bag_[j] = t;
        }
        bagPos_ = 0;
    }
    next[0] = next[1];
    next[1] = next[2];
    next[2] = bag_[bagPos_++];
}

bool World::fits(int s, int r, int x, int y) const {
    const ShapeDef& d = shapeDef(s);
    for (int k = 0; k < d.count; ++k) {
        const int cx = x + d.x[r][k], cy = y + d.y[r][k];
        if (cx < 0 || cx >= kW || cy < 0) return false;
        if (cy < kRows && grid[cy][cx].piece != 0) return false;
    }
    return true;
}

int World::dropY(int s, int r, int x, int y) const {
    while (fits(s, r, x, y - 1)) --y;
    return y;
}

int World::height() const {
    for (int y = kRows - 1; y >= 0; --y)
        for (int x = 0; x < kW; ++x)
            if (grid[y][x].piece) return y + 1;
    return 0;
}

bool World::arrive(int s, int h) {
    const ShapeDef& d = shapeDef(s);
    int lowest = 9;
    for (int k = 0; k < d.count; ++k) lowest = minv(lowest, int(d.y[0][k]));
    shape = u8(s);
    rot = 0;
    ax = i8((kW - d.box) / 2);
    ay = i8(kH - lowest);
    hue = u8(h);
    resets_ = u8(R.lockResets);
    rest_ = 0;
    fall_ = 0;
    kickedUp_ = false;
    lowest_ = ay;
    if (!fits(shape, rot, ax, ay)) {
        hasActive = false;
        phase = Phase::Over;
        Event e{EvOver};
        e.atTick = tick;
        emit(e);
        return false;
    }
    hasActive = true;
    phase = Phase::Falling;
    landY = i8(dropY(shape, rot, ax, ay));
    Event e{EvArrived};
    e.a = shape;
    e.b = hue;
    emit(e);
    return true;
}

bool World::tryMove(int dx, int dy) {
    if (!hasActive || !fits(shape, rot, ax + dx, ay + dy)) return false;
    ax = i8(ax + dx);
    ay = i8(ay + dy);
    if (dy == 0) {
        const bool resting = !fits(shape, rot, ax, ay - 1) || !fits(shape, rot, ax - dx, ay - 1);
        if (resting && resets_ > 0) {
            rest_ = 0;
            --resets_;
        }
        Event e{EvMoved};
        e.a = u8(dx > 0 ? 1 : 0);
        emit(e);
    }
    if (ay < lowest_) {
        lowest_ = ay;
        resets_ = u8(R.lockResets);
    }
    landY = i8(dropY(shape, rot, ax, ay));
    return true;
}

bool World::tryTurn(int dir) {
    if (!hasActive) return false;
    const int nr = (rot + (dir > 0 ? 1 : 3)) & 3;
    const bool resting = !fits(shape, rot, ax, ay - 1);
    // GAME_DESIGN 3.2: the shifts tried in order; the upward one only while resting and once a shard.
    static const int cw[6][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, 1}, {-2, 0}, {2, 0}};
    static const int ccw[6][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {2, 0}, {-2, 0}};
    const int(*k)[2] = dir > 0 ? cw : ccw;
    const int tries = shape == Beam ? 6 : 4;
    for (int i = 0; i < tries; ++i) {
        if (k[i][1] > 0 && (!resting || kickedUp_)) continue;
        if (!fits(shape, nr, ax + k[i][0], ay + k[i][1])) continue;
        if (k[i][1] > 0) kickedUp_ = true;
        rot = u8(nr);
        ax = i8(ax + k[i][0]);
        ay = i8(ay + k[i][1]);
        if (resting && resets_ > 0) {
            rest_ = 0;
            --resets_;
        }
        landY = i8(dropY(shape, rot, ax, ay));
        Event e{EvTurned};
        e.a = u8(dir > 0 ? 1 : 0);
        emit(e);
        return true;
    }
    Event e{EvBlocked};
    emit(e);
    return false;
}

int World::fallInterval() const { return R.fall[clampv(level, 0, 63)]; }

u32 World::fullRows() const {
    u32 m = 0;
    for (int y = 0; y < kRows; ++y) {
        bool full = true;
        for (int x = 0; x < kW && full; ++x) full = grid[y][x].piece != 0;
        if (full) m |= 1u << y;
    }
    return m;
}

void World::lock(bool slam, int rowsFallen) {
    const ShapeDef& d = shapeDef(shape);
    const u16 id = nextPiece_++;
    if (nextPiece_ == 0) nextPiece_ = 1;
    bool allAbove = true;
    for (int k = 0; k < d.count; ++k) {
        const int cx = ax + d.x[rot][k], cy = ay + d.y[rot][k];
        if (cy < kRows) grid[cy][cx] = {id, hue, d.grad[k]};
        if (cy < kH) allAbove = false;
    }
    hasActive = false;
    keepLocked = false;
    Event e{EvLocked};
    e.a = u8(slam ? 1 : 0);
    e.b = u8(rowsFallen);
    e.v = id;
    emit(e);
    litMask = fullRows();
    if (litMask) {
        chainStep = 1;
        scheduleBurst(false);
    } else if (allAbove) {
        phase = Phase::Over;
        Event o{EvOver};
        o.atTick = tick;
        emit(o);
        return;
    } else {
        arriveAt = tick + R.arriveDelay;
    }
    phase = Phase::Waiting;
    updateDanger();
}

i32 World::ticksToNext(int g, int minTicks, i32* sub) const {
    // Steps the phase forward to the first beat (or half beat) at least minTicks away; `sub` is the sample inside that tick
    // where it falls.
    u32 p = beatPhase;
    for (int k = 1; k < 60 * 8; ++k) {
        const u32 before = p;
        p += beatInc;
        const bool wrap = p < before;
        const bool half = (before < 0x80000000u) && (p >= 0x80000000u);
        const bool hit = g == 0 ? wrap : (wrap || half);
        if (k >= minTicks && hit) {
            if (sub) {
                const u64 target = wrap ? (u64(1) << 32) : u64(0x80000000u);
                *sub = i32(((target - before) * kSamplesPerTick) / beatInc);
            }
            return tick + k;
        }
    }
    return tick + minTicks;
}

void World::scheduleBurst(bool chain) {
    const int g = chain ? R.chainGrid : R.burstGrid;
    i32 sub = 0;
    burstAt = g >= 2 ? tick + R.minFuse : ticksToNext(g, R.minFuse, &sub);
    Event e{EvLit};
    e.mask = litMask;
    e.a = chainStep;
    e.atTick = burstAt;
    e.atSub = g >= 2 ? 0 : sub;
    emit(e);
}

void World::addScore(i64 pts) {
    if (section == DropTime) pts *= 2;
    score += pts;
}

void World::settle() {
    // GAME_DESIGN 5.3. Each group of cells joined side to side within one piece becomes a piece of its own (rule 1: every
    // touching cell, whatever its piece); then every piece falls, the lowest first, until nothing moves. Rule 2: the rows
    // above a burst row slide down as a slab (the genre's habit), done in burst().
    static u16 label[kRows][kW];
    std::memset(label, 0, sizeof label);
    static i8 qx[kRows * kW], qy[kRows * kW];
    u16 groups = 0;
    for (int y = 0; y < kRows; ++y)
        for (int x = 0; x < kW; ++x) {
            if (!grid[y][x].piece || label[y][x]) continue;
            const u16 g = ++groups;
            int head = 0, tail = 0;
            qx[tail] = i8(x), qy[tail] = i8(y), ++tail;
            label[y][x] = g;
            while (head < tail) {
                const int cx = qx[head], cy = qy[head];
                ++head;
                const int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (const auto& n : nb) {
                    const int nx = cx + n[0], ny = cy + n[1];
                    if (nx < 0 || nx >= kW || ny < 0 || ny >= kRows || label[ny][nx] || !grid[ny][nx].piece) continue;
                    if (R.fragmentRule == 0 && grid[ny][nx].piece != grid[cy][cx].piece) continue;
                    label[ny][nx] = g;
                    qx[tail] = i8(nx), qy[tail] = i8(ny), ++tail;
                }
            }
        }
    // New piece ids: a group keeps one id (its fragments are pieces of their own from now on).
    static u16 idOf[kRows * kW + 1];
    for (int g = 1; g <= groups; ++g) {
        idOf[g] = nextPiece_++;
        if (nextPiece_ == 0) nextPiece_ = 1;
    }
    for (int y = 0; y < kRows; ++y)
        for (int x = 0; x < kW; ++x)
            if (grid[y][x].piece) grid[y][x].piece = idOf[label[y][x]];
    // Each group's cells (scanned bottom row first, so a group's list is in rising y) and its lowest row.
    static u8 cellX[kRows * kW], cellY[kRows * kW];
    static u16 first[kRows * kW + 2], order[kRows * kW + 1];
    static u8 minY[kRows * kW + 1];
    static i8 fell[kRows * kW + 1];
    int count[kRows * kW + 1] = {};
    for (int y = 0; y < kRows; ++y)
        for (int x = 0; x < kW; ++x)
            if (label[y][x]) ++count[label[y][x]];
    first[1] = 0;
    for (int g = 1; g <= groups; ++g) first[g + 1] = u16(first[g] + count[g]);
    int fill[kRows * kW + 1] = {};
    for (int y = 0; y < kRows; ++y)
        for (int x = 0; x < kW; ++x) {
            const u16 g = label[y][x];
            if (!g) continue;
            const int i = first[g] + fill[g]++;
            cellX[i] = u8(x);
            cellY[i] = u8(y);
        }
    for (int g = 1; g <= groups; ++g) {
        minY[g] = cellY[first[g]];
        fell[g] = 0;
        // Insertion into `order` by lowest row (stable: ties keep the scan's order).
        int j = g - 1;
        while (j > 0 && minY[order[j - 1]] > minY[g]) {
            order[j] = order[j - 1];
            --j;
        }
        order[j] = u16(g);
    }
    // Fall: the lowest group first, each as far as it goes, the whole pass again until nothing moves.
    bool moved = true;
    for (int guard = 0; moved && guard < kRows * 2; ++guard) {
        moved = false;
        for (int oi = 0; oi < groups; ++oi) {
            const u16 g = order[oi];
            for (;;) {
                bool can = true;
                for (int i = first[g]; i < first[g + 1] && can; ++i) {
                    const int x = cellX[i], y = cellY[i];
                    can = y > 0 && (label[y - 1][x] == g || !grid[y - 1][x].piece);
                }
                if (!can) break;
                for (int i = first[g]; i < first[g + 1]; ++i) {  // rising y: the lower cells move first
                    const int x = cellX[i], y = cellY[i];
                    grid[y - 1][x] = grid[y][x];
                    label[y - 1][x] = g;
                    grid[y][x] = Cell{};
                    label[y][x] = 0;
                    --cellY[i];
                }
                ++fell[g];
                moved = true;
            }
        }
    }
    for (int g = 1; g <= groups; ++g) {
        if (!fell[g]) continue;
        Event e{EvFell};
        e.a = u8(fell[g]);
        e.v = idOf[g];
        emit(e);
    }
}

void World::burst() {
    const u32 mask = litMask;
    int n = 0;
    Event e{EvBurst};
    e.first = burstCellCount;
    for (int y = 0; y < kRows; ++y) {
        if (!(mask & (1u << y))) continue;
        ++n;
        for (int x = 0; x < kW; ++x) {
            const Cell c = grid[y][x];
            if (burstCellCount < kMaxBurstCells * 2) burstCells[burstCellCount++] = {i8(x), i8(y), c.hue, c.grad, c.piece};
            grid[y][x] = Cell{};
        }
    }
    e.count = burstCellCount - e.first;
    if (R.fragmentRule == 2) {
        // The genre's habit: rows above slide down as a slab.
        int w = 0;
        for (int y = 0; y < kRows; ++y) {
            if (mask & (1u << y)) continue;
            if (w != y)
                for (int x = 0; x < kW; ++x) grid[w][x] = grid[y][x];
            ++w;
        }
        for (; w < kRows; ++w)
            for (int x = 0; x < kW; ++x) grid[w][x] = Cell{};
    }
    // GAME_DESIGN 6: 100, 300, 600, 1000, 1500 (+600 a row past 5), x the chain step, x the level.
    static const int base[6] = {0, 100, 300, 600, 1000, 1500};
    const i64 pts = i64(n <= 5 ? base[n] : 1500 + 600 * (n - 5)) * chainStep * level;
    addScore(pts);
    e.mask = mask;
    e.a = u8(n);
    e.b = chainStep;
    e.v = i32(pts);
    e.atTick = tick;
    emit(e);
    largestBurst = maxv(largestBurst, n);
    longestChain = maxv(longestChain, int(chainStep));
    // Rows and levels and the Track.
    const int oldLevel = level, oldTrackIndex = rows / R.rowsPerTrack;
    rows += n;
    level = 1 + rows / R.rowsPerLevel;
    if (level != oldLevel) {
        Event l{EvLevelUp};
        l.v = level;
        emit(l);
    }
    if (rows / R.rowsPerTrack != oldTrackIndex && trackAt < 0) trackAt = ticksToNext(0, R.minFuse * 2);
    // GAIN (GAME_DESIGN 5.4): rows x step, one more for four or more; not while the Drop plays.
    if (section != DropTime && !armed) {
        const int before = gain;
        gain = u8(minv(R.gainSize, int(gain) + n * chainStep + (n >= 4 ? 1 : 0)));
        if (gain != before) {
            Event g{EvGain};
            g.a = gain;
            emit(g);
        }
        if (gain >= R.gainSize) {
            armed = true;
            Event a{EvArmed};
            emit(a);
        }
        if (section == Groove && gain >= R.gainBuildAt) startSection(Build);
    }
    litMask = 0;
    if (R.fragmentRule != 2) settle();
    if (hasActive) landY = i8(dropY(shape, rot, ax, ay));
    afterSettle(false);
}

void World::afterSettle(bool fromDrop) {
    (void)fromDrop;
    litMask = fullRows();
    if (litMask) {
        chainStep = u8(minv(255, chainStep + 1));
        scheduleBurst(true);
        return;
    }
    burstAt = -1;
    chainStep = 0;
    if (height() == 0) {
        addScore(2000 * i64(level));
        Event e{EvEmpty};
        e.v = 2000 * level;
        emit(e);
    }
    arriveAt = tick + R.afterBurst;
    updateDanger();
}

void World::fireDrop() {
    // GAME_DESIGN 5.5: rows 0 .. dropRows-1 are destroyed; a falling shard goes back to where it arrived; GAIN to 0; Drop Time.
    Event e{EvDropFired};
    e.first = burstCellCount;
    int cells = 0;
    for (int y = 0; y < R.dropRows; ++y)
        for (int x = 0; x < kW; ++x) {
            const Cell c = grid[y][x];
            if (!c.piece) continue;
            if (burstCellCount < kMaxBurstCells * 2) burstCells[burstCellCount++] = {i8(x), i8(y), c.hue, c.grad, c.piece};
            grid[y][x] = Cell{};
            ++cells;
        }
    e.count = burstCellCount - e.first;
    gain = 0;
    armed = false;
    dropQueued = false;
    dropAt = -1;
    ++drops;
    startSection(DropTime);
    const i64 pts = 10 * i64(cells) * level;
    addScore(pts);
    e.v = i32(pts);
    e.atTick = tick;
    emit(e);
    if (hasActive) {
        const ShapeDef& d = shapeDef(shape);
        int lowest = 9;
        for (int k = 0; k < d.count; ++k) lowest = minv(lowest, int(d.y[0][k]));
        rot = 0;
        ax = i8((kW - d.box) / 2);
        ay = i8(kH - lowest);
        if (!fits(shape, rot, ax, ay)) {
            hasActive = false;
            phase = Phase::Over;
            Event o{EvOver};
            emit(o);
            return;
        }
        landY = i8(dropY(shape, rot, ax, ay));
    }
    chainStep = 0;
    if (R.fragmentRule != 2) settle();
    else {
        int w = 0;
        for (int y = 0; y < kRows; ++y) {
            if (y < R.dropRows) continue;
            for (int x = 0; x < kW; ++x) grid[w][x] = grid[y][x];
            ++w;
        }
        for (; w < kRows; ++w)
            for (int x = 0; x < kW; ++x) grid[w][x] = Cell{};
    }
    if (hasActive) landY = i8(dropY(shape, rot, ax, ay));
    litMask = fullRows();
    if (litMask) {
        chainStep = 1;
        scheduleBurst(true);  // the shard waits above while the chain runs
    } else if (!hasActive) {
        arriveAt = tick + R.afterBurst;
    }
    updateDanger();
}

void World::startSection(Section s) {
    section = s;
    sectionBeats = s == DropTime ? R.dropBars * 4 : s == Break ? R.breakBars * 4 : 0;
    Event e{EvSection};
    e.a = u8(s);
    e.atTick = tick;
    emit(e);
}

void World::updateDanger() {
    const int h = height();
    const u8 d = h >= 16 ? 2 : h >= 14 ? 1 : 0;
    if (d != danger) {
        danger = d;
        Event e{EvDanger};
        e.a = d;
        emit(e);
    }
}

void World::advanceBeat() {
    const u32 before = beatPhase;
    beatPhase += beatInc;
    if (beatPhase < before) {
        ++beats;
        if (sectionBeats > 0 && --sectionBeats == 0) {
            if (section == DropTime) startSection(R.breakBars > 0 ? Break : Groove);
            else if (section == Break) startSection(gain >= R.gainBuildAt ? Build : Groove);
        }
    }
}

void World::step(const Input& in) {
    eventCount = 0;
    burstCellCount = 0;
    ++tick;
    advanceBeat();
    if (phase == Phase::Over) return;

    // Input (GAME_DESIGN 4): KEEP, turns, moves with the key repeat, the touch drag, the Drop, soft drop, SLAM.
    if ((in.presses & kPressDrop) && armed && !dropQueued) {
        dropQueued = true;
        i32 sub = 0;
        dropAt = ticksToNext(0, R.minFuse, &sub);
        Event e{EvDropQueued};
        e.atTick = dropAt;
        e.atSub = sub;
        emit(e);
    }
    if (hasActive && (in.presses & kPressKeep) && !keepLocked) {
        const u8 cur = shape;
        keepLocked = true;
        const u8 curHue = hue;
        Event e{EvKeep};
        e.a = cur;
        emit(e);
        if (hasKeep) {
            const u8 k = keepShape, kh = keepHue;
            keepShape = cur;
            keepHue = curHue;
            arrive(k, kh);
        } else {
            hasKeep = true;
            keepShape = cur;
            keepHue = curHue;
            const u8 s = next[0];
            deal();
            arrive(s, shardsDealt++ % 3);
        }
        keepLocked = true;
    }
    if (hasActive) {
        if (in.presses & kPressCW) tryTurn(1);
        if (in.presses & kPressCCW) tryTurn(-1);
        const int dir = in.left == in.right ? 0 : (in.right ? 1 : -1);
        if (dir != dasDir_) {
            dasDir_ = i8(dir);
            dasTimer_ = 0;
            if (dir) tryMove(dir, 0);
        } else if (dir) {
            ++dasTimer_;
            if (dasTimer_ >= R.dasDelay && (dasTimer_ - R.dasDelay) % R.dasRepeat == 0) tryMove(dir, 0);
        }
        for (int k = 0; k < (in.dragCols > 0 ? in.dragCols : -in.dragCols); ++k)
            if (!tryMove(in.dragCols > 0 ? 1 : -1, 0)) break;
        if ((in.presses & kPressSlam) && !litMask) {
            const int fallen = ay - landY;
            ay = landY;
            addScore(2 * i64(fallen));
            lock(true, fallen);
        }
    }

    // Gravity and the lock (GAME_DESIGN 4.3).
    if (hasActive && !litMask) {
        const int interval = fallInterval();
        const int soft = clampv(interval / 20, 1, 2);
        const int every = in.soft ? minv(interval, soft) : interval;
        if (fits(shape, rot, ax, ay - 1)) {
            rest_ = 0;
            if (++fall_ >= every) {
                fall_ = 0;
                tryMove(0, -1);
                if (in.soft) addScore(1);
            }
        } else {
            fall_ = 0;
            const int delay = level > 40 ? maxv(15, R.lockDelay - (level - 40)) : R.lockDelay;
            if (++rest_ >= delay) lock(false, 0);
        }
    }

    // What was scheduled for this tick: a burst or a chain step, the Drop, the Track, the next shard.
    if (burstAt >= 0 && tick >= burstAt && litMask) burst();
    if (dropQueued && tick >= dropAt) {
        if (litMask) {
            i32 sub = 0;
            dropAt = ticksToNext(0, 1, &sub);
            Event e{EvDropQueued};
            e.atTick = dropAt;
            e.atSub = sub;
            emit(e);
        } else {
            fireDrop();
        }
    }
    if (trackAt >= 0 && tick >= trackAt) {
        trackAt = -1;
        const int idx = rows / R.rowsPerTrack;
        if (idx >= kTracks && !setComplete) {
            setComplete = true;
            Event s{EvSetComplete};
            emit(s);
        }
        track = idx % kTracks + 1;
        beatInc = incFor(trackBpm(track));
        Event e{EvTrack};
        e.v = track;
        e.atTick = tick;
        emit(e);
    }
    if (phase == Phase::Waiting && !hasActive && !litMask && burstAt < 0 && arriveAt >= 0 && tick >= arriveAt) {
        arriveAt = -1;
        const u8 s = next[0];
        deal();
        arrive(s, shardsDealt++ % 3);
    } else if (phase == Phase::Waiting && hasActive && !litMask) {
        phase = Phase::Falling;
    }
}

u64 World::hash() const {
    u64 h = 1469598103934665603ULL;
    auto mixIn = [&](const void* p, size_t n) {
        const u8* b = static_cast<const u8*>(p);
        for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ULL;
    };
    mixIn(grid, sizeof grid);
    const i64 vals[] = {tick, score, rows, level, track, gain, armed, section, sectionBeats, i64(beatPhase), beats, litMask, burstAt,
                        hasActive, shape, rot, ax, ay, hue, next[0], next[1], next[2], hasKeep, keepShape, i64(phase)};
    mixIn(vals, sizeof vals);
    return h;
}

}  // namespace lw::sim
