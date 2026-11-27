#pragma once
// The view (TECH_SPEC 6): the rules are instant; the view makes them move. The falling shard's smoothing, locks and lit
// rows, pieces in mid-fall, debris, sparks, rings, pools, the lattice, the light grid, the camera; it fills the renderer's
// lists every frame (GAME_DESIGN 8, 9).

#include "game/input.h"
#include "gfx/renderer.h"
#include "sim/world.h"

namespace lw {

struct BeatEnv {
    float kick = 0, snare = 0, hat = 0, bass = 0;  // envelopes 0..1
    float beatPhase = 0, barPhase = 0;             // 0..1
};

class View {
public:
    void init(int w, int h, float dp, SafeArea safe, int tier);
    void resize(int w, int h, float dp, SafeArea safe);
    void setTier(int tier) { tier_ = tier; }
    int tier() const { return tier_; }
    void setTrack(int track, bool fade = false);
    int track() const { return track_; }
    void reset();
    // The events of the tick just run and the input it ran with (a push into a wall moves nothing: the view still shows it).
    void onTick(const sim::World& w, const sim::Input& in);
    void update(float dt, const sim::World& w, const BeatEnv& beat);
    void build(FrameDraw& d, const sim::World& w, float alpha);

    // Small glass shards placed in the 3D scene under the HUD (KEEP and the coming ones): their centre on screen and a size.
    struct Mini {
        float sx = 0, sy = 0, cellPx = 0;
        int shape = -1, hue = 0;
        float dim = 1;
    };
    Mini minis[4];
    int miniCount = 0;

    // Read by the HUD and the game.
    Camera cam;
    float shakePx = 0;
    bool reduceFlashing = false;
    float slamForce = 1;       // how hard a SLAM this tick hits (the flick's speed: 0.6 .. 2.5)
    bool showFalling = true;   // pictures may hide the shard
    float hudTopPx = 0, hudBottomPx = 0;
    bool wide = false;
    float dropFlood = 0;       // the Drop's flood of the shaft, 0..1
    float burstFlash = 0;      // the vault lit by a burst, 0..1
    float buildAmount = 0;     // the Build's tightening, 0..1
    float chainZoom = 0;
    float time = 0;
    int sparksAlive() const { return sparkN_; }
    int debrisAlive() const { return debrisN_; }
    int cellsDrawn() const { return wd.cellCount; }
    // Spawns a burst's light at a row (pictures use it without the rules). `scale`: the burst's size a row (more rows at once
    // are bigger: GAME_DESIGN 9, the owner's ask of 2026-11-26).
    void burstRow(int row, int cells, const V3* colours, const int* xs, int step, bool drop, float scale = 1.0f, float reach = 1.0f);
    void impulse(V3 at, float strength, float radius);

