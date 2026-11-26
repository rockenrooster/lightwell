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
    shakePx = burstFlash = dropFlood = chainZoom = slamStreak_ = 0;
    outT_ = emptyT_ = -1;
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

void View::burstRow(int row, int cells, const V3* colours, const int* xs, int step, bool drop) {
    const int perCell = tune.debrisPerCell > 0 ? int(tune.debrisPerCell) : (tier_ == 0 ? 4 : tier_ == 1 ? 7 : 10);
    const float sparkScale = tier_ == 0 ? 0.6f : 1.0f;
    V3 mean(0, 0, 0);
    for (int i = 0; i < cells; ++i) {
        const V3 c = cellPos(float(xs[i]), float(row));
        const V3 col = colours[i];
        mean = mean + col;
        for (int k = 0; k < perCell * (drop ? 2 : 1); ++k) {
            const V3 off(rnd() - 0.5f, rnd() - 0.5f, (rnd() - 0.5f) * 0.6f);
            const V3 v = V3((c.x * 0.15f + off.x) * 6.0f, 3.0f + rnd() * 6.0f, 2.0f + rnd() * 5.0f) * (drop ? 1.6f : 1.0f);
            addDebris(c + off * 0.7f, v, col, 0.18f + 0.16f * rnd());
        }
        const int ns = int(tune.sparksPerCell * sparkScale * (drop ? 1.6f : 1.0f));
        for (int k = 0; k < ns; ++k) {
            const float a = rnd() * 6.283f;
            const float sp = 4.0f + rnd() * 14.0f;
            const V3 v(std::cos(a) * sp, std::sin(a) * sp * 0.8f + 2.0f, 2.0f + rnd() * 6.0f);
            const V3 col2 = lerp(col, V3(1, 1, 1), rnd() * 0.4f) * (2.4f + rnd() * 3.2f);
            addSpark(c, v, col2, 0.35f + rnd() * 0.5f, 1.2f + rnd() * 0.6f);
        }
    }
    if (cells > 0) mean = mean * (1.0f / float(cells));
    // A shock ring along the row, a pool of its colour on the wall, the lattice dented, the camera shaken.
    if (ringN_ < kMaxRings) ring_[ringN_++] = {cellPos(4, float(row)), mean, 0.5f, drop ? 9.0f : 6.0f, 0.25f, 0.0f, 0.10f};
    else ring_[0] = {cellPos(4, float(row)), mean, 0.5f, 6.0f, 0.25f, 0.0f, 0.10f};
    Pool p{V3(0, float(row) + 0.5f, kWallZ), mean, drop ? 7.0f : 4.5f, 1.1f, 0.0f};
    if (poolN_ < kMaxPools) pool_[poolN_++] = p;
    else pool_[int(rnd() * kMaxPools) % kMaxPools] = p;
    impulse(V3(0, float(row) + 0.5f, kWallZ), (drop ? 2.2f : 0.9f) + 0.25f * float(step), drop ? 12.0f : 7.0f);
    burstFlash = minv(1.0f, burstFlash + (drop ? 1.0f : 0.45f));
    flashRow_ = float(row) + 0.5f;
    flashCol_ = mean;
    shakePx = maxv(shakePx, (drop ? 5.0f : 1.5f + 0.8f * float(step)) * tune.shakeScale);
}

