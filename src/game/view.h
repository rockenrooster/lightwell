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
    // The events of the tick just run (and when a scheduled one lands, `nowTick` is that tick).
    void onTick(const sim::World& w);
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
    // Spawns a burst's light at a row (pictures use it without the rules).
    void burstRow(int row, int cells, const V3* colours, const int* xs, int step, bool drop);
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
    V3 cellColour(const sim::Cell& c) const;
    void addSpark(V3 p, V3 v, V3 col, float life, float width);
    void addDebris(V3 p, V3 v, V3 col, float scale);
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

    static constexpr int kMaxSparks = 2000, kMaxDebris = 1200, kMaxRings = 6, kMaxPools = 12, kMaxFalls = 96, kMaxFlashes = 32;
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
    float slamStreak_ = 0;
    float outT_ = -1;    // seconds since the run ended (the lights going out), -1 while it runs
    float emptyT_ = -1;  // seconds of the empty well's rising ring, -1 when none
    float flashRow_ = 0;
    V3 flashCol_{1, 1, 1};
    V3 slamFrom_, slamTo_;
    u32 rng_ = 0x1234567u;
    float rnd() {
        rng_ = rng_ * 1664525u + 1013904223u;
        return float(rng_ >> 8) * (1.0f / 16777216.0f);
    }
    // Motes in the shaft: positions in the cone, normalised.
    float moteX_[160], moteY_[160], moteS_[160];
};

}  // namespace lw