    WorldDraw wd;
    CapsuleList lines;
    GlowList glows;

private:
    struct Spark {
        V3 p, v, col;
        float life, age, width;
    };
    struct Debris {
        V3 p, v, axis, col;
        float angle, spin, life, age, scale;
        u8 shape;
    };
    struct Ring {
        V3 c, col;
        float r0, r1, life, age, flat;
    };
    struct Pool {
        V3 p, col;
        float radius, life, age;
    };
    struct Fall {
        u16 piece;
        float rows, t, bounced;
    };
    struct Flash {
        u16 piece;
        float t;
    };
    // A landing: the piece squashes on its foot and springs back, the stack under it shudders down to the floor.
    struct Thud {
        u16 piece;
        float t, power, px, py;  // pivot: the piece's middle column, the bottom of its lowest row
        int row;                 // its lowest row
        bool floorHit;           // the shudder has reached the floor (its spray thrown)
    };
    // A shock wave the composite draws (it bends the image): its centre, how far it runs (world units), its strength (a share
    // of the frame's height).
    struct Shock {
        V3 c;
        float t, life, r1, amp;
    };
    // A burst's beam: a blade of light along its row, opening out to the walls.
    struct Laser {
        float y;
        V3 col;
        float t, life, size;
    };
    // A firework shell a big burst throws up: it flies trailing sparks, then bursts into a shower.
    struct Shell {
        V3 p, v, col;
        float fuse;
    };
    // A flash-bang: a soft white-hot light with a lens streak across it, gone in a moment.
    struct Flare {
        V3 p, col;
        float radius, level, life, streak, t;
    };
    // An aftershock of a big burst: a smaller blast waiting its moment.
    struct Pending {
        float t;  // seconds left
        V3 p, col;
        float power;
    };
    // A move's afterimage: the shard's cells where they were drawn, smeared toward where they go.
    struct Ghost {
        u8 shape, rot, hue;
        float x, y, t;
    };
    // A SLAM's path: a streak a column of the piece, from its top before the fall down to its top after, collapsing.
    struct Trail {
        float x[sim::kW], top[sim::kW];
        V3 col[sim::kW];
        int n;
        float fallen, t;
    };
    // Glowing glass dust: a soft light growing, drifting and fading.
    struct Puff {
        V3 p, v, col;
        float r0, r1, life, age;
    };
    // A turn's swirl: two arcs of light round the shard's middle.
    struct Swirl {
        V3 c, col;
        float radius, dir, t;
    };
    V3 cellColour(const sim::Cell& c) const;
    void addSpark(V3 p, V3 v, V3 col, float life, float width);
    void addDebris(V3 p, V3 v, V3 col, float scale);
    void addPuff(V3 p, V3 v, V3 col, float r0, float r1, float life);
    void addRing(V3 c, V3 col, float r0, float r1, float life, float flat, float delay = 0.0f);
    void addShock(V3 c, float r1, float amp, float life, float delay = 0.0f);
    void cracks(const sim::World& w, V3 contact, V3 col, float top);
    void addEmbers(V3 c, V3 spread, V3 col, int n);
    void addFlare(V3 p, V3 col, float radius, float level, float life, float streak);
    void landed(const sim::World& w, const sim::Event& ev);
    void shardPivot(const sim::World& w, float& px, float& py) const;
    float ppuAt(V3 p) const;
    void updateLattice(float dt);
    void buildCells(const sim::World& w, float alpha);
    void buildLightGrid(const sim::World& w);
    void buildLattice();
    void buildHall();
    void buildLines(const sim::World& w);
    bool project(V3 p, V2& out) const;
    float refPx() const { return float(minv(w_, h_)) / 1080.0f; }

    int w_ = 1080, h_ = 2400, tier_ = 1, track_ = 1;
    float dp_ = 2.5f;
    SafeArea safe_;
    V3 hue_[3], partner_[3], accent_, grid_, gridHot_, bg0_, bg1_;
    V3 toHue_[3], toPartner_[3], toAccent_, toGrid_, toGridHot_, toBg0_, toBg1_;
    float fade_ = 1.0f;
    Camera base_;