void View::onTick(const sim::World& w) {
    for (int e = 0; e < w.eventCount; ++e) {
        const sim::Event& ev = w.events[e];
        switch (ev.type) {
            case sim::EvArrived:
                drawShard_ = w.shardsDealt * 16 + w.shape;
                drawX_ = float(w.ax);
                drawY_ = float(w.ay);
                break;
            case sim::EvLocked: {
                if (flashN_ < kMaxFlashes) flash_[flashN_++] = {u16(ev.v), 0.0f};
                // Where it locked: the lattice dents under it, sparks at its feet, a slam's streak.
                float sx = 0, sy = 99, n = 0;
                for (int y = 0; y < kRows; ++y)
                    for (int x = 0; x < kW; ++x)
                        if (w.grid[y][x].piece == u16(ev.v)) {
                            sx += float(x);
                            sy = minv(sy, float(y));
                            n += 1;
                            if (y == 0 || w.grid[y - 1][x].piece == 0 || true) {
                                const V3 foot = cellPos(float(x), float(y)) - V3(0, 0.5f, 0);
                                const V3 col = cellColour(w.grid[y][x]);
                                for (int k = 0; k < (ev.a ? 3 : 1); ++k)
                                    addSpark(foot, V3((rnd() - 0.5f) * 5.0f, 1.0f + rnd() * 2.0f, 1.0f + rnd() * 2.0f), col * 3.0f,
                                             0.25f + rnd() * 0.2f, 1.0f);
                            }
                        }
                if (n > 0) {
                    const V3 c(sx / n - 4.0f, sy, kWallZ);
                    impulse(c, ev.a ? 0.55f : 0.28f, 3.0f);
                    if (ev.a) {
                        slamStreak_ = 1.0f;
                        slamFrom_ = V3(sx / n - 4.0f, sy + float(ev.b) + 0.5f, 0.5f);
                        slamTo_ = V3(sx / n - 4.0f, sy + 0.5f, 0.5f);
                        shakePx = maxv(shakePx, 3.0f * tune.shakeScale);
                    }
                }
                break;
            }
            case sim::EvLit:
                litMask_ = ev.mask;
                litFrom_ = w.tick;
                litTo_ = maxv(w.tick + 1, ev.atTick);
                break;
            case sim::EvBurst:
            case sim::EvDropFired: {
                const bool drop = ev.type == sim::EvDropFired;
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
                    if (n) burstRow(row, n, cols, xs, ev.b, drop);
                }
                if (drop) {
                    dropFlood = 1.0f;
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
                break;
            default:
                break;
        }
    }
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
    dropFlood = expDecay(dropFlood, dt, 0.9f);
    chainZoom = expDecay(chainZoom, dt, 1.2f);
    slamStreak_ = maxv(0.0f, slamStreak_ - dt / 0.1f);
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
            CellInst& ci = wd.cells[wd.cellCount++];
            const V3 p = cellPos(float(x), float(y) + dy);
            ci = {p.x, p.y, p.z, 1.0f, col.x, col.y, col.z, core, grad.x, grad.y, grad.z, axisY ? 1.0f : 0.0f, float(fused), float(nb),
                  fl, lit ? 0.35f + 0.65f * litT : 0.0f};
        }
    // The falling shard: full light, drawn where it slides.
    if (w.hasActive && showFalling) {
        const sim::ShapeDef& d = sim::shapeDef(w.shape);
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
            const V3 p = cellPos(drawX_ + float(cx), drawY_ + float(cy));
            wd.cells[wd.cellCount++] = {p.x, p.y, p.z, 1.0f, col.x, col.y, col.z, fallCore, grad.x, grad.y, grad.z, axisY ? 1.0f : 0.0f,
                                        float(fused), 0.0f, 0.0f, 0.0f};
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
        const V3 c = s.col * (f * f);
        lines.line(b, a, s.width * 0.5f * rf, c * 0.25f, c, 0);
    }
    // Shock rings along a burst's row: an ellipse in front of the well, growing and fading.
    for (int i = 0; i < ringN_; ++i) {
        const Ring& g = ring_[i];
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
    // A SLAM's streak down its path.
    if (slamStreak_ > 0) {
        V2 a, b;
        if (project(slamFrom_, a) && project(slamTo_, b)) {
            const V3 c = V3(1, 1, 1) * (3.0f * slamStreak_);
            lines.line(a, b, 2.2f * rf, c * 0.2f, c, 0, 6.0f);
        }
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
        const float zoom = 1.0f / (1.0f + chainZoom);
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
    c.bloomStrength = design::kBloomStrength * (1.0f + (reduceFlashing ? 0.0f : 0.6f * dropFlood * dropFlood));
    c.vignette = design::kVignette + (design::kVignetteBuild - design::kVignette) * buildAmount;
    c.aberrationPx = tier_ >= 1 && !reduceFlashing ? 4.0f * burstFlash * refPx() : 0.0f;
    c.grain = tier_ >= 1 ? tune.grain : 0.0f;
    {
        float sx, sy;
        c.floorLineV = cam.project(V3(0, kFloorY, 0.7f), sx, sy) ? 1.0f - sy / float(h_) : -1.0f;
    }
    c.floorLevel = tune.floorReflect;
    c.floorFade = 0.16f;
    c.rippleTime = time;
    c.rippleAmp = look.feature == 1 ? 3.0f : 1.0f;
    c.bloomLevels = tier_ == 0 ? 4 : tier_ == 1 ? 5 : 6;
    c.fxaa = tier_ >= 1;
}

}  // namespace lw
