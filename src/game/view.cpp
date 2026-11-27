#include "game/view.h"

#include <cmath>
#include <cstring>

#include "core/tuning.h"
#include "game/design_data.h"
#include "game/tracks.h"

namespace lw {

namespace {
using sim::kW;
using sim::kRows;
V3 cellPos(float x, float y) { return {x - 4.0f, y + 0.5f, 0.0f}; }  // a cell's centre: columns 0..8, rows from the floor
float expDecay(float v, float dt, float tau) { return v * std::exp(-dt / tau); }
}  // namespace

void View::init(int w, int h, float dp, SafeArea safe, int tier) {
    tier_ = tier;
    resize(w, h, dp, safe);
    setTrack(1);
    reset();
    for (int i = 0; i < 160; ++i) {
        moteX_[i] = rnd() * 2.0f - 1.0f;
        moteY_[i] = rnd();
        moteS_[i] = rnd();
    }
}

void View::resize(int w, int h, float dp, SafeArea safe) {
    w_ = maxv(1, w);
    h_ = maxv(1, h);
    dp_ = dp;
    safe_ = safe;
    wide = float(w_) > float(h_) * 0.75f;
    // The HUD's bars (GAME_DESIGN 8.5): over the lintel and on the floor in a portrait frame; beside the well when wide.
    hudTopPx = safe.top + dp * (wide ? 16.0f : 74.0f);
    hudBottomPx = safe.bottom + dp * (wide ? 16.0f : 100.0f);
    base_ = fitCamera(w_, h_, hudTopPx, hudBottomPx);
    cam = base_;
}

void View::setTrack(int track, bool fade) {
    const bool change = track != track_;
    track_ = track;
    const design::Palette& p = design::kPalettes[trackDef(track).palette];
    for (int k = 0; k < 3; ++k) {
        toHue_[k] = p.hue[k];
        toPartner_[k] = p.partner[k];
    }
    toAccent_ = p.accent;
    toGrid_ = p.grid;
    toGridHot_ = p.gridHot;
    toBg0_ = p.bg0;
    toBg1_ = p.bg1;
    fade_ = fade && change ? 0.0f : 1.0f;
    if (fade_ >= 1.0f) {
        for (int k = 0; k < 3; ++k) hue_[k] = toHue_[k], partner_[k] = toPartner_[k];
        accent_ = toAccent_, grid_ = toGrid_, gridHot_ = toGridHot_, bg0_ = toBg0_, bg1_ = toBg1_;
    }
}

void View::reset() {
    sparkN_ = debrisN_ = ringN_ = poolN_ = fallN_ = flashN_ = 0;
    std::memset(latOff_, 0, sizeof latOff_);
    std::memset(latVel_, 0, sizeof latVel_);
    drawShard_ = -1;
    litMask_ = 0;
    shakePx = burstFlash = dropFlood = chainZoom = 0;
    outT_ = emptyT_ = -1;
    thudN_ = ghostN_ = trailN_ = puffN_ = swirlN_ = shockN_ = laserN_ = 0;
    glintAcc_ = crackleAcc_ = dripAcc_ = flameAcc_ = inhaleAcc_ = 0;
    pendN_ = chargeRows_ = 0;
    chargeP_ = chargeT_ = boom_ = pillar_ = 0;
    shellN_ = flareN_ = crackN_ = 0;
    hitStop_ = 0;
    crackT_ = -1;
    spin_ = spinV_ = lean_ = leanV_ = bumpX_ = bumpV_ = stretch_ = bumpWait_ = 0;
    spawnT_ = 1;
    camY_ = camVY_ = punch_ = slamPulse_ = floorShock_ = beam_ = impactLvl_ = 0;
    prevDir_ = 0;
    soft_ = false;
}

V3 View::cellColour(const sim::Cell& c) const {
    const int h = c.hue % 3;
    return lerp(hue_[h], partner_[h], float(c.grad) / 255.0f);
}

void View::addSpark(V3 p, V3 v, V3 col, float life, float width) {
    Spark* s = sparkN_ < kMaxSparks ? &spark_[sparkN_++] : &spark_[int(rnd() * float(kMaxSparks)) % kMaxSparks];
    *s = {p, v, col, life, 0.0f, width};
}

void View::addDebris(V3 p, V3 v, V3 col, float scale) {
    Debris* d = debrisN_ < kMaxDebris ? &debris_[debrisN_++] : &debris_[int(rnd() * float(kMaxDebris)) % kMaxDebris];
    const V3 axis = normalize(V3(rnd() - 0.5f, rnd() - 0.5f, rnd() - 0.5f) + V3(0, 0, 0.01f));
    *d = {p, v, axis, col, rnd() * 6.28f, (rnd() - 0.5f) * 22.0f, 0.6f + 0.4f * rnd(), 0.0f, scale, u8(int(rnd() * 8.0f) & 7)};
}

void View::addPuff(V3 p, V3 v, V3 col, float r0, float r1, float life) {
    Puff* q = puffN_ < kMaxPuffs ? &puff_[puffN_++] : &puff_[int(rnd() * float(kMaxPuffs)) % kMaxPuffs];
    *q = {p, v, col, r0, r1, life, 0.0f};
}

void View::addRing(V3 c, V3 col, float r0, float r1, float life, float flat, float delay) {
    Ring* g = ringN_ < kMaxRings ? &ring_[ringN_++] : &ring_[int(rnd() * float(kMaxRings)) % kMaxRings];
    *g = {c, col, r0, r1, life, -delay, flat};  // a negative age: it waits
}

void View::addShock(V3 c, float r1, float amp, float life, float delay) {
    Shock* s = shockN_ < kMaxShocks ? &shock_[shockN_++] : &shock_[0];
    *s = {c, -delay, life, r1, amp * (reduceFlashing ? 0.5f : 1.0f)};  // a negative age: it waits
}

void View::cracks(const sim::World& w, V3 contact, V3 col, float top) {
    // Fractures running out from the contact through the glass: the stack and the piece itself (a crack stops at an empty cell:
    // there is nothing there to crack, and a line in the air reads as lightning; one that starts over a gap goes up instead),
    // each a line of straight runs and sharp kinks, some forking. They go as the sound does (synth.cpp, renderCrack): a few
    // snap out at the hit, the rest in the 0.3 s after, each in jumps of two or three segments with lengthening waits, done
    // by about 0.6 s; the light lasts as long as the sound (0.85 s). Cold white, only a trace of the piece's colour.
    crackN_ = 0;
    crackT_ = 0;
    crackLife_ = 0.85f;
    crackCol_ = lerp(col, V3(0.8f, 0.92f, 1.0f), 0.85f);
    auto glass = [&](V3 a, V3 b) {
        const int x = int(std::floor((a.x + b.x) * 0.5f + 4.5f)), y = int(std::floor((a.y + b.y) * 0.5f));
        return x >= 0 && x < kW && y >= 0 && y < kRows && w.grid[y][x].piece != 0;
    };
    auto run = [&](V3 p, float a, int segs, float at) {
        float gap = 0.03f + 0.04f * rnd();
        for (int s = 0; s < segs && crackN_ < kMaxCracks; ++s) {
            a += (rnd() - 0.5f) * (s % 3 == 2 ? 1.6f : 0.3f);
            const float len = 0.3f + 0.4f * rnd();
            V3 q = p + V3(std::cos(a) * len, std::sin(a) * len, 0);
            if (s == 0 && !glass(p, q)) a = -a, q = p + V3(std::cos(a) * len, std::sin(a) * len, 0);
            if (!glass(p, q)) break;
            crack_[crackN_++] = {p, q, at};
            at += len / 200.0f;
            if (s % 3 == 2) at += gap, gap *= 1.6f;
            p = q;
            if (s == 2 && rnd() < 0.6f) {
                // A fork: a short branch off at an angle.
                const float b = a + (rnd() < 0.5f ? -0.7f : 0.7f);
                V3 r = p;
                float bt = at;
                for (int k = 0; k < 3 && crackN_ < kMaxCracks; ++k) {
                    const float bl = 0.25f + 0.3f * rnd();
                    const V3 r2 = r + V3(std::cos(b + (rnd() - 0.5f) * 0.9f) * bl, std::sin(b + (rnd() - 0.5f) * 0.9f) * bl, 0);
                    if (!glass(r, r2)) break;
                    crack_[crackN_++] = {r, r2, bt};
                    bt += bl / 200.0f;
                    r = r2;
                }
            }
        }
    };
    const int mains = 5 + int(6.0f * top);
    for (int m = 0; m < mains; ++m) {
        const float a = m % 4 == 3 ? rnd() * kPi : -kPi * 0.5f + (rnd() - 0.5f) * kPi * 0.95f;  // most down into the stack, some up the piece
        run(V3(contact.x + (rnd() - 0.5f) * 1.2f, contact.y, 0.56f), a, 6 + int(rnd() * 4.0f), m < 3 ? 0.0f : 0.03f + 0.3f * rnd());
    }
}

void View::addEmbers(V3 c, V3 spread, V3 col, int n) {
    // Embers: long-lived sparks that float up through the well (update's ember branch: little drag, a lift).
    for (int k = 0; k < n; ++k) {
        const V3 p = c + V3((rnd() - 0.5f) * spread.x, (rnd() - 0.5f) * spread.y, (rnd() - 0.5f) * spread.z) * 2.0f;
        addSpark(p, V3((rnd() - 0.5f) * 1.6f, 0.5f + 1.8f * rnd(), (rnd() - 0.5f) * 0.6f), col * (0.8f + 1.8f * rnd()), 2.5f + 1.8f * rnd(),
                 1.2f + 0.9f * rnd());
    }
}

void View::addFlare(V3 p, V3 col, float radius, float level, float life, float streak) {
    Flare* f = flareN_ < kMaxFlares ? &flare_[flareN_++] : &flare_[0];
    *f = {p, col, radius, level * (reduceFlashing ? 0.4f : 1.0f), life, streak, 0.0f};
}

void View::shardPivot(const sim::World& w, float& px, float& py) const {
    // The middle of the box the shard turns in (GAME_DESIGN 3.2: turns are about it), where it is drawn.
    const float half = float(sim::shapeDef(w.shape).box - 1) * 0.5f;
    px = drawX_ + half - 4.0f + bumpX_;
    py = drawY_ + half + 0.5f;
}

float View::ppuAt(V3 p) const {
    float sx, sy, depth = 1;
    cam.project(p, sx, sy, &depth);
    return cam.pixelsPerUnit(depth);
}

void View::landed(const sim::World& w, const sim::Event& ev) {
    // A landing (GAME_DESIGN 9): a lock is a knock; a SLAM is heavy, by how far it fell: the piece squashes white-hot on its
    // foot, the stack shudders under it down to the floor, sparks and glass dust spray along the contact, impact lines, chips,
    // a shock ring there and one on the floor, the wall dented and lit, the camera jolted down and punched in, its streaks.
    const u16 id = u16(ev.v);
    const bool slam = ev.a != 0;
    const int fallen = ev.b;
    const float q = tier_ == 0 ? 0.5f : 1.0f;
    // Its weight: by how far it fell, times how hard the flick was (the owner, 2026-11-26: a faster swipe hits harder). The
    // wave, the shudder, the camera and the particles take all of it; the light only a little over the default, so a hard
    // SLAM is no brighter a flash.
    const float force = slam ? clampv(slamForce, 0.6f, 2.5f) : 1.0f;
    const float base = slam ? clampv(0.4f + float(fallen) / 12.0f, 0.4f, 1.0f) : 0.22f;
    const float power = base * force, light = base * minv(force, 1.25f);
    const V3 white(1, 1, 1);
    float sx = 0, n = 0;
    int row = 99;
    V3 col(0, 0, 0);
    Trail tr{};
    for (int x = 0; x < kW; ++x)
        for (int y = kRows - 1; y >= 0; --y)
            if (w.grid[y][x].piece == id) {
                if (tr.n == 0 || tr.x[tr.n - 1] != float(x) - 4.0f) {
                    tr.x[tr.n] = float(x) - 4.0f;
                    tr.top[tr.n] = float(y) + 1.0f;
                    tr.col[tr.n++] = cellColour(w.grid[y][x]);
                }
                sx += float(x);
                row = minv(row, y);
                n += 1;
                col = col + cellColour(w.grid[y][x]);
            }
    if (n == 0) return;
    col = col * (1.0f / n);
    const float cx = sx / n - 4.0f;
    if (flashN_ < kMaxFlashes) flash_[flashN_++] = {id, 0.0f};
    const Thud th{id, 0.0f, power, cx, float(row), row, false};
    if (thudN_ < kMaxThuds) thud_[thudN_++] = th;
    else thud_[0] = th;
    // The feet: every cell with no glass of its own piece under it.
    for (int y = 0; y < kRows; ++y)
        for (int x = 0; x < kW; ++x) {
            if (w.grid[y][x].piece != id || (y > 0 && w.grid[y - 1][x].piece == id)) continue;
            const V3 foot = cellPos(float(x), float(y)) - V3(0, 0.5f, 0);
            const V3 c = cellColour(w.grid[y][x]);
            const int ns = int((slam ? 12.0f + 20.0f * power : 4.0f) * q + 0.5f);
            for (int k = 0; k < ns; ++k) {
                const float side = rnd() < 0.5f ? -1.0f : 1.0f;
                const float sp = slam ? (5.0f + 16.0f * rnd()) * (0.7f + 0.3f * force) : 2.0f + 4.0f * rnd();
                addSpark(foot + V3((rnd() - 0.5f) * 0.8f, 0.02f, (rnd() - 0.5f) * 0.6f),
                         V3(side * sp, (0.5f + 4.0f * rnd()) * (slam ? 1.0f : 0.5f), 0.5f + 3.0f * rnd()),
                         lerp(c, white, 0.2f + 0.6f * rnd()) * (slam ? 4.5f : 2.6f), 0.2f + 0.4f * rnd(), slam ? 1.6f + 1.0f * rnd() : 1.1f);
            }
            const int np = slam ? int(1.0f + 2.0f * force) : 1;
            for (int k = 0; k < np; ++k) {
                const float side = rnd() < 0.5f ? -1.0f : 1.0f;
                addPuff(foot + V3(side * 0.3f, 0.1f, 0.3f), V3(side * (0.8f + 1.6f * rnd()) * (slam ? 1.8f : 0.6f), 0.3f + 0.7f * rnd(), 0.2f),
                        lerp(c, white, 0.3f) * (slam ? 0.16f : 0.10f), 0.25f, slam ? 1.5f + 0.9f * power : 0.7f, 0.4f + 0.3f * rnd());
            }
        }
    const float rf = reduceFlashing ? 0.5f : 1.0f;
    if (!slam) {
        impulse(V3(cx, float(row), kWallZ), 0.32f, 3.0f);
        camVY_ += 0.4f * rf;
        impactP_ = V3(cx, float(row), 0);
        impactCol_ = col;
        impactLvl_ = maxv(impactLvl_, 0.6f);
        addShock(V3(cx, float(row), 0.5f), 2.2f, 0.006f, 0.25f);
        addEmbers(V3(cx, float(row), 0.4f), V3(0.8f, 0.1f, 0.3f), col, int(3.0f * q));
        return;
    }
    const V3 contact(cx, float(row), 0.5f);
    // The hardest flicks (1.6 to 2.5 times the standard's force: top 0..1) crack like stiff glass (the sound's crack): what
    // reads as fire, dust or rubber (embers, the dust wave, the frame bending) gives way to it below.
    const float top = clampv((force - 1.6f) / 0.9f, 0.0f, 1.0f);
    // Impact lines: fast streaks out along the contact, a few thrown up; more and faster the harder the flick.
    for (int k = 0; k < int(28.0f * (0.5f + 0.5f * force) * q); ++k) {
        const float a = k % 5 == 4 ? kPi * 0.5f + (rnd() - 0.5f) * 1.2f : (rnd() < 0.5f ? 0.0f : kPi) + (rnd() - 0.5f) * 0.5f;
        const float sp = (26.0f + 22.0f * rnd()) * (0.7f + 0.3f * force);
        addSpark(contact + V3(0, 0.05f, 0), V3(std::cos(a) * sp, std::sin(a) * sp * 0.5f + 1.0f, 0), lerp(col, white, 0.7f) * 6.0f,
                 0.09f + 0.07f * rnd(), 1.6f + 0.8f * rnd());
    }
    // Chips of glass, flung out and bouncing on the floor.
    for (int k = 0; k < int((6.0f + 10.0f * power) * q); ++k)
        addDebris(contact + V3((rnd() - 0.5f) * 1.5f, 0.1f, -0.2f), V3((rnd() - 0.5f) * 14.0f, 3.0f + 7.0f * rnd(), 1.0f + 4.0f * rnd()), col,
                  0.07f + 0.09f * rnd());
    // Embers drifting up out of the impact (none on the hardest: glass does not smoulder).
    addEmbers(contact, V3(1.2f, 0.2f, 0.4f), lerp(col, white, 0.2f), int((10.0f + 18.0f * power) * (1.0f - top) * q));
    // Sparks shed along the path it fell.
    for (int i = 0; i < tr.n && fallen > 0; ++i)
        for (int k = 0; k < int(float(fallen) * 1.5f * q); ++k) {
            const float side = rnd() < 0.5f ? -1.0f : 1.0f;
            addSpark(V3(tr.x[i] + side * 0.45f, tr.top[i] + rnd() * float(fallen), 0.5f), V3(side * (2.0f + 4.0f * rnd()), -2.0f * rnd(), 0.5f),
                     lerp(tr.col[i], white, 0.4f) * 3.0f, 0.2f + 0.25f * rnd(), 1.0f);
        }
    // A shock wave bends the whole frame: wider, harder and longer the harder the hit (the hardest: barely a tremor and
    // shorter, the glass is stiff).
    addShock(contact, 5.0f + 5.0f * power, minv(0.06f, 0.012f + 0.02f * power) * (1.0f - 0.85f * top),
             clampv(0.45f + 0.12f * (force - 1.0f), 0.38f, 0.65f) * (1.0f - 0.35f * top));
    // A hard flick (over the default): the glass dust rolls out along the stack in a wave, and a splash of sparks goes up
    // (the hardest: little dust, the splash whiter and gone in half the time).
    if (force > 1.05f) {
        const float over = force - 1.0f;
        for (int k = 0; k < int((4.0f + 10.0f * over) * (1.0f - 0.8f * top) * q); ++k) {
            const float side = k % 2 ? 1.0f : -1.0f;
            addPuff(contact + V3(side * 0.5f, 0.15f, -0.1f), V3(side * (4.0f + 6.0f * rnd()) * (0.6f + 0.4f * force), 0.3f + 0.6f * rnd(), 0.2f),
                    lerp(col, white, 0.3f) * 0.10f, 0.3f, 1.2f + 0.6f * over, 0.45f + 0.25f * rnd());
        }
        for (int k = 0; k < int(30.0f * over * q); ++k) {
            const float a = kPi * 0.5f + (rnd() - 0.5f) * 1.4f, sp = (8.0f + 10.0f * rnd()) * (0.7f + 0.3f * force);
            addSpark(contact + V3((rnd() - 0.5f) * 1.5f, 0.1f, 0), V3(std::cos(a) * sp, std::sin(a) * sp, 1.0f + 2.0f * rnd()),
                     lerp(col, white, minv(1.0f, 0.3f + 0.5f * rnd() + 0.4f * top)) * (3.0f + 2.0f * rnd()),
                     (0.35f + 0.35f * rnd()) * (1.0f - 0.5f * top), 1.4f + 0.8f * rnd());
        }
    }
    // The hardest flicks: a freeze-frame long enough to feel (up to 0.11 s) with the shake running through it, one hard white
    // glint along the contact, cracks splitting out through the stack, big glass shards, the camera kicked harder. The weight
    // is in the hold and the whole frame's rigid jolt, not in anything bending.
    if (top > 0) {
        hitStop_ = maxv(hitStop_, 0.05f + 0.06f * top);
        addFlare(contact + V3(0, 0, 0.2f), V3(0.8f, 0.92f, 1.0f), 1.2f + 0.6f * top, 0.6f + 0.4f * top, 0.09f, 3.5f + 3.0f * top);
        cracks(w, contact, col, top);
        for (int k = 0; k < int((4.0f + 8.0f * top) * q); ++k)
            addDebris(contact + V3((rnd() - 0.5f) * 1.2f, 0.2f, 0), V3((rnd() - 0.5f) * 16.0f, 6.0f + 8.0f * rnd(), 2.0f + 4.0f * rnd()), col,
                      0.12f + 0.1f * rnd());
        camVY_ += 2.4f * top * rf;
        punch_ = minv(0.09f, punch_ + 0.03f * top * rf);
        shakePx = maxv(shakePx, (14.0f + 4.0f * top) * tune.shakeScale);
    }
    // The wall: dented hard, a pool of the piece's colour (the hardest: a colder, shorter one, a flash and not a fog).
    impulse(V3(cx, float(row), kWallZ), 0.7f + 1.4f * power, 4.0f + 4.0f * power);
    const Pool p{V3(cx, float(row) + 0.3f, kWallZ), lerp(col, V3(0.8f, 0.92f, 1.0f), 0.7f * top), 3.0f + 3.0f * light, 0.7f - 0.35f * top, 0.0f};
    if (poolN_ < kMaxPools) pool_[poolN_++] = p;
    else pool_[int(rnd() * kMaxPools) % kMaxPools] = p;
    // The camera: jolted (the scene drops), punched in, shaken; a pulse of aberration and bloom; the floor's mirror ripples.
    camVY_ += 3.4f * minv(power, 2.0f) * rf;
    punch_ = minv(0.06f + 0.03f * top, punch_ + 0.028f * minv(power, 1.8f) * rf);
    shakePx = maxv(shakePx, (3.0f + 6.0f * minv(power, 1.8f)) * tune.shakeScale);
    slamPulse_ = maxv(slamPulse_, light);
    floorShock_ = maxv(floorShock_, minv(power, 1.8f));
    impactP_ = V3(cx, float(row), 0);
    impactCol_ = lerp(col, top > 0 ? V3(0.8f, 0.92f, 1.0f) : white, 0.35f + 0.5f * top);
    impactLvl_ = 2.5f * light;
    if (fallen > 0) {
        tr.fallen = float(fallen);
        tr.t = 0;
        if (trailN_ < kMaxTrails) trail_[trailN_++] = tr;
        else trail_[0] = tr;
    }
}

void View::aftershock(const Pending& p) {
    // A smaller blast after a big burst: sparks every way, glass chips, a ring, a shock wave, a knock on the wall and the light.
    const float q = tier_ == 0 ? 0.5f : 1.0f;
    for (int k = 0; k < int(30.0f * p.power * q); ++k) {
        const float a = rnd() * 6.2832f, sp = 6.0f + 16.0f * rnd();
        addSpark(p.p, V3(std::cos(a) * sp, std::sin(a) * sp, (rnd() - 0.3f) * 5.0f), lerp(p.col, V3(1, 1, 1), rnd() * 0.6f) * (3.0f + 3.0f * rnd()),
                 0.2f + 0.25f * rnd(), 1.4f);
    }
    for (int k = 0; k < int(6.0f * p.power * q); ++k) {
        const float a = rnd() * 6.2832f;
        addDebris(p.p, V3(std::cos(a) * 6.0f, std::sin(a) * 6.0f + 3.0f, 1.0f + 3.0f * rnd()), p.col, 0.1f + 0.1f * rnd());
    }
    addShock(p.p, 3.0f, 0.008f * p.power, 0.3f);
    addFlare(p.p + V3(0, 0, 0.2f), lerp(p.col, V3(1, 1, 1), 0.5f), 1.0f * p.power, 1.0f, 0.1f, 2.5f);
    addPuff(p.p, V3(0, 0.5f, 0), p.col * 0.12f, 0.4f, 1.6f, 0.4f);
    impulse(V3(p.p.x, p.p.y, kWallZ), 0.4f * p.power, 3.0f);
    impactP_ = p.p;
    impactCol_ = p.col;
    impactLvl_ = maxv(impactLvl_, 1.5f * p.power);
    shakePx = maxv(shakePx, 2.5f * p.power * tune.shakeScale);
}

void View::impulse(V3 at, float strength, float radius) {
    // Pushes the lattice's nodes away from `at` (RAVEFORM's lattice impulses), in its plane and into the wall.
    for (int j = 0; j < kLatH; ++j)
        for (int i = 0; i < kLatW; ++i) {
            const V3 n(-4.5f + float(i), float(j), kWallZ);
            const V3 d(n.x - at.x, n.y - at.y, 0);
            const float r = length(d);
            if (r > radius) continue;
            const float f = strength * (1.0f - r / radius) * (1.0f - r / radius);
            const V3 dir = r > 1e-3f ? d * (1.0f / r) : V3(0, 0, 0);
            latVel_[j][i] = latVel_[j][i] + dir * (f * 0.6f) + V3(0, 0, -f);
        }
}

void View::burstRow(int row, int cells, const V3* colours, const int* xs, int step, bool drop, float scale, float reach) {
    const int perCell = tune.debrisPerCell > 0 ? int(tune.debrisPerCell) : (tier_ == 0 ? 4 : tier_ == 1 ? 7 : 10);
    const float sparkScale = tier_ == 0 ? 0.6f : 1.0f;
    // A bigger burst throws more and faster (scale 1 one row; up to 2 a row for four rows, 8 times one row's in all).
    const float speed = (1.0f + 0.25f * (scale - 1.0f)) * reach;  // (reach: a bigger burst throws its glass farther up the well)
    V3 mean(0, 0, 0);
    for (int i = 0; i < cells; ++i) {
        const V3 c = cellPos(float(xs[i]), float(row));
        const V3 col = colours[i];
        mean = mean + col;
        for (int k = 0; k < int(float(perCell * (drop ? 2 : 1)) * std::sqrt(scale) + 0.5f); ++k) {  // (chunks cover the frame)
            const V3 off(rnd() - 0.5f, rnd() - 0.5f, (rnd() - 0.5f) * 0.6f);
            const V3 v = V3((c.x * 0.15f + off.x) * 6.0f, 3.0f + rnd() * 6.0f, 2.0f + rnd() * 5.0f) * ((drop ? 1.6f : 1.0f) * speed);
            addDebris(c + off * 0.7f, v, col, 0.18f + 0.16f * rnd());
        }
        const int ns = int(tune.sparksPerCell * sparkScale * (drop ? 1.6f : 1.0f) * scale);
        for (int k = 0; k < ns; ++k) {
            const float a = rnd() * 6.283f;
            const float sp = (4.0f + rnd() * 14.0f) * speed;
            const V3 v(std::cos(a) * sp, std::sin(a) * sp * 0.8f + 2.0f, 2.0f + rnd() * 6.0f);
            const V3 col2 = lerp(col, V3(1, 1, 1), rnd() * 0.4f) * (2.4f + rnd() * 3.2f);
            addSpark(c, v, col2, 0.35f + rnd() * 0.5f, 1.2f + rnd() * 0.6f);
        }
    }
    if (cells > 0) mean = mean * (1.0f / float(cells));
    // A blade of light along the row opening out to the walls, embers rising off it, a shock wave bending the frame.
    {
        const Laser l{float(row) + 0.5f, lerp(mean, V3(1, 1, 1), 0.5f), 0.0f, (drop ? 0.45f : 0.3f) * (1.0f + 0.3f * (scale - 1.0f)), scale};
        if (laserN_ < kMaxLasers) laser_[laserN_++] = l;
        else laser_[0] = l;
        addEmbers(V3(0, float(row) + 0.5f, 0.4f), V3(4.0f, 0.3f, 0.4f), mean, int(float(cells) * (drop ? 3.0f : 1.6f) * sparkScale * scale));
    }
    // A pool of its colour on the wall, the lattice dented, the camera shaken.
    Pool p{V3(0, float(row) + 0.5f, kWallZ), mean, drop ? 7.0f : 4.5f, 1.1f, 0.0f};
    if (poolN_ < kMaxPools) pool_[poolN_++] = p;
    else pool_[int(rnd() * kMaxPools) % kMaxPools] = p;
    impulse(V3(0, float(row) + 0.5f, kWallZ), (drop ? 2.2f : 0.9f) + 0.25f * float(step), drop ? 12.0f : 7.0f);
    // The vault's light (the whole frame): capped below a Drop's, so a big burst's size is in its own light, not the frame's.
    burstFlash = drop ? 0.6f : minv(0.7f, burstFlash + 0.35f);
    flashRow_ = float(row) + 0.5f;
    flashCol_ = mean;
    shakePx = maxv(shakePx, (drop ? 5.0f : 1.5f + 0.8f * float(step)) * tune.shakeScale);
}

void View::onTick(const sim::World& w, const sim::Input& in) {
    const float q = tier_ == 0 ? 0.5f : 1.0f;
    const V3 white(1, 1, 1);
    const sim::ShapeDef& d = sim::shapeDef(w.shape);
    const V3 shardCol = cellColour(sim::Cell{1, w.hue, 128});
    bool moved = false;
    for (int e = 0; e < w.eventCount; ++e) {
        const sim::Event& ev = w.events[e];
        switch (ev.type) {
            case sim::EvArrived: {
                // It grows in out of a beam from the oculus, a ring of light round it, sparks falling into it.
                drawShard_ = w.shardsDealt * 16 + w.shape;
                drawX_ = float(w.ax);
                drawY_ = float(w.ay);
                spin_ = spinV_ = lean_ = leanV_ = bumpX_ = bumpV_ = 0;
                spawnT_ = 0;
                float px, py;
                shardPivot(w, px, py);
                beamP_ = V3(px, py, 0.5f);
                beamCol_ = lerp(shardCol, white, 0.5f);
                beam_ = 1;
                addRing(V3(px, py, 0), beamCol_, 0.3f, 1.7f, 0.2f, 1.0f);
                for (int k = 0; k < int(8.0f * q); ++k)
                    addSpark(V3(px + (rnd() - 0.5f) * 2.0f, py + 2.0f + 3.0f * rnd(), 0.4f), V3(0, -10.0f - 6.0f * rnd(), 0), beamCol_ * 2.5f,
                             0.18f, 0.9f);
                prevAy_ = w.ay;
                break;
            }
            case sim::EvMoved: {
                // An afterimage smeared after it, a lean against the move, and sparks where it scrapes along the stack.
                moved = true;
                const float dir = ev.a ? 1.0f : -1.0f;
                const Ghost g{w.shape, w.rot, w.hue, drawX_, drawY_, 0.0f};
                if (ghostN_ < kMaxGhosts) ghost_[ghostN_++] = g;
                else {
                    for (int i = 1; i < kMaxGhosts; ++i) ghost_[i - 1] = ghost_[i];
                    ghost_[kMaxGhosts - 1] = g;
                }
                leanV_ += dir * 3.0f;
                // Sparks thrown off its trailing edge; the wall's lattice ripples behind it.
                for (int k = 0; k < d.count; ++k) {
                    const int cx = d.x[w.rot][k], cy = d.y[w.rot][k];
                    bool trailing = true;
                    for (int j = 0; j < d.count; ++j) trailing = trailing && !(d.x[w.rot][j] == cx - int(dir) && d.y[w.rot][j] == cy);
                    if (!trailing) continue;
                    const V3 e = cellPos(drawX_ + float(cx) - 0.5f * dir, drawY_ + float(cy));
                    for (int j = 0; j < int(3.0f * q + 0.5f); ++j)
                        addSpark(e + V3(0, (rnd() - 0.5f) * 0.8f, 0.4f), V3(-dir * (2.0f + 4.0f * rnd()), (rnd() - 0.5f) * 2.0f, 0.5f),
                                 cellColour(sim::Cell{1, w.hue, d.grad[k]}) * 2.6f, 0.14f + 0.1f * rnd(), 0.9f);
                }
                impulse(V3(drawX_ - 3.0f, drawY_ + 1.0f, kWallZ), 0.12f, 2.0f);
                if (!w.fits(w.shape, w.rot, w.ax, w.ay - 1)) {
                    for (int k = 0; k < d.count; ++k) {
                        const int cx = w.ax + d.x[w.rot][k], cy = w.ay + d.y[w.rot][k];
                        if (!w.cellTaken(cx, cy - 1)) continue;
                        const V3 foot = cellPos(float(cx), float(cy)) - V3(0, 0.5f, 0);
                        for (int j = 0; j < int(3.0f * q + 0.5f); ++j)
                            addSpark(foot + V3((rnd() - 0.5f) * 0.6f, 0.02f, 0.3f), V3(-dir * (3.0f + 5.0f * rnd()), 0.6f + 1.5f * rnd(), 0.5f + rnd()),
                                     lerp(shardCol, white, 0.5f) * 2.6f, 0.15f + 0.15f * rnd(), 1.0f);
                        addPuff(foot + V3(0, 0.1f, 0.3f), V3(-dir * 0.8f, 0.3f, 0.2f), shardCol * 0.10f, 0.2f, 0.6f, 0.35f);
                    }
                }
                break;
            }
            case sim::EvTurned: {
                // Drawn from the old turn, springing round to the new one; a swirl of light and sparks flung round it.
                const float dir = ev.a ? 1.0f : -1.0f;  // 1 clockwise: the drawn angle runs down to 0 from a quarter turn up
                spin_ = clampv(spin_ + dir * kPi * 0.5f, -kPi, kPi);
                float px, py;
                shardPivot(w, px, py);
                const float r = float(d.box) * 0.5f + 0.35f;
                const Swirl s{V3(px, py, 0.55f), lerp(shardCol, white, 0.4f), r, -dir, 0.0f};
                if (swirlN_ < kMaxSwirls) swirl_[swirlN_++] = s;
                else swirl_[0] = s;
                for (int k = 0; k < int(22.0f * q); ++k) {
                    const float a = rnd() * 6.2832f, rr = r * (0.8f + 0.4f * rnd());
                    const V3 p(px + std::cos(a) * rr, py + std::sin(a) * rr, 0.5f);
                    const float sp = 5.0f + 5.0f * rnd();
                    addSpark(p, V3(-std::sin(a), std::cos(a), 0) * (-dir * sp) + V3(std::cos(a), std::sin(a), 0) * 1.5f,
                             lerp(shardCol, white, 0.2f + 0.5f * rnd()) * 3.0f, 0.18f + 0.15f * rnd(), 1.0f);
                }
                impulse(V3(px, py, kWallZ), 0.25f, 3.0f);
                addShock(V3(px, py, 0.5f), 2.4f, 0.004f, 0.2f);
                break;
            }
            case sim::EvBlocked: {
                // A turn with no room: it shudders in place.
                spinV_ += (rnd() < 0.5f ? -1.0f : 1.0f) * 4.0f;
                shakePx = maxv(shakePx, 0.8f * tune.shakeScale);
                float px, py;
                shardPivot(w, px, py);
                for (int k = 0; k < int(5.0f * q + 0.5f); ++k)
                    addSpark(V3(px, py, 0.5f), V3((rnd() - 0.5f) * 6.0f, (rnd() - 0.5f) * 6.0f, 1.0f), white * 2.0f, 0.12f, 0.8f);
                break;
            }
            case sim::EvKeep: {
                // Pulled into KEEP: light drawn in to where it was.
                const V3 c(drawX_ - 3.0f, drawY_ + 1.5f, 0.5f);
                for (int k = 0; k < int(14.0f * q); ++k) {
                    const float a = rnd() * 6.2832f;
                    const V3 off(std::cos(a) * 1.8f, std::sin(a) * 1.8f, 0);
                    addSpark(c + off, off * -9.0f, lerp(shardCol, white, 0.5f) * 2.5f, 0.12f, 1.0f);
                }
                break;
            }
            case sim::EvLocked: landed(w, ev); break;
            case sim::EvLit: {
                litMask_ = ev.mask;
                litFrom_ = w.tick;
                litTo_ = maxv(w.tick + 1, ev.atTick);
                // The charge: until the beat the rows gather light, the bigger the burst the harder.
                chargeRows_ = 0;
                V3 c(0, 0, 0);
                int n = 0;
                for (int y = 0; y < kRows; ++y) {
                    if (!((ev.mask >> y) & 1u)) continue;
                    ++chargeRows_;
                    for (int x = 0; x < kW; ++x)
                        if (w.grid[y][x].piece) c = c + cellColour(w.grid[y][x]), ++n;
                }
                chargeCol_ = n ? lerp(c * (1.0f / float(n)), white, 0.4f) : white;
                chargeT_ = 0;
                chargeP_ = 0;
                chargeDur_ = float(litTo_ - litFrom_) / 60.0f;
                break;
            }
            case sim::EvBurst:
            case sim::EvDropFired: {
                const bool drop = ev.type == sim::EvDropFired;
                // Its size: one row 1, two 2, three 4, four 8 (the owner's ask, 2026-11-26), spread over its rows.
                const int k = maxv<int>(1, ev.a);
                const float m = drop ? 8.0f : float(1 << minv(k - 1, 4));
                const float scale = drop ? 1.0f : m / float(k);
                // Its force: the rows (to 5), half a row more for each step of a chain. Everything that says "how hard" goes
                // by it, each step up the ladder adding to the last: how far the glass and sparks are thrown (reach), how long
                // the frame holds (none for one row), how hard the camera is kicked, how many blast rings run out.
                // The Drop is the top of the ladder: the longest hold, three rings, the hardest kick (its glass is thrown by
                // burstRow's own Drop numbers).
                const float F = drop ? 6.0f : minv(6.0f, float(minv(k, 5)) + 0.5f * float(maxv<int>(1, ev.b) - 1));
                const float reach = drop ? 1.0f : 0.85f + 0.15f * F;
                // By row: the colours and columns of its cells.
                for (int row = 0; row < kRows; ++row) {
                    V3 cols[kW];
                    int xs[kW];
                    int n = 0;
                    for (int i = ev.first; i < ev.first + ev.count; ++i) {
                        const sim::BurstCell& b = w.burstCells[i];
                        if (b.y != row || n >= kW) continue;
                        cols[n] = cellColour(sim::Cell{b.piece, b.hue, b.grad});
                        xs[n++] = b.x;
                    }
                    if (n) burstRow(row, n, cols, xs, ev.b, drop, scale, reach);
                }
                // The flash-bang and one shock wave from the middle of the rows that burst, bigger by its size; from two rows
                // on sparks are flung every way and firework shells go up to burst in the well (2, 5, 10); from three a pillar
                // of light up the well and aftershocks along the rows; four, embers everywhere.
                if (ev.count > 0) {
                    float ys = 0, ymin = 99, ymax = -1;
                    V3 mean(0, 0, 0);
                    for (int i = ev.first; i < ev.first + ev.count; ++i) {
                        const sim::BurstCell& b = w.burstCells[i];
                        ys += float(b.y);
                        ymin = minv(ymin, float(b.y));
                        ymax = maxv(ymax, float(b.y));
                        mean = mean + cellColour(sim::Cell{b.piece, b.hue, b.grad});
                    }
                    const float yc = ys / float(ev.count) + 0.5f;
                    mean = lerp(mean * (1.0f / float(ev.count)), white, 0.35f);
                    const float K = drop ? 4.0f : float(minv(k, 5)), big = (K - 1.0f) / 3.0f;  // 0 one row .. 1 four
                    const float rf = reduceFlashing ? 0.5f : 1.0f;
                    addShock(V3(0, yc, 0.5f), drop ? 16.0f : 4.0f + 3.0f * K,
                             drop ? 0.045f : 0.010f * std::pow(1.6f, K - 1.0f) + 0.004f * float(ev.b), drop ? 0.7f : 0.45f + 0.1f * K);
                    shakePx = maxv(shakePx, minv(14.0f, 2.0f * std::pow(m, 0.8f) + 1.5f * (F - K)) * tune.shakeScale);
                    camVY_ += 1.1f * (F - 1.0f) * rf;
                    punch_ = minv(0.06f, punch_ + 0.010f * (F - 1.0f) * rf);
                    {
                        // The hold: two rows a blink, four a full beat of the eye (0.075 s), five or a long chain 0.1 s.
                        // (The hold shows the flash's first instant for its whole length, so that instant is a little dimmer.)
                        const float hold = minv(0.1f, 0.025f * (F - 1.0f));
                        hitStop_ = maxv(hitStop_, hold);
                        burstFlash *= 1.0f - 3.0f * hold;
                        // Blast rings from three rows: one, two, three, each wider and a moment after the last.
                        for (int r = 0; r < int(F) - 2 && r < 3; ++r)
                            addRing(V3(0, yc, 0.5f), mean * rf, 0.6f, 5.0f + 2.0f * F + 3.0f * float(r), 0.4f + 0.08f * float(r), 1.0f, 0.05f * float(r));
                    }
                    boom_ = maxv(boom_, drop ? 0.0f : big);  // (the Drop floods the shaft and blooms already)
                    boomY_ = yc;
                    boomCol_ = mean;
                    if (!drop) addFlare(V3(0, yc, 0.7f), lerp(mean, white, 0.6f), 1.0f + 0.7f * K, 0.8f + 0.3f * K, 0.08f + 0.03f * K, 4.0f + 3.0f * K);
                    if (K >= 2) {
                        for (int s = 0; s < int(14.0f * m * q); ++s) {
                            const float a = rnd() * 6.2832f, sp = (14.0f + 30.0f * rnd()) * reach;
                            addSpark(V3((rnd() - 0.5f) * 6.0f, yc + (rnd() - 0.5f) * (ymax - ymin + 1.0f), 0.6f),
                                     V3(std::cos(a) * sp, std::sin(a) * sp, (rnd() - 0.3f) * 6.0f), lerp(mean, white, rnd()) * (3.0f + 3.0f * rnd()),
                                     (0.18f + 0.25f * rnd()) * reach, 1.4f + 1.2f * rnd());
                        }
                        const int shells = drop ? 12 : K >= 4 ? 10 : K >= 3 ? 5 : 2;
                        for (int s = 0; s < shells; ++s) {
                            const float a = kPi * 0.5f + (rnd() - 0.5f) * 2.2f, sp = (9.0f + 7.0f * rnd()) * reach;
                            const int h = int(rnd() * 3.0f) % 3;
                            const Shell sh{V3((rnd() - 0.5f) * 7.0f, ymin + 0.5f + rnd() * (ymax - ymin + 1.0f), 0.5f),
                                           V3(std::cos(a) * sp, std::sin(a) * sp, 0.6f), lerp(hue_[h], white, 0.25f), 0.25f + 0.3f * rnd()};
                            if (shellN_ < kMaxShells) shell_[shellN_++] = sh;
                        }
                    }
                    if (K >= 3) {
                        if (!drop) pillar_ = 1.0f;
                        const int after = K >= 4 ? 6 : 2;
                        for (int s = 0; s < after; ++s) {
                            const Pending pd{0.08f + 0.07f * float(s) + 0.04f * rnd(),
                                             V3((rnd() - 0.5f) * 7.0f, ymin + 0.5f + rnd() * (ymax - ymin + 1.0f), 0.5f), mean, 0.6f + 0.4f * rnd()};
                            if (pendN_ < 16) pend_[pendN_++] = pd;
                        }
                    }
                    if (K >= 4 && !drop) {
                        addShock(V3(0, yc, 0.5f), 18.0f, 0.03f, 0.8f);
                        addEmbers(V3(0, yc, 0.4f), V3(4.2f, 3.0f, 0.5f), mean, int(80.0f * q));
                    }
                }
                chargeRows_ = 0;
                chargeP_ = 0;
                if (drop) {
                    dropFlood = 0.7f;  // (lower and longer: see update)
                    addEmbers(V3(0, 4.0f, 0.4f), V3(4.2f, 4.0f, 0.5f), lerp(accent_, V3(1, 1, 1), 0.3f), tier_ == 0 ? 50 : 110);
                    // Confetti of sparks from above over two bars.
                    for (int k = 0; k < (tier_ == 0 ? 120 : 260); ++k) {
                        const V3 p((rnd() - 0.5f) * 11.0f, 19.0f + rnd() * 4.0f, (rnd() - 0.5f) * 1.5f);
                        const int h = int(rnd() * 3.0f) % 3;
                        addSpark(p, V3((rnd() - 0.5f) * 2.0f, -6.0f - rnd() * 8.0f, 0), lerp(hue_[h], V3(1, 1, 1), 0.3f) * 3.0f,
                                 1.0f + rnd() * 1.4f, 1.3f);
                    }
                }
                chainZoom = minv(0.05f, chainZoom + 0.01f * float(maxv<int>(1, ev.b)));
                if (!w.litMask) litMask_ = 0;
                break;
            }
            case sim::EvFell:
                if (fallN_ < kMaxFalls) fall_[fallN_++] = {u16(ev.v), float(ev.a), 0.0f, 0.0f};
                break;
            case sim::EvOver:
                outT_ = 0;
                break;
            case sim::EvEmpty:
                emptyT_ = 0;
                addShock(V3(0, 4.0f, 0.5f), 14.0f, 0.03f, 0.7f);
                break;
            case sim::EvLevelUp:
            case sim::EvTrack: {
                // A ring of light runs up the well and a shower of embers in the accent colour.
                emptyT_ = 0;
                addEmbers(V3(0, 9.0f, 0.4f), V3(4.2f, 9.0f, 0.4f), lerp(accent_, white, 0.3f), int((ev.type == sim::EvTrack ? 90.0f : 40.0f) * q));
                if (ev.type == sim::EvTrack) addShock(V3(0, 9.0f, 0.5f), 16.0f, 0.03f, 0.8f);
                break;
            }
            case sim::EvArmed:
            case sim::EvGain: {
                // GAIN fills: gold sparks run up the left rail; armed, it boils over.
                const bool armed = ev.type == sim::EvArmed;
                const float top = float(w.gain) / float(maxv(1, w.R.gainSize)) * (kWellH + 0.55f);
                for (int k = 0; k < int((armed ? 60.0f : 8.0f) * q); ++k)
                    addSpark(V3(-(kWellHalfW + 0.37f), armed ? rnd() * kWellH : top, 0.63f),
                             V3((rnd() - 0.2f) * 3.0f, 2.0f + 6.0f * rnd(), 1.0f), design::kGold * (2.0f + 2.0f * rnd()), 0.3f + 0.4f * rnd(), 1.1f);
                break;
            }
            default:
                break;
        }
    }
    // A push that moved nothing (a wall or the stack beside it): the shard shoves into it and springs back, sparks there.
    const int dir = in.left == in.right ? 0 : (in.right ? 1 : -1);
    int want = dir != prevDir_ ? dir : 0;
    if (in.dragCols) want = in.dragCols > 0 ? 1 : -1;
    prevDir_ = i8(dir);
    if (want && !moved && w.hasActive && bumpWait_ <= 0) {
        bumpWait_ = 0.12f;
        bumpV_ += float(want) * 2.6f;
        leanV_ -= float(want) * 1.2f;
        bool wall = false;
        for (int k = 0; k < d.count; ++k) {
            const int cx = w.ax + d.x[w.rot][k], cy = w.ay + d.y[w.rot][k];
            if (!w.cellTaken(cx + want, cy)) continue;
            wall = wall || cx + want < 0 || cx + want >= kW;
            const V3 c = cellPos(float(cx) + 0.5f * float(want), float(cy));
            for (int j = 0; j < int(4.0f * q + 0.5f); ++j)
                addSpark(c, V3(-float(want) * (2.0f + 4.0f * rnd()), (rnd() - 0.5f) * 4.0f, 1.0f + rnd()), lerp(shardCol, white, 0.5f) * 3.0f, 0.15f,
                         0.9f);
        }
        if (wall) impulse(V3(float(want) * 4.5f, drawY_ + 1.0f, kWallZ), 0.35f, 2.5f);
    }
    // Soft drop: the shard stretches and burns brighter, sheds light off its top, the well's air streams up past it.
    soft_ = in.soft && w.hasActive;
    if (soft_ && w.ay < prevAy_) {
        for (int k = 0; k < d.count; ++k) {
            const int cx = d.x[w.rot][k], cy = d.y[w.rot][k];
            bool top = true;
            for (int j = 0; j < d.count; ++j) top = top && !(d.x[w.rot][j] == cx && d.y[w.rot][j] == cy + 1);
            if (!top) continue;
            const V3 p = cellPos(drawX_ + float(cx), drawY_ + float(cy) + 0.5f);
            addSpark(p + V3((rnd() - 0.5f) * 0.8f, 0, 0.3f), V3((rnd() - 0.5f) * 0.6f, 3.0f + 3.0f * rnd(), 0.3f),
                     cellColour(sim::Cell{1, w.hue, d.grad[k]}) * 2.2f, 0.18f + 0.1f * rnd(), 0.9f);
        }
        for (int k = 0; k < int(2.0f * q + 0.5f); ++k)
            addSpark(V3(drawX_ - 4.5f + rnd() * float(d.box + 1), drawY_ - 1.0f - 3.0f * rnd(), 0.6f), V3(0, 14.0f + 6.0f * rnd(), 0),
                     lerp(accent_, white, 0.4f) * 1.2f, 0.12f, 0.5f);
    }
    if (w.hasActive) prevAy_ = w.ay;
    if (w.litMask && w.litMask != litMask_) {
        litMask_ = w.litMask;
        litFrom_ = w.tick;
        litTo_ = maxv(w.tick + 1, w.burstAt);
    }
    if (!w.litMask) litMask_ = 0;
}

void View::updateLattice(float dt) {
    // Springs to rest, coupled to the neighbours, damped (RAVEFORM's lattice, small).
    const float k = 140.0f, c = 70.0f, damp = 7.0f;
    static V3 acc[kLatH][kLatW];
    for (int j = 0; j < kLatH; ++j)
        for (int i = 0; i < kLatW; ++i) {
            V3 a = latOff_[j][i] * -k;
            V3 lap(0, 0, 0);
            int n = 0;
            const int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (const auto& q : nb) {
                const int ii = i + q[0], jj = j + q[1];
                if (ii < 0 || ii >= kLatW || jj < 0 || jj >= kLatH) continue;
                lap = lap + latOff_[jj][ii];
                ++n;
            }
            a = a + (lap - latOff_[j][i] * float(n)) * c - latVel_[j][i] * damp;
            acc[j][i] = a;
        }
    const float h = minv(dt, 1.0f / 30.0f);
    for (int j = 0; j < kLatH; ++j)
        for (int i = 0; i < kLatW; ++i) {
            latVel_[j][i] = latVel_[j][i] + acc[j][i] * h;
            latOff_[j][i] = latOff_[j][i] + latVel_[j][i] * h;
        }
}

void View::update(float dt, const sim::World& w, const BeatEnv& beat) {
    // A hard SLAM's freeze-frame: everything holds a few hundredths of a second (the shake goes on: it is drawn anew each
    // frame) while its cracks snap out on real time.
    const float real = dt;
    if (hitStop_ > 0) {
        hitStop_ -= real;
        dt = 0;
    }
    if (crackT_ >= 0) {
        // A glint of white chips off each segment's tip as the crack reaches it: the crackle, seen.
        const float was = crackT_;
        crackT_ += real;
        for (int i = tier_ == 0 ? crackN_ : 0; i < crackN_; ++i) {
            const CrackSeg& c = crack_[i];
            if (c.at < was || c.at >= crackT_) continue;
            for (int k = 0; k < 2; ++k)
                addSpark(c.b, V3((rnd() - 0.5f) * 5.0f, (rnd() - 0.3f) * 4.0f, 0.5f + rnd()), V3(0.8f, 0.92f, 1.0f) * (reduceFlashing ? 2.0f : 4.0f),
                         0.1f + 0.12f * rnd(), 0.6f);
        }
        if (crackT_ > crackLife_) {
            crackT_ = -1;
            crackN_ = 0;
        }
    }
    time += dt;
    // Sparks: drag and gravity. Debris: gravity, one bounce on the floor, spin.
    int o = 0;
    for (int i = 0; i < sparkN_; ++i) {
        Spark s = spark_[i];
        s.age += dt;
        if (s.age >= s.life) continue;
        const bool ember = s.life > 2.4f;
        s.v = s.v * (1.0f - minv(1.0f, (ember ? 0.2f : 3.2f) * dt));
        s.v.y -= (ember ? -0.4f : 9.0f) * dt;
        s.p = s.p + s.v * dt;
        spark_[o++] = s;
    }
    sparkN_ = o;
    o = 0;
    for (int i = 0; i < debrisN_; ++i) {
        Debris d = debris_[i];
        d.age += dt;
        if (d.age >= d.life) continue;
        d.v.y -= 22.0f * dt;
        d.p = d.p + d.v * dt;
        if (d.p.y < kFloorY + d.scale * 0.4f && d.v.y < 0) {
            d.p.y = kFloorY + d.scale * 0.4f;
            d.v = V3(d.v.x * 0.5f, -d.v.y * 0.3f, d.v.z * 0.5f);
        }
        d.angle += d.spin * dt;
        debris_[o++] = d;
    }
    debrisN_ = o;
    o = 0;
    for (int i = 0; i < ringN_; ++i) {
        ring_[i].age += dt;
        if (ring_[i].age < ring_[i].life) ring_[o++] = ring_[i];
    }
    ringN_ = o;
    o = 0;
    for (int i = 0; i < poolN_; ++i) {
        pool_[i].age += dt;
        if (pool_[i].age < pool_[i].life) pool_[o++] = pool_[i];
    }
    poolN_ = o;
    o = 0;
    for (int i = 0; i < fallN_; ++i) {
        fall_[i].t += dt;
        const float fallT = std::sqrt(2.0f * fall_[i].rows / 1000.0f);
        if (fall_[i].t < fallT + 0.09f) fall_[o++] = fall_[i];
    }
    fallN_ = o;
    o = 0;
    for (int i = 0; i < flashN_; ++i) {
        flash_[i].t += dt;
        if (flash_[i].t < 0.3f) flash_[o++] = flash_[i];
    }
    flashN_ = o;
    updateLattice(dt);
    // The kick ripples the lattice up from the floor (RAVEFORM look.md 7), gently.
    if (beat.kick > 0.95f) impulse(V3(0, -1.0f, kWallZ), 0.08f * (reduceFlashing ? 0.5f : 1.0f), 6.0f);

    shakePx = expDecay(shakePx, dt, 0.12f);
    burstFlash = expDecay(burstFlash, dt, 0.12f);
    dropFlood = expDecay(dropFlood, dt, 1.8f);  // (a long glow: the Drop's light falls away slowly, one flash and not a flicker)
    chainZoom = expDecay(chainZoom, dt, 1.2f);
    // The motion's springs (stepped at 240 Hz or finer: they are stiff).
    {
        const int steps = maxv(1, int(std::ceil(dt * 240.0f)));
        const float h = minv(dt, 0.1f) / float(steps);
        auto spring = [&](float& x, float& v, float k, float c) {
            v += (-k * x - c * v) * h;
            x += v * h;
        };
        for (int i = 0; i < steps; ++i) {
            spring(spin_, spinV_, 1500.0f, 42.0f);
            spring(lean_, leanV_, 500.0f, 18.0f);
            spring(bumpX_, bumpV_, 900.0f, 30.0f);
            spring(camY_, camVY_, 380.0f, 15.0f);
        }
        lean_ = clampv(lean_, -0.16f, 0.16f);
        bumpX_ = clampv(bumpX_, -0.15f, 0.15f);
    }
    stretch_ += ((soft_ ? 1.0f : 0.0f) - stretch_) * minv(1.0f, dt * 14.0f);
    spawnT_ = minv(1.0f, spawnT_ + dt / 0.18f);
    bumpWait_ -= dt;
    beam_ = expDecay(beam_, dt, 0.1f);
    punch_ = expDecay(punch_, dt, 0.09f);
    slamPulse_ = expDecay(slamPulse_, dt, 0.08f);
    floorShock_ = expDecay(floorShock_, dt, 0.35f);
    impactLvl_ = expDecay(impactLvl_, dt, 0.1f);
    const float q = tier_ == 0 ? 0.5f : 1.0f;
    const V3 white(1, 1, 1);
    o = 0;
    for (int i = 0; i < thudN_; ++i) {
        Thud& t = thud_[i];
        t.t += dt;
        // The shudder reaches the floor: glass dust and sparks thrown off the plinth either side.
        if (!t.floorHit && t.t >= float(t.row) * 0.014f) {
            t.floorHit = true;
            if (t.power > 0.3f && t.row > 0) {
                const V3 f(t.px, kFloorY + 0.05f, 0.6f);
                for (int k = 0; k < int(18.0f * t.power * q); ++k) {
                    const float side = rnd() < 0.5f ? -1.0f : 1.0f;
                    addSpark(f + V3(side * (0.5f + 2.0f * rnd()), 0, 0), V3(side * (4.0f + 10.0f * rnd()), 1.0f + 3.0f * rnd(), 1.0f + 2.0f * rnd()),
                             lerp(impactCol_, white, 0.5f) * 3.0f, 0.2f + 0.3f * rnd(), 1.2f);
                }
                for (int k = 0; k < 4; ++k)
                    addPuff(f + V3((rnd() - 0.5f) * 3.0f, 0.1f, 0), V3((rnd() - 0.5f) * 3.0f, 0.4f, 0.3f), impactCol_ * 0.08f, 0.4f, 1.8f, 0.5f);
            }
        }
        if (t.t < 0.6f) thud_[o++] = t;
    }
    thudN_ = o;
    o = 0;
    for (int i = 0; i < shockN_; ++i)
        if ((shock_[i].t += dt) < shock_[i].life) shock_[o++] = shock_[i];
    shockN_ = o;
    o = 0;
    for (int i = 0; i < laserN_; ++i)
        if ((laser_[i].t += dt) < laser_[i].life) laser_[o++] = laser_[i];
    laserN_ = o;
    o = 0;
    for (int i = 0; i < pendN_; ++i) {
        pend_[i].t -= dt;
        if (pend_[i].t <= 0) aftershock(pend_[i]);
        else pend_[o++] = pend_[i];
    }
    pendN_ = o;
    boom_ = expDecay(boom_, dt, 0.15f);
    pillar_ = expDecay(pillar_, dt, 0.15f);
    o = 0;
    for (int i = 0; i < flareN_; ++i)
        if ((flare_[i].t += dt) < flare_[i].life) flare_[o++] = flare_[i];
    flareN_ = o;
    // Firework shells: up under gravity trailing sparks, then a shower, a glitter of embers and a small flash-bang.
    o = 0;
    for (int i = 0; i < shellN_; ++i) {
        Shell s = shell_[i];
        s.v.y -= 9.0f * dt;
        s.p = s.p + s.v * dt;
        s.fuse -= dt;
        if (rnd() < q) addSpark(s.p, s.v * 0.1f + V3((rnd() - 0.5f), (rnd() - 0.5f), 0), s.col * 2.5f, 0.25f + 0.15f * rnd(), 1.0f);
        if (s.fuse > 0) {
            shell_[o++] = s;
            continue;
        }
        for (int k = 0; k < int(40.0f * q); ++k) {
            const float a = rnd() * 6.2832f, sp = 5.0f + 7.0f * rnd();
            addSpark(s.p, V3(std::cos(a) * sp, std::sin(a) * sp, (rnd() - 0.5f) * 3.0f), lerp(s.col, white, rnd() * 0.5f) * (3.0f + 2.0f * rnd()),
                     0.45f + 0.45f * rnd(), 1.2f);
        }
        addEmbers(s.p, V3(0.6f, 0.6f, 0.2f), s.col, int(8.0f * q));
        addFlare(s.p, lerp(s.col, white, 0.5f), 0.9f, 1.0f, 0.1f, 2.0f);
    }
    shellN_ = o;
    // The charge before a burst: light sucked in from all round into the lit rows, the well rumbling, harder by its size.
    if (chargeRows_ > 0 && litMask_) {
        chargeT_ += dt;
        chargeP_ = minv(1.0f, chargeT_ / maxv(0.05f, chargeDur_));
        const float K = float(minv(chargeRows_, 5)), m = float(1 << minv(chargeRows_ - 1, 4));
        float ymin = 99, ymax = -1;
        for (int y = 0; y < kRows; ++y)
            if ((litMask_ >> y) & 1u) ymin = minv(ymin, float(y)), ymax = maxv(ymax, float(y));
        inhaleAcc_ += dt * 30.0f * m * q * (0.3f + chargeP_);
        while (inhaleAcc_ >= 1.0f) {
            inhaleAcc_ -= 1.0f;
            const float a = rnd() * 6.2832f, r = (2.5f + 4.0f * rnd()) * (0.6f + 0.15f * K), life = 0.2f + 0.12f * rnd();
            const V3 target((rnd() - 0.5f) * 8.0f, ymin + rnd() * (ymax - ymin + 1.0f), 0.5f);
            const V3 p = target + V3(std::cos(a) * r, std::sin(a) * r * 0.8f, 0.3f);
            addSpark(p, (target - p) * (1.6f / life), chargeCol_ * (2.0f + 2.5f * chargeP_), life, 0.9f + 0.4f * rnd());
        }
        shakePx = maxv(shakePx, chargeP_ * chargeP_ * 0.6f * K * tune.shakeScale);
        if (rnd() < dt * 30.0f) impulse(V3((rnd() - 0.5f) * 8.0f, (ymin + ymax + 1.0f) * 0.5f, kWallZ), 0.05f * K * chargeP_, 2.0f);
    } else {
        chargeP_ = 0;
        inhaleAcc_ = 0;
    }
    // The falling shard glints: sparks off its edges now and then; in a soft drop it burns, flames streaming off its top.
    if (w.hasActive && showFalling) {
        const sim::ShapeDef& d = sim::shapeDef(w.shape);
        glintAcc_ += dt * 14.0f * q;
        flameAcc_ += soft_ ? dt * 90.0f * q : 0.0f;
        while (glintAcc_ >= 1.0f || flameAcc_ >= 1.0f) {
            const bool flame = flameAcc_ >= 1.0f;
            if (flame) flameAcc_ -= 1.0f;
            else glintAcc_ -= 1.0f;
            const int k = int(rnd() * float(d.count)) % d.count;
            const V3 col = cellColour(sim::Cell{1, w.hue, d.grad[k]});
            const V3 c = cellPos(drawX_ + float(d.x[w.rot][k]), drawY_ + float(d.y[w.rot][k]));
            if (flame)
                addSpark(c + V3((rnd() - 0.5f) * 0.9f, 0.3f + 0.3f * rnd(), 0.4f), V3((rnd() - 0.5f) * 1.2f, 5.0f + 6.0f * rnd(), 0.3f),
                         lerp(col, white, 0.3f * rnd()) * (2.0f + 2.0f * rnd()), 0.15f + 0.15f * rnd(), 1.0f + 0.6f * rnd());
            else
                addSpark(c + V3((rnd() - 0.5f), (rnd() - 0.5f), 0.5f), V3((rnd() - 0.5f) * 1.5f, (rnd() - 0.5f) * 1.5f, 0.5f), lerp(col, white, 0.5f) * 2.5f,
                         0.3f + 0.3f * rnd(), 0.8f);
        }
    } else {
        glintAcc_ = flameAcc_ = 0;
    }
    // A lit row crackles: white sparks running along it until it bursts.
    if (litMask_) {
        int rows = 0;
        for (u32 m = litMask_; m; m &= m - 1) ++rows;
        crackleAcc_ += dt * 45.0f * float(rows) * q * (1.0f + chargeP_ * float(1 << minv(rows - 1, 4)) * 0.5f);
        while (crackleAcc_ >= 1.0f) {
            crackleAcc_ -= 1.0f;
            int pick = int(rnd() * float(rows)) % rows, row = 0;
            for (u32 m = litMask_; m; m &= m - 1, --pick)
                if (pick == 0) {
                    int b = 0;
                    while (!((m >> b) & 1u)) ++b;
                    row = b;
                    break;
                }
            addSpark(V3((rnd() - 0.5f) * 9.0f, float(row) + rnd(), 0.55f), V3((rnd() - 0.5f) * 10.0f, (rnd() - 0.5f) * 3.0f, 0.5f),
                     V3(0.8f, 0.9f, 1.0f) * (3.0f + 3.0f * rnd()), 0.08f + 0.08f * rnd(), 0.9f);
        }
    } else {
        crackleAcc_ = 0;
    }
    // Danger: the top line drips sparks in its colour.
    if (w.danger) {
        dripAcc_ += dt * (w.danger == 2 ? 30.0f : 12.0f) * q;
        while (dripAcc_ >= 1.0f) {
            dripAcc_ -= 1.0f;
            addSpark(V3((rnd() - 0.5f) * 9.0f, float(sim::kH), 0.55f), V3((rnd() - 0.5f) * 0.6f, -1.0f - 3.0f * rnd(), 0.2f),
                     design::kDanger * (2.0f + 2.0f * rnd()), 0.4f + 0.4f * rnd(), 1.0f);
        }
    } else {
        dripAcc_ = 0;
    }
    o = 0;
    for (int i = 0; i < ghostN_; ++i)
        if ((ghost_[i].t += dt) < 0.16f) ghost_[o++] = ghost_[i];
    ghostN_ = o;
    o = 0;
    for (int i = 0; i < trailN_; ++i)
        if ((trail_[i].t += dt) < 0.24f) trail_[o++] = trail_[i];
    trailN_ = o;
    o = 0;
    for (int i = 0; i < swirlN_; ++i)
        if ((swirl_[i].t += dt) < 0.2f) swirl_[o++] = swirl_[i];
    swirlN_ = o;
    o = 0;
    for (int i = 0; i < puffN_; ++i) {
        Puff p = puff_[i];
        if ((p.age += dt) >= p.life) continue;
        p.v = p.v * (1.0f - minv(1.0f, 2.2f * dt));
        p.p = p.p + p.v * dt;
        puff_[o++] = p;
    }
    puffN_ = o;
    if (outT_ >= 0) outT_ += dt;
    if (emptyT_ >= 0 && (emptyT_ += dt) > 1.2f) emptyT_ = -1;
    if (fade_ < 1.0f) {
        // Two seconds of cross-fade toward the new Track's palette.
        const float k = minv(1.0f, dt / maxv(0.02f, 2.0f * (1.0f - fade_)));
        fade_ = minv(1.0f, fade_ + dt / 2.0f);
        for (int i = 0; i < 3; ++i) hue_[i] = lerp(hue_[i], toHue_[i], k), partner_[i] = lerp(partner_[i], toPartner_[i], k);
        accent_ = lerp(accent_, toAccent_, k);
        grid_ = lerp(grid_, toGrid_, k);
        gridHot_ = lerp(gridHot_, toGridHot_, k);
        bg0_ = lerp(bg0_, toBg0_, k);
        bg1_ = lerp(bg1_, toBg1_, k);
    }
    const float wantBuild = w.section == sim::Build ? 1.0f : 0.0f;
    buildAmount += (wantBuild - buildAmount) * minv(1.0f, dt * 2.0f);

    // The falling shard slides to the rules' cell in about three frames.
    if (w.hasActive) {
        const int id = w.shardsDealt * 16 + w.shape;
        if (id != drawShard_) {
            drawShard_ = id;
            drawX_ = float(w.ax);
            drawY_ = float(w.ay);
        }
        const float k = 1.0f - std::exp(-dt * 38.0f);
        drawX_ += (float(w.ax) - drawX_) * k;
        drawY_ += (float(w.ay) - drawY_) * k;
    }
    if (trackDef(track_).feature == 4 && rnd() < dt * 18.0f) {
        const V3 p((rnd() - 0.5f) * 14.0f, kFloorY + 0.1f, -1.0f + rnd() * 2.2f);
        addSpark(p, V3((rnd() - 0.5f) * 0.6f, 1.2f + rnd() * 1.8f, 0), V3(1.0f, 0.38f, 0.08f) * (1.5f + 2.0f * rnd()), 2.5f + rnd() * 2.0f,
                 1.1f);
    }
    for (int i = 0; i < 160; ++i) {
        moteY_[i] += dt * (0.010f + 0.02f * moteS_[i]);
        moteX_[i] += dt * 0.02f * std::sin(time * 0.3f + float(i));
        if (moteY_[i] > 1.0f) moteY_[i] -= 1.0f;
        if (moteX_[i] > 1.0f) moteX_[i] -= 2.0f;
        if (moteX_[i] < -1.0f) moteX_[i] += 2.0f;
    }
}

bool View::project(V3 p, V2& out) const { return cam.project(p, out.x, out.y); }

void View::buildCells(const sim::World& w, float alpha) {
    (void)alpha;
    const float rest = tune.restCore, fallCore = tune.fallCore;
    // Falls: each moved piece is drawn above its place, coming down with gravity and a small bounce.
    auto fallOffset = [&](u16 piece) {
        for (int i = 0; i < fallN_; ++i) {
            if (fall_[i].piece != piece) continue;
            const float t = fall_[i].t, rows = fall_[i].rows;
            const float d = rows - 0.5f * 1000.0f * t * t;
            if (d > 0) return d;
            const float tl = t - std::sqrt(2.0f * rows / 1000.0f);
            return tl < 0.09f ? 0.08f * std::sin(3.14159f * tl / 0.09f) : 0.0f;
        }
        return 0.0f;
    };
    auto flashOf = [&](u16 piece) {
        for (int i = 0; i < flashN_; ++i)
            if (flash_[i].piece == piece) return 1.0f - flash_[i].t / 0.3f;
        return 0.0f;
    };
    const float litT = litMask_ ? clampv(float(w.tick - litFrom_) / float(maxv(1, litTo_ - litFrom_)), 0.0f, 1.0f) : 0.0f;
    const float bar = 240.0f / float(sim::trackBpm(track_));
    const auto& G = w.grid;
    auto same = [&](int x, int y, u16 p) { return x >= 0 && x < kW && y >= 0 && y < kRows && G[y][x].piece == p; };
    auto taken = [&](int x, int y) { return x < 0 || x >= kW || y < 0 || (y < kRows && G[y][x].piece != 0); };
    for (int y = 0; y < kRows; ++y)
        for (int x = 0; x < kW; ++x) {
            const sim::Cell& c = G[y][x];
            if (!c.piece || wd.cellCount >= WorldDraw::kMaxCells) continue;
            const V3 col = cellColour(c);
            // The colour's step to the next cell of the same piece, so the gradient runs on inside the glass.
            V3 gx(0, 0, 0), gy(0, 0, 0);
            if (same(x + 1, y, c.piece)) gx = cellColour(G[y][x + 1]) - col;
            else if (same(x - 1, y, c.piece)) gx = col - cellColour(G[y][x - 1]);
            if (same(x, y + 1, c.piece)) gy = cellColour(G[y + 1][x]) - col;
            else if (same(x, y - 1, c.piece)) gy = col - cellColour(G[y - 1][x]);
            const bool axisY = dot(gy, gy) > dot(gx, gx);
            const V3 grad = axisY ? gy : gx;
            int fused = 0, nb = 0;
            if (same(x + 1, y, c.piece)) fused |= 1;
            if (same(x - 1, y, c.piece)) fused |= 2;
            if (same(x, y + 1, c.piece)) fused |= 4;
            if (same(x, y - 1, c.piece)) fused |= 8;
            if (taken(x + 1, y)) nb |= 1;
            if (taken(x - 1, y)) nb |= 2;
            if (taken(x, y + 1)) nb |= 4;
            if (taken(x, y - 1)) nb |= 8;
            const bool lit = (litMask_ >> y) & 1u;
            const float fl = flashOf(c.piece);
            float core = rest + (fallCore - rest) * fl * fl;
            if (lit) core = tune.litCore + 2.0f * litT;
            if (outT_ >= 0) core *= 1.0f - clampv((outT_ - (1.0f - float(y) / float(kRows)) * bar * 0.85f) / (bar * 0.15f), 0.0f, 1.0f);
            const float dy = fallOffset(c.piece);
            // Landings: the landed piece squashes about its foot and springs back, white-hot after a SLAM; the cells under it
            // shudder down, the wave running to the floor, weaker away from the impact's column.
            float ox = 0, oy = 0, sqx = 0, sqy = 0, heat = 0, rim = fl;
            for (int i = 0; i < thudN_; ++i) {
                const Thud& t = thud_[i];
                if (c.piece == t.piece) {
                    const float s = minv(t.power, 1.3f) * std::exp(-t.t / 0.07f) * std::cos(t.t * 40.0f);
                    const float ky = -0.30f * s, kx = 0.18f * s;
                    ox += (float(x) - 4.0f - t.px) * kx;
                    oy += (float(y) + 0.5f - t.py) * ky;
                    sqx += kx;
                    sqy += ky;
                    if (t.power > 0.3f) {
                        const float e = std::exp(-t.t / 0.12f);
                        heat = maxv(heat, 0.7f * e * (reduceFlashing ? 0.5f : 1.0f));
                        core += 4.0f * minv(t.power, 1.25f) * e;
                    }
                } else if (y < t.row) {
                    const float tt = t.t - float(t.row - y) * 0.014f;
                    if (tt > 0) {
                        const float fall = std::exp(-std::fabs(float(x) - 4.0f - t.px) * 0.4f) * std::exp(-tt / 0.07f);
                        const float e = minv(t.power, 2.0f) * fall, el = minv(t.power, 1.25f) * fall;
                        oy -= 0.10f * e * std::sin(tt * 42.0f);
                        rim = maxv(rim, 0.6f * el);
                        core += 3.0f * el * (t.power > 0.3f ? 1.0f : 0.3f);  // a wave of light down through the stack
                    }
                }
            }
            if (lit && chargeRows_ > 0) {
                // The charge: the lit rows heat to white, harder the bigger the burst coming.
                const float K = float(minv(chargeRows_, 5));
                heat = maxv(heat, chargeP_ * chargeP_ * minv(0.5f, 0.14f * K) * (reduceFlashing ? 0.5f : 1.0f));
                core += 0.7f * chargeP_ * (K - 1.0f);
                ox += (rnd() - 0.5f) * 0.03f * chargeP_ * K;  // trembling
                oy += (rnd() - 0.5f) * 0.03f * chargeP_ * K;
            }
            CellInst& ci = wd.cells[wd.cellCount++];
            const V3 p = cellPos(float(x) + ox, float(y) + dy + oy);
            ci = {p.x, p.y, p.z, 1.0f, col.x, col.y, col.z, core, grad.x, grad.y, grad.z, axisY ? 1.0f : 0.0f, float(fused), float(nb),
                  rim, lit ? 0.35f + 0.65f * litT : 0.0f, 0.0f, sqx, sqy, heat};
        }
    // The falling shard: full light, drawn where it slides, turned by its turn's spring and its lean, stretched by the soft
    // drop, grown in on arrival (all about the middle of its box).
    if (w.hasActive && showFalling) {
        const sim::ShapeDef& d = sim::shapeDef(w.shape);
        float px, py;
        shardPivot(w, px, py);
        const float half = float(d.box - 1) * 0.5f;
        const float ang = spin_ + lean_, ca = std::cos(ang), sa = std::sin(ang);
        const float u = spawnT_ - 1.0f, grow = 0.5f + 0.5f * (1.0f + 2.70158f * u * u * u + 1.70158f * u * u);  // ease out, overshooting
        const float kx = -0.07f * stretch_, ky = 0.12f * stretch_;
        const float born = 1.0f - spawnT_;
        for (int k = 0; k < d.count && wd.cellCount < WorldDraw::kMaxCells; ++k) {
            const int cx = d.x[w.rot][k], cy = d.y[w.rot][k];
            const sim::Cell c{1, w.hue, d.grad[k]};
            const V3 col = cellColour(c);
            int fused = 0;
            V3 gx(0, 0, 0), gy(0, 0, 0);
            for (int j = 0; j < d.count; ++j) {
                const int ox = d.x[w.rot][j] - cx, oy = d.y[w.rot][j] - cy;
                const V3 cj = cellColour(sim::Cell{1, w.hue, d.grad[j]});
                if (ox == 1 && oy == 0) fused |= 1, gx = cj - col;
                if (ox == -1 && oy == 0) fused |= 2;
                if (ox == 0 && oy == 1) fused |= 4, gy = cj - col;
                if (ox == 0 && oy == -1) fused |= 8;
            }
            const bool axisY = dot(gy, gy) > dot(gx, gx);
            const V3 grad = axisY ? gy : gx;
            const float rx = (float(cx) - half) * (1.0f + kx) * grow, ry = (float(cy) - half) * (1.0f + ky) * grow;
            const V3 p(px + ca * rx - sa * ry, py + sa * rx + ca * ry, 0.0f);
            wd.cells[wd.cellCount++] = {p.x, p.y, p.z, grow, col.x, col.y, col.z, fallCore + 0.8f * stretch_ + 2.0f * born, grad.x, grad.y,
                                        grad.z, axisY ? 1.0f : 0.0f, float(fused), 0.0f, 0.8f * born, 0.0f, ang, kx, ky, 0.5f * born};
        }
    }
    // The HUD's minis: small unlit glass shards in the scene under the KEEP slot and the coming ones.
    for (int m = 0; m < miniCount; ++m) {
        const Mini& mi = minis[m];
        if (mi.shape < 0) continue;
        const sim::ShapeDef& d = sim::shapeDef(mi.shape);
        // Centre the shard's cells on (sx, sy); its size in world units from the pixel size at the cells' depth.
        float minx = 9, maxx = -1, miny = 9, maxy = -1;
        for (int k = 0; k < d.count; ++k) {
            minx = minv(minx, float(d.x[0][k])), maxx = maxv(maxx, float(d.x[0][k]));
            miny = minv(miny, float(d.y[0][k])), maxy = maxv(maxy, float(d.y[0][k]));
        }
        float depth = 1;
        float tx, ty;
        cam.project(V3(0, cam.target.y, 0), tx, ty, &depth);
        const float s = mi.cellPx / cam.pixelsPerUnit(depth);
        const V3 c0 = cam.unproject(mi.sx, mi.sy, 0.0f);
        for (int k = 0; k < d.count && wd.cellCount < WorldDraw::kMaxCells; ++k) {
            const V3 col = cellColour(sim::Cell{1, u8(mi.hue), d.grad[k]});
            int fused = 0;
            for (int j = 0; j < d.count; ++j) {
                const int ox = d.x[0][j] - d.x[0][k], oy = d.y[0][j] - d.y[0][k];
                if (ox == 1 && oy == 0) fused |= 1;
                if (ox == -1 && oy == 0) fused |= 2;
                if (ox == 0 && oy == 1) fused |= 4;
                if (ox == 0 && oy == -1) fused |= 8;
            }
            const V3 p = c0 + V3(float(d.x[0][k]) - (minx + maxx) * 0.5f, float(d.y[0][k]) - (miny + maxy) * 0.5f, 0) * s;
            wd.cells[wd.cellCount++] = {p.x, p.y, p.z, s, col.x, col.y, col.z, rest * mi.dim, 0, 0, 0, 0, float(fused), 0, 0, 0};
        }
    }
}

void View::buildLightGrid(const sim::World& w) {
    // Every core lights the glass, the wall and the floor near it in its own colour (TECH_SPEC 5.5).
    static float rgb[kGridH][kGridW][4];
    std::memset(rgb, 0, sizeof rgb);
    auto add = [&](float wx, float wy, V3 c, float occ) {
        const int tx = int((wx - kGridX0) / kGridSpanX * float(kGridW));
        const int ty = int((wy - kGridY0) / kGridSpanY * float(kGridH));
        for (int j = ty - 1; j <= ty; ++j)
            for (int i = tx - 1; i <= tx; ++i) {
                if (i < 0 || i >= kGridW || j < 0 || j >= kGridH) continue;
                rgb[j][i][0] += c.x;
                rgb[j][i][1] += c.y;
                rgb[j][i][2] += c.z;
                rgb[j][i][3] += occ;
            }
    };
    for (int i = 0; i < wd.cellCount; ++i) {
        const CellInst& c = wd.cells[i];
        if (c.scale < 0.99f) continue;  // the minis light nothing
        const float k = 0.25f * c.core * (1.0f + 1.5f * c.lit);
        add(c.x + 0.25f, c.y + 0.25f, V3(c.r, c.g, c.b) * k, 0.25f);
    }
    // A burst lights the vault for a moment in its colour, strongest near its row.
    if (burstFlash > 0.01f && !reduceFlashing) {
        for (int j = 0; j < kGridH; ++j) {
            const float wy = kGridY0 + (float(j) + 0.5f) * kGridSpanY / float(kGridH);
            const float near = std::exp(-(wy - flashRow_) * (wy - flashRow_) / 18.0f);
            const V3 b = lerp(flashCol_, V3(1, 1, 1), 0.4f) * (burstFlash * (0.15f + 0.6f * near));
            for (int i = 0; i < kGridW; ++i) {
                rgb[j][i][0] += b.x;
                rgb[j][i][1] += b.y;
                rgb[j][i][2] += b.z;
            }
        }
    }
    // The charge gathers light along the lit rows.
    if (chargeRows_ > 0 && chargeP_ > 0.01f) {
        const float lvl = chargeP_ * 0.18f * float(minv(chargeRows_, 5)) * (reduceFlashing ? 0.5f : 1.0f);
        for (int j = 0; j < kGridH; ++j) {
            const float wy = kGridY0 + (float(j) + 0.5f) * kGridSpanY / float(kGridH);
            float k = 0;
            for (int y = 0; y < kRows; ++y)
                if ((litMask_ >> y) & 1u) k += std::exp(-(wy - float(y) - 0.5f) * (wy - float(y) - 0.5f) / 1.5f);
            if (k < 0.01f) continue;
            const V3 b = chargeCol_ * (lvl * minv(k, 1.5f));
            for (int i = 0; i < kGridW; ++i) {
                rgb[j][i][0] += b.x;
                rgb[j][i][1] += b.y;
                rgb[j][i][2] += b.z;
            }
        }
    }
    // A landing lights the glass and the wall round it for a moment.
    if (impactLvl_ > 0.02f) {
        const float lvl = impactLvl_ * (reduceFlashing ? 0.5f : 1.0f);
        for (int j = 0; j < kGridH; ++j)
            for (int i = 0; i < kGridW; ++i) {
                const float wx = kGridX0 + (float(i) + 0.5f) * kGridSpanX / float(kGridW) - impactP_.x;
                const float wy = kGridY0 + (float(j) + 0.5f) * kGridSpanY / float(kGridH) - impactP_.y;
                const float k = lvl * std::exp(-(wx * wx + wy * wy) / 3.0f);
                if (k < 0.002f) continue;
                rgb[j][i][0] += impactCol_.x * k;
                rgb[j][i][1] += impactCol_.y * k;
                rgb[j][i][2] += impactCol_.z * k;
            }
    }
    (void)w;
    // Blur [1 4 6 4 1] / 16, twice across and twice down.
    static float tmp[kGridH][kGridW][4];
    for (int pass = 0; pass < 2; ++pass) {
        for (int j = 0; j < kGridH; ++j)
            for (int i = 0; i < kGridW; ++i)
                for (int ch = 0; ch < 4; ++ch) {
                    float s = 0;
                    const float wgt[5] = {1, 4, 6, 4, 1};
                    for (int k = -2; k <= 2; ++k) s += wgt[k + 2] * rgb[j][clampv(i + k, 0, kGridW - 1)][ch];
                    tmp[j][i][ch] = s / 16.0f;
                }
        for (int j = 0; j < kGridH; ++j)
            for (int i = 0; i < kGridW; ++i)
                for (int ch = 0; ch < 4; ++ch) {
                    float s = 0;
                    const float wgt[5] = {1, 4, 6, 4, 1};
                    for (int k = -2; k <= 2; ++k) s += wgt[k + 2] * tmp[clampv(j + k, 0, kGridH - 1)][i][ch];
                    rgb[j][i][ch] = s / 16.0f;
                }
    }
    for (int j = 0; j < kGridH; ++j)
        for (int i = 0; i < kGridW; ++i)
            for (int ch = 0; ch < 4; ++ch) wd.grid[(j * kGridW + i) * 4 + ch] = ch == 3 ? minv(1.0f, rgb[j][i][3] * 2.0f) : rgb[j][i][ch];
}

void View::buildLattice() {
    // The wall's lattice: one line a cell, at rest the palette's grid at 0.30, heating toward gridHot where it is pushed.
    const float rf = refPx() * tune.latticeLevel;
    V2 sp[kLatH][kLatW];
    float heat[kLatH][kLatW];
    for (int j = 0; j < kLatH; ++j)
        for (int i = 0; i < kLatW; ++i) {
            const V3 off = latOff_[j][i];
            const V3 p(-4.5f + float(i) + off.x * 0.4f, float(j) + off.y * 0.4f, kWallZ + 0.01f + off.z * 0.3f);
            project(p, sp[j][i]);
            heat[j][i] = minv(1.0f, length(off) * 2.2f);
        }
    auto colourAt = [&](int i, int j) {
        const float h = heat[j][i];
        const float lvl = 0.30f + 0.85f * h;
        const V3 c = lerp(grid_, gridHot_, minv(1.0f, h * 1.4f));
        // The light grid's colour near a core warms the line (sampled at the node).
        const int tx = clampv(int((-4.5f + float(i) - kGridX0) / kGridSpanX * float(kGridW)), 0, kGridW - 1);
        const int ty = clampv(int((float(j) - kGridY0) / kGridSpanY * float(kGridH)), 0, kGridH - 1);
        const float* g = &wd.grid[(ty * kGridW + tx) * 4];
        return c * lvl + V3(g[0], g[1], g[2]) * 0.12f;
    };
    const float hw = 0.55f * rf;
    for (int j = 0; j < kLatH; ++j)
        for (int i = 0; i < kLatW; ++i) {
            if (i + 1 < kLatW) wd.wallLines.line(sp[j][i], sp[j][i + 1], hw, colourAt(i, j), colourAt(i + 1, j), 0);
            if (j + 1 < kLatH) wd.wallLines.line(sp[j][i], sp[j + 1][i], hw, colourAt(i, j), colourAt(i, j + 1), 0);
        }
    for (int i = 0; i < poolN_; ++i) {
        const Pool& p = pool_[i];
        V2 s;
        if (!project(p.p, s)) continue;
        const float f = 1.0f - p.age / p.life;
        float depth = 1, tx, ty;
        cam.project(p.p, tx, ty, &depth);
        wd.wallGlows.glow(s, p.radius * cam.pixelsPerUnit(depth) * (0.8f + 0.4f * (1.0f - f)), p.col * (0.35f * f * f));
    }
}

void View::buildHall() {
    // The hall's far lights: soft discs either side of the well and high behind it, out of focus (GAME_DESIGN 8.2).
    u32 seed = 0x9E3779B9u * u32(track_);
    auto r = [&]() {
        seed = seed * 1664525u + 1013904223u;
        return float(seed >> 8) * (1.0f / 16777216.0f);
    };
    const float W = float(w_), H = float(h_);
    V2 l, rr;
    project(V3(-6.0f, 9.0f, 0), l);
    project(V3(6.0f, 9.0f, 0), rr);
    for (int k = 0; k < 44; ++k) {
        float x = r() * W;
        const float y = r() * H * 0.86f;
        if (x > l.x && x < rr.x) x = r() < 0.5f ? l.x - r() * l.x : rr.x + r() * (W - rr.x);
        const int which = int(r() * 4.0f);
        const V3 col = which == 0 ? accent_ : which == 1 ? hue_[1] : which == 2 ? partner_[2] : gridHot_;
        const float rad = (6.0f + r() * 18.0f) * refPx() * (wide ? 1.4f : 1.0f);
        const float tw = 0.7f + 0.3f * std::sin(time * (0.3f + r()) + float(k));
        wd.hallGlows.glow({x, y}, rad * 1.6f, col * ((0.35f + 0.65f * r()) * (wide ? 3.2f : 5.0f) * tw));
    }
}

void View::buildLines(const sim::World& w) {
    const float rf = refPx();
    // Sparks: streaks as long as they travel in a moment, fading.
    for (int i = 0; i < sparkN_; ++i) {
        const Spark& s = spark_[i];
        const float f = 1.0f - s.age / s.life;
        V2 a, b;
        if (!project(s.p, a) || !project(s.p - s.v * 0.035f, b)) continue;
        V3 c = s.col * (f * f);
        if (s.life > 2.4f) c = c * (0.55f + 0.45f * std::sin(time * 11.0f + s.life * 40.0f));  // embers twinkle (a phase each)
        lines.line(b, a, s.width * 0.5f * rf, c * 0.25f, c, 0);
    }
    // Shock rings along a burst's row: an ellipse in front of the well, growing and fading.
    for (int i = 0; i < ringN_; ++i) {
        const Ring& g = ring_[i];
        if (g.age < 0) continue;  // waiting
        const float u = g.age / g.life;
        const float rad = g.r0 + (g.r1 - g.r0) * (1.0f - (1.0f - u) * (1.0f - u));
        const V3 c = lerp(g.col, V3(1, 1, 1), 0.4f) * (1.4f * (1.0f - u) * (1.0f - u));
        V2 prev;
        bool havePrev = false;
        for (int k = 0; k <= 40; ++k) {
            const float a = float(k) / 40.0f * 6.2832f;
            const V3 p = g.c + V3(std::cos(a) * rad, std::sin(a) * rad * g.flat, 0.55f);
            V2 s;
            if (!project(p, s)) continue;
            if (havePrev) lines.line(prev, s, 0.8f * rf, c, c, kCapFlatStart | kCapFlatEnd);
            prev = s;
            havePrev = true;
        }
    }
    // The empty well: a white ring rising from the floor to the oculus.
    if (emptyT_ >= 0) {
        const float u = emptyT_ / 1.2f, e = 1.0f - (1.0f - u) * (1.0f - u);
        const float y = kFloorY + (kWellH + 2.0f) * e;
        const V3 c = V3(1, 1, 1) * (2.2f * (1.0f - u));
        V2 prev;
        bool havePrev = false;
        for (int k = 0; k <= 48; ++k) {
            const float a = float(k) / 48.0f * 6.2832f;
            V2 s;
            if (!project(V3(std::cos(a) * (kWellHalfW + 0.3f), y, std::sin(a) * 1.0f), s)) continue;
            if (havePrev) lines.line(prev, s, 1.6f * rf, c, c, kCapFlatStart | kCapFlatEnd);
            prev = s;
            havePrev = true;
        }
    }
    // The landing light: the outline of where the shard will rest, and a faint curtain down to it.
    if (w.hasActive && showFalling && w.landY != w.ay) {
        const sim::ShapeDef& d = sim::shapeDef(w.shape);
        const V3 col = lerp(cellColour(sim::Cell{1, w.hue, 128}), V3(1, 1, 1), 0.4f) * 1.3f;
        for (int k = 0; k < d.count; ++k) {
            const int cx = w.ax + d.x[w.rot][k], cy = w.landY + d.y[w.rot][k];
            auto has = [&](int x, int y) {
                for (int j = 0; j < d.count; ++j)
                    if (w.ax + d.x[w.rot][j] == x && w.landY + d.y[w.rot][j] == y) return true;
                return false;
            };
            const float x0 = float(cx) - 4.5f + 0.04f, x1 = float(cx) - 3.5f - 0.04f, y0 = float(cy) + 0.04f, y1 = float(cy) + 0.96f;
            const float z = 0.52f;
            const V3 e[4][2] = {{{x0, y1, z}, {x1, y1, z}}, {{x0, y0, z}, {x1, y0, z}}, {{x0, y0, z}, {x0, y1, z}}, {{x1, y0, z}, {x1, y1, z}}};
            const bool open[4] = {!has(cx, cy + 1), !has(cx, cy - 1), !has(cx - 1, cy), !has(cx + 1, cy)};
            for (int s = 0; s < 4; ++s) {
                if (!open[s]) continue;
                V2 a, b;
                if (project(e[s][0], a) && project(e[s][1], b)) lines.line(a, b, 0.75f * rf, col, col);
            }
        }
        // The curtain: a few faint vertical lines from the shard's foot to the landing.
        for (int k = 0; k < d.count; ++k) {
            const float cx = drawX_ + float(d.x[w.rot][k]) - 4.0f;
            const float top = drawY_ + float(d.y[w.rot][k]), bot = float(w.landY + d.y[w.rot][k]) + 1.0f;
            if (top <= bot) continue;
            V2 a, b;
            if (project(V3(cx, top, 0.5f), a) && project(V3(cx, bot, 0.5f), b)) lines.line(a, b, 3.0f * rf, col * 0.05f, col * 0.012f, 0, 12.0f);
        }
    }
    // A SLAM's path: a wide streak of the piece's colour a column with a white core, collapsing down onto it.
    for (int i = 0; i < trailN_; ++i) {
        const Trail& t = trail_[i];
        const float u = t.t / 0.24f, f = 1.0f - u, len = t.fallen * f * f;
        for (int k = 0; k < t.n; ++k) {
            V2 a, b;
            const V3 bot(t.x[k], t.top[k] - 0.2f, 0.5f), top(t.x[k], t.top[k] + len, 0.5f);
            if (!project(bot, a) || !project(top, b)) continue;
            const float ppu = ppuAt(bot);
            lines.line(a, b, 0.45f * ppu, t.col[k] * (1.6f * f), t.col[k] * (0.08f * f), kCapFlatStart, 8.0f);
            lines.line(a, b, 0.07f * ppu, V3(1, 1, 1) * (2.6f * f), V3(1, 1, 1) * (0.15f * f), kCapFlatStart);
        }
    }
    // The charge of a burst of two rows or more: lightning jumping along the rows.
    if (chargeRows_ >= 2 && chargeP_ > 0) {
        const float K = float(minv(chargeRows_, 5));
        float ymin = 99, ymax = -1;
        for (int y = 0; y < kRows; ++y)
            if ((litMask_ >> y) & 1u) ymin = minv(ymin, float(y)), ymax = maxv(ymax, float(y));
        const float hw = 0.07f * ppuAt(V3(0, (ymin + ymax + 1.0f) * 0.5f, 0.55f));
        const int arcs = int(1.0f + chargeP_ * K * 1.5f);
        const V3 arcCol = V3(0.75f, 0.88f, 1.0f) * (2.5f + 4.0f * chargeP_) * (reduceFlashing ? 0.5f : 1.0f);
        for (int a = 0; a < arcs; ++a) {
            V3 p0((rnd() - 0.5f) * 8.5f, ymin + rnd() * (ymax - ymin + 1.0f), 0.6f);
            const V3 p1((rnd() - 0.5f) * 8.5f, ymin + rnd() * (ymax - ymin + 1.0f), 0.6f);
            V2 prev;
            bool hp = project(p0, prev);
            for (int j = 1; j <= 8; ++j) {
                const float t = float(j) / 8.0f;
                const V3 p = lerp(p0, p1, t) + (j < 8 ? V3((rnd() - 0.5f) * 0.5f, (rnd() - 0.5f) * 0.6f, 0) : V3(0, 0, 0));
                V2 s;
                if (!project(p, s)) continue;
                if (hp) lines.line(prev, s, hw * 0.7f, arcCol, arcCol, 0, 3.0f);
                prev = s;
                hp = true;
            }
        }
    }
    // A big burst's pillar of light up the well, widening as it fades.
    if (pillar_ > 0.02f) {
        V2 a, b;
        const V3 lo(0, kFloorY, 0.6f), hi(0, kWellH, 0.6f);
        if (project(lo, a) && project(hi, b)) {
            const float ppu = ppuAt(V3(0, boomY_, 0.6f)), f = pillar_ * pillar_ * (reduceFlashing ? 0.5f : 1.0f);
            lines.line(a, b, (0.4f + 1.6f * (1.0f - pillar_)) * ppu, boomCol_ * (0.4f * f), boomCol_ * (0.4f * f), 0, 24.0f);
            lines.line(a, b, 0.12f * ppu, V3(1, 1, 1) * (4.0f * f), V3(1, 1, 1) * (4.0f * f));
        }
    }
    // A hard SLAM's cracks: each segment shows as the crack reaches it, a white glint when new (the snap), then a hairline in a faint cold glow.
    if (crackT_ >= 0 && crackN_ > 0) {
        const float u = crackT_ / crackLife_, f = (1.0f - u) * (reduceFlashing ? 0.5f : 1.0f);
        const float ppu = ppuAt(crack_[0].a);
        for (int i = 0; i < crackN_; ++i) {
            const CrackSeg& s = crack_[i];
            if (crackT_ < s.at) continue;
            V2 a, b;
            if (!project(s.a, a) || !project(s.b, b)) continue;
            const float fresh = std::exp(-(crackT_ - s.at) / 0.06f);
            lines.line(a, b, 0.06f * ppu, crackCol_ * (0.35f * f), crackCol_ * (0.35f * f), 0, 4.0f);
            lines.line(a, b, 0.022f * ppu, V3(1, 1, 1) * ((1.2f + 5.0f * fresh) * f), V3(1, 1, 1) * ((1.2f + 5.0f * fresh) * f));
        }
    }
    // Flash-bangs: a white-hot soft light, swelling a little as it dies, with a lens streak across it.
    for (int i = 0; i < flareN_; ++i) {
        const Flare& f = flare_[i];
        const float u = f.t / f.life, k = (1.0f - u) * (1.0f - u) * f.level;
        V2 s, a, b;
        if (!project(f.p, s)) continue;
        const float ppu = ppuAt(f.p);
        glows.glow(s, f.radius * (0.7f + 0.5f * u) * ppu, f.col * (0.5f * k));
        glows.glow(s, f.radius * 0.3f * ppu, V3(1, 1, 1) * (k * 1.5f));
        if (project(f.p - V3(f.streak, 0, 0), a) && project(f.p + V3(f.streak, 0, 0), b)) {
            lines.line(s, a, 0.10f * ppu, f.col * (1.4f * k), f.col * 0.0f, 0, 6.0f);
            lines.line(s, b, 0.10f * ppu, f.col * (1.4f * k), f.col * 0.0f, 0, 6.0f);
        }
    }
    // Bursts' blades: a bright line along the row, opening from the middle out past the walls, thinning and fading.
    for (int i = 0; i < laserN_; ++i) {
        const Laser& l = laser_[i];
        const float u = l.t / l.life, open = 1.0f - (1.0f - minv(1.0f, u * 3.0f)) * (1.0f - minv(1.0f, u * 3.0f));
        const float f = (1.0f - u) * (1.0f - u) * (reduceFlashing ? 0.5f : 1.0f);
        const float half = (kWellHalfW + 2.5f) * open;
        V2 a, m, b;
        const V3 mid(0, l.y, 0.6f);
        if (!project(V3(-half, l.y, 0.6f), a) || !project(mid, m) || !project(V3(half, l.y, 0.6f), b)) continue;
        const float ppu = ppuAt(mid);
        // (Rows burst together lie side by side: each blade a little dimmer, so the band they make isn't a wall of light.)
        const float wd = (0.5f * (1.0f - u) + 0.05f) * ppu, g = f / (0.4f + 0.6f * l.size);
        lines.line(m, a, wd, l.col * (2.0f * g), l.col * (0.2f * g), 0, 10.0f);
        lines.line(m, b, wd, l.col * (2.0f * g), l.col * (0.2f * g), 0, 10.0f);
        lines.line(a, b, 0.06f * ppu, V3(1, 1, 1) * (3.5f * f), V3(1, 1, 1) * (3.5f * f));
    }
    // Moves' afterimages: each cell smeared from where it was drawn to where it is.
    if (w.hasActive && showFalling) {
        const sim::ShapeDef& d = sim::shapeDef(w.shape);
        for (int i = 0; i < ghostN_; ++i) {
            const Ghost& g = ghost_[i];
            if (g.shape != w.shape) continue;
            const float f = (1.0f - g.t / 0.16f) * (1.0f - g.t / 0.16f);
            for (int k = 0; k < d.count; ++k) {
                V2 a, b;
                const V3 from = cellPos(g.x + float(d.x[g.rot][k]), g.y + float(d.y[g.rot][k]));
                const V3 to = cellPos(drawX_ + float(d.x[w.rot][k]), drawY_ + float(d.y[w.rot][k]));
                if (!project(from, a) || !project(to, b)) continue;
                const V3 c = cellColour(sim::Cell{1, g.hue, d.grad[k]});
                lines.line(a, b, 0.42f * ppuAt(from), c * (0.45f * f), c * (1.1f * f), kCapFlatStart | kCapFlatEnd, 6.0f);
            }
        }
    }
    // Turns' swirls: two arcs round the shard's middle, brightest at their heads, sweeping the way it turned.
    for (int i = 0; i < swirlN_; ++i) {
        const Swirl& s = swirl_[i];
        const float u = s.t / 0.2f, f = 2.0f * (1.0f - u) * (1.0f - u);
        const float head = 0.785f + s.dir * kPi * 0.6f * (1.0f - (1.0f - u) * (1.0f - u)), r = s.radius * (1.0f + 0.15f * u);
        const float hw = 0.08f * ppuAt(s.c);
        for (int arc = 0; arc < 2; ++arc) {
            V2 prev;
            bool hp = false;
            for (int j = 0; j <= 10; ++j) {
                const float a = head + float(arc) * kPi - s.dir * 2.2f * (1.0f - float(j) / 10.0f);
                V2 p;
                if (!project(s.c + V3(std::cos(a) * r, std::sin(a) * r, 0), p)) continue;
                if (hp) lines.line(prev, p, hw, s.col * (f * float(j - 1) / 10.0f), s.col * (f * float(j) / 10.0f));
                prev = p;
                hp = true;
            }
        }
    }
    // The arrival's beam down from the oculus.
    if (beam_ > 0.02f) {
        V2 a, b;
        if (project(V3(beamP_.x, kWellH + 1.5f, 0.5f), a) && project(beamP_, b))
            lines.line(a, b, 0.9f * beam_ * ppuAt(beamP_), beamCol_ * (0.05f * beam_), beamCol_ * (0.6f * beam_), 0, 10.0f);
    }
    // The landing's flash: a soft light at the contact, gone in a tenth of a second.
    if (impactLvl_ > 0.05f) {
        V2 s;
        const V3 p = impactP_ + V3(0, 0, 0.6f);
        if (project(p, s)) glows.glow(s, 2.6f * ppuAt(p), impactCol_ * (0.3f * impactLvl_ * (reduceFlashing ? 0.5f : 1.0f)));
    }
    // Glass dust: soft lights growing and fading.
    for (int i = 0; i < puffN_; ++i) {
        const Puff& p = puff_[i];
        const float u = p.age / p.life, e = 1.0f - (1.0f - u) * (1.0f - u);
        V2 s;
        if (!project(p.p, s)) continue;
        glows.glow(s, (p.r0 + (p.r1 - p.r0) * e) * ppuAt(p.p), p.col * ((1.0f - u) * (1.0f - u)));
    }
    // The top line: a dashed tell in the danger colour, solid when the stack is in danger (GAME_DESIGN 8.4).
    {
        const V3 dc = design::kDanger;
        const float lvl = w.danger ? 0.9f + 0.4f * float(w.danger == 2) * std::fabs(std::sin(time * 6.0f)) : 0.35f;
        for (float x = -4.5f; x < 4.5f - 0.01f; x += 0.5f) {
            V2 a, b;
            const float x1 = w.danger ? x + 0.5f : x + 0.28f;
            if (project(V3(x, float(sim::kH), 0.55f), a) && project(V3(x1, float(sim::kH), 0.55f), b))
                lines.line(a, b, 0.7f * rf, dc * lvl, dc * lvl, kCapFlatStart | kCapFlatEnd);
        }
    }
    // The rails' strips: GAIN on the left (gold), the Track's rows on the right (the accent).
    {
        const float xl = -(kWellHalfW + 0.12f + 0.25f), xr = -xl, z = 0.63f, y0 = 0.05f, y1 = kWellH + 0.6f;
        const float g = float(w.gain) / float(maxv(1, w.R.gainSize));
        const float rows = float((w.rows) % w.R.rowsPerTrack) / float(w.R.rowsPerTrack);
        const V3 gold = design::kGold;
        auto strip = [&](float x, float frac, V3 c, float pulse) {
            V2 a, b, m;
            if (!project(V3(x, y0, z), a) || !project(V3(x, y1, z), b)) return;
            project(V3(x, y0 + (y1 - y0) * frac, z), m);
            lines.line(a, b, 2.2f * rf, c * 0.05f, c * 0.05f);
            if (frac > 0.001f) lines.line(a, m, 2.2f * rf, c * 2.2f, c * (3.0f + pulse), 0, 5.0f);
        };
        const float armedPulse = w.armed ? 2.0f * (0.5f + 0.5f * std::sin(time * 8.0f)) : 0.0f;
        strip(xl, g, gold, armedPulse + (w.section == sim::Build ? 1.0f : 0.0f));
        strip(xr, rows, accent_, 0.0f);
    }
    // The oculus ring over the lintel (off: it ran through the HUD's text in a portrait frame).
    if (wide) {
        const V3 c = lerp(accent_, V3(1, 1, 1), 0.4f) * 1.6f;
        V2 prev;
        bool hp = false;
        for (int k = 0; k <= 48; ++k) {
            const float a = float(k) / 48.0f * 6.2832f;
            V2 s;
            if (!project(V3(std::cos(a) * 3.3f, kWellH + 1.55f, std::sin(a) * 1.3f), s)) continue;
            if (hp) lines.line(prev, s, 0.8f * rf, c, c, kCapFlatStart | kCapFlatEnd);
            prev = s;
            hp = true;
        }
    }
    // Motes in the shaft.
    const VaultLook look = vaultLook(track_);
    const V3 shaftCol = lerp(accent_, V3(1, 1, 1), 0.5f);
    for (int i = 0; i < (tier_ == 0 ? 0 : 150); ++i) {
        const float t = moteY_[i];
        const float half = look.shaftTop + (look.shaftBottom - look.shaftTop) * t;
        const V3 p(moteX_[i] * half * 0.8f, kWellH + 1.5f - t * (kWellH + 2.2f), 0.7f);
        V2 s;
        if (!project(p, s)) continue;
        const float size = (1.0f + 3.0f * moteS_[i] * moteS_[i]) * rf;
        glows.glow(s, size * 2.0f, shaftCol * (0.5f * (1.0f - 0.6f * t) * (1.0f + dropFlood)));
    }
}

void View::build(FrameDraw& d, const sim::World& w, float alpha) {
    // The camera breathes with the kick, sways over eight bars, leans toward the falling shard, shakes (GAME_DESIGN 8.2).
    cam = base_;
    {
        const float D = length(base_.eye - base_.target);
        const float sway = 0.4f * kPi / 180.0f * std::sin(time * 0.13f);
        float lean = 0;
        if (w.hasActive) lean = clampv((drawX_ + 1.5f - 4.0f) / 4.5f, -1.0f, 1.0f) * 0.6f * kPi / 180.0f;
        const V3 side(1, 0, 0);
        cam.eye = cam.eye + side * (D * std::tan(sway));
        cam.target = cam.target + side * (D * std::tan(lean) * 0.5f);
        cam.eye.y += camY_;  // a landing's jolt
        cam.target.y += camY_;
        const float charge = chargeRows_ > 1 ? 0.007f * chargeP_ * float(minv(chargeRows_, 5) - 1) : 0.0f;  // drawn in by a charge
        const float zoom = 1.0f / (1.0f + chainZoom + punch_ + charge * (reduceFlashing ? 0.5f : 1.0f));
        cam.eye = cam.target + (cam.eye - cam.target) * zoom;
        if (shakePx > 0.05f) {
            float depth = D;
            const float ppu = cam.pixelsPerUnit(depth);
            const float px = reduceFlashing ? minv(shakePx, 2.0f) : shakePx;  // REDUCE FLASHING: no shake over 2 px
            const float sx = (rnd() - 0.5f) * 2.0f * px * refPx() / ppu, sy = (rnd() - 0.5f) * 2.0f * px * refPx() / ppu;
            cam.eye = cam.eye + V3(sx, sy, 0);
            cam.target = cam.target + V3(sx, sy, 0);
        }
        cam.update();
    }
    wd.clear();
    lines.clear();
    glows.clear();
    wd.tier = tier_;
    static int frame = 0;
    ++frame;
    wd.hallDirty = tier_ > 0 || frame % 4 == 1;
    buildCells(w, alpha);
    buildLightGrid(w);
    buildLattice();
    if (wd.hallDirty) buildHall();
    // Debris by chunk shape.
    for (int i = 0; i < debrisN_; ++i) {
        const Debris& db = debris_[i];
        const int k = db.shape & 7;
        if (wd.debrisCount[k] >= WorldDraw::kMaxDebris / 8) continue;
        const float f = 1.0f - db.age / db.life;
        const float shrink = f < 0.25f ? f / 0.25f : 1.0f;
        wd.debris[k][wd.debrisCount[k]++] = {db.p.x, db.p.y, db.p.z, db.scale * shrink, db.axis.x, db.axis.y, db.axis.z, db.angle,
                                             db.col.x, db.col.y, db.col.z, 2.5f * f * f};
    }
    buildLines(w);

    const VaultLook look = vaultLook(track_);
    FrameUniforms& fu = d.fu;
    std::memcpy(fu.viewProj, cam.viewProj.m, sizeof fu.viewProj);
    shadowMatrix(fu.shadowMat);
    fu.camPos = V4(cam.eye, std::fmod(time, 1000.0f));
    fu.time = V4(time, alpha, 0, 0);
    fu.hdr = V4(1, refPx(), float(tier_), reduceFlashing ? 1.0f : 0.0f);
    fu.light = V4(keyLightDir(), 1.2f);
    fu.gridRect = V4(kGridX0, kGridY0, 1.0f / kGridSpanX, 1.0f / kGridSpanY);
    const float hallDim = w.danger ? 0.7f : 1.0f;
    fu.bg0 = V4(bg0_, tune.hallLevel * hallDim);
    fu.bg1 = V4(bg1_, 0);
    fu.grid = V4(grid_, 0);
    fu.gridHot = V4(gridHot_, 0);
    fu.accent = V4(accent_, 0);
    fu.glass = V4(look.glassRough, look.absorb, look.metal, look.dispersion);
    fu.glass2 = V4(look.bevel, 1.0f, tune.coreSize, look.frost);
    // At the top the shaft narrows to nothing over a bar.
    const float out = outT_ >= 0 ? 1.0f - smoothstep(0.0f, 240.0f / float(sim::trackBpm(track_)), outT_) : 1.0f;
    fu.shaft = V4(look.shaftTop * out, look.shaftBottom * out, out * look.shaftLevel * (1.0f + (reduceFlashing ? 0.4f : 0.8f) * burstFlash), 0);
    fu.well = V4(kWellHalfW, kWellH, w.danger ? (w.danger == 2 ? 1.0f : 0.6f) : 0.0f, dropFlood * (reduceFlashing ? 0.5f : 1.0f));
    fu.misc = V4(buildAmount, hallDim, time, float(look.feature));

    d.world = true;
    d.wd = &wd;
    d.cam = &cam;
    d.lines = &lines;
    d.glows = &glows;
    d.clear = bg0_;
    CompositeParams& c = d.comp;
    c.exposure = design::kExposure;
    // A big charge darkens the frame a little and closes the vignette just before the bang; the bang kicks bloom and colour split.
    const float big = chargeRows_ > 1 ? float(minv(chargeRows_, 4) - 1) / 3.0f : 0.0f;
    if (!reduceFlashing) c.exposure *= 1.0f - 0.12f * big * smoothstep(0.65f, 1.0f, chargeP_);
    c.bloomStrength = design::kBloomStrength *
                      (1.0f + (reduceFlashing ? 0.0f : 0.4f * dropFlood + 0.5f * slamPulse_ + 0.3f * boom_));  // (the Drop: a lower peak, a longer glow)
    c.vignette = design::kVignette + (design::kVignetteBuild - design::kVignette) * buildAmount + 0.12f * big * chargeP_;
    c.aberrationPx = tier_ >= 1 && !reduceFlashing ? (4.0f * burstFlash + 6.0f * slamPulse_ + 8.0f * boom_) * refPx() : 0.0f;
    c.grain = tier_ >= 1 ? tune.grain : 0.0f;
    {
        float sx, sy;
        c.floorLineV = cam.project(V3(0, kFloorY, 0.7f), sx, sy) ? 1.0f - sy / float(h_) : -1.0f;
    }
    c.floorLevel = tune.floorReflect;
    c.floorFade = 0.16f;
    c.rippleTime = time;
    c.rippleAmp = (look.feature == 1 ? 3.0f : 1.0f) + 5.0f * floorShock_;
    // The four strongest shock waves now: each runs out from its centre, easing, weakening as it goes.
    {
        float cur[kMaxShocks];
        for (int i = 0; i < shockN_; ++i) {
            const float u = shock_[i].t / shock_[i].life;
            cur[i] = shock_[i].t < 0 ? 0.0f : shock_[i].amp * (1.0f - u) * std::sqrt(1.0f - u);  // (a waiting one: none yet)
        }
        for (int slot = 0; slot < 4; ++slot) {
            int best = -1;
            for (int i = 0; i < shockN_; ++i)
                if (cur[i] > 0 && (best < 0 || cur[i] > cur[best])) best = i;
            float* s = c.shock[slot];
            s[0] = s[1] = s[2] = s[3] = 0;
            if (best < 0) continue;
            const Shock& k = shock_[best];
            const float u = k.t / k.life;
            float sx, sy;
            if (cam.project(k.c, sx, sy)) {
                s[0] = sx / float(w_);
                s[1] = 1.0f - sy / float(h_);
                s[2] = (0.3f + k.r1 * (1.0f - (1.0f - u) * (1.0f - u))) * ppuAt(k.c) / float(h_);
                s[3] = cur[best];
            }
            cur[best] = 0;
        }
    }
    c.bloomLevels = tier_ == 0 ? 4 : tier_ == 1 ? 5 : 6;
    c.fxaa = tier_ >= 1;
}

}  // namespace lw