    static constexpr int kMaxSparks = 3200, kMaxDebris = 1200, kMaxRings = 16, kMaxPools = 12, kMaxFalls = 96, kMaxFlashes = 32;
    static constexpr int kMaxThuds = 8, kMaxGhosts = 12, kMaxTrails = 4, kMaxPuffs = 200, kMaxSwirls = 4, kMaxShocks = 8, kMaxLasers = 8;
    Shock shock_[kMaxShocks];
    int shockN_ = 0;
    Laser laser_[kMaxLasers];
    int laserN_ = 0;
    float glintAcc_ = 0, crackleAcc_ = 0, dripAcc_ = 0, flameAcc_ = 0, inhaleAcc_ = 0;
    Pending pend_[16];
    int pendN_ = 0;
    // The hardest SLAMs: a freeze-frame (seconds left) and cracks of light running out from the contact through the stack.
    float hitStop_ = 0;
    struct CrackSeg {
        V3 a, b;
        float at;  // when it shows (seconds after the hit): the crack runs out
    };
    static constexpr int kMaxCracks = 160;
    CrackSeg crack_[kMaxCracks];
    int crackN_ = 0;
    float crackT_ = -1, crackLife_ = 0.5f;
    V3 crackCol_{1, 1, 1};
    static constexpr int kMaxShells = 24, kMaxFlares = 24;
    Shell shell_[kMaxShells];
    int shellN_ = 0;
    Flare flare_[kMaxFlares];
    int flareN_ = 0;
    void aftershock(const Pending& p);
    // The charge before a burst (the rows lit, waiting for the beat): its progress 0..1, how many rows, its seconds.
    float chargeP_ = 0, chargeT_ = 0, chargeDur_ = 0.2f;
    int chargeRows_ = 0;
    V3 chargeCol_{1, 1, 1};
    // After a big burst: a bloom and aberration kick (0..1), the light pillar up the well (0..1).
    float boom_ = 0, pillar_ = 0, boomY_ = 0;
    V3 boomCol_{1, 1, 1};
    Thud thud_[kMaxThuds];
    int thudN_ = 0;
    Ghost ghost_[kMaxGhosts];
    int ghostN_ = 0;
    Trail trail_[kMaxTrails];
    int trailN_ = 0;
    Puff puff_[kMaxPuffs];
    int puffN_ = 0;
    Swirl swirl_[kMaxSwirls];
    int swirlN_ = 0;
    // The falling shard's springs: its turn (radians), its lean into a move (radians), its push into a wall (cells); the soft
    // drop's stretch and the arrival's grow (0..1).
    float spin_ = 0, spinV_ = 0, lean_ = 0, leanV_ = 0, bumpX_ = 0, bumpV_ = 0, stretch_ = 0, spawnT_ = 1, bumpWait_ = 0;
    // The camera's jolt (world units up, a spring), its punch in (a share of the distance), a SLAM's pulse of aberration and
    // bloom, the floor's ripple; the impact's light in the light grid.
    float camY_ = 0, camVY_ = 0, punch_ = 0, slamPulse_ = 0, floorShock_ = 0, beam_ = 0;
    V3 impactP_, impactCol_, beamP_, beamCol_;
    float impactLvl_ = 0;
    i8 prevAy_ = 0;
    i8 prevDir_ = 0;
    bool soft_ = false;
    Spark spark_[kMaxSparks];
    int sparkN_ = 0;
    Debris debris_[kMaxDebris];
    int debrisN_ = 0;
    Ring ring_[kMaxRings];
    int ringN_ = 0;
    Pool pool_[kMaxPools];
    int poolN_ = 0;
    Fall fall_[kMaxFalls];
    int fallN_ = 0;
    Flash flash_[kMaxFlashes];
    int flashN_ = 0;
    // The lattice on the wall (RAVEFORM's spring grid): a node on every cell corner.
    static constexpr int kLatW = 10, kLatH = 19;
    V3 latOff_[kLatH][kLatW], latVel_[kLatH][kLatW];
    // The falling shard's drawn place (smoothed toward the rules' cells).
    float drawX_ = 0, drawY_ = 0;
    int drawShard_ = -1;
    u32 litMask_ = 0;
    i32 litFrom_ = 0, litTo_ = 1;
    float outT_ = -1;   // seconds since the run ended (the lights going out), -1 while it runs
    float emptyT_ = -1;  // seconds of the empty well's rising ring, -1 when none
    float flashRow_ = 0;
    V3 flashCol_{1, 1, 1};
    u32 rng_ = 0x1234567u;
    float rnd() {
        rng_ = rng_ * 1664525u + 1013904223u;
        return float(rng_ >> 8) * (1.0f / 16777216.0f);
    }
    // Motes in the shaft: positions in the cone, normalised.
    float moteX_[160], moteY_[160], moteS_[160];
};

}  // namespace lw
