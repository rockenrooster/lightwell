#include "sim/bot.h"

#include <cstring>

namespace lw::sim {

bool botFromName(const char* name, BotPolicy& out) {
    if (!std::strcmp(name, "play")) out = BotPolicy::Play;
    else if (!std::strcmp(name, "sloppy")) out = BotPolicy::Sloppy;
    else if (!std::strcmp(name, "fast")) out = BotPolicy::Fast;
    else return false;
    return true;
}

void Bot::init(BotPolicy p, u64 seed) {
    policy_ = p;
    rng_.reseed(seed, 11);
    planned_ = -1;
    cooldown_ = 0;
    slamNext_ = false;
}

namespace {

// GAME_DESIGN 13: -8 x holes - 1 x summed column heights - 2 x bumpiness + 10 x rows filled.
int evaluate(const World& w, int s, int r, int x, int y) {
    bool taken[kRows][kW];
    for (int yy = 0; yy < kRows; ++yy)
        for (int xx = 0; xx < kW; ++xx) taken[yy][xx] = w.grid[yy][xx].piece != 0;
    const ShapeDef& d = shapeDef(s);
    for (int k = 0; k < d.count; ++k) {
        const int cy = y + d.y[r][k];
        if (cy < kRows) taken[cy][x + d.x[r][k]] = true;
        else return -100000;
    }
    int full = 0;
    for (int yy = 0, wy = 0; yy < kRows; ++yy) {
        bool f = true;
        for (int xx = 0; xx < kW && f; ++xx) f = taken[yy][xx];
        if (f) {
            ++full;
            continue;
        }
        if (wy != yy)
            for (int xx = 0; xx < kW; ++xx) taken[wy][xx] = taken[yy][xx];
        ++wy;
        if (yy == kRows - 1)
            for (int z = wy; z < kRows; ++z)
                for (int xx = 0; xx < kW; ++xx) taken[z][xx] = false;
    }
    int heights[kW] = {}, holes = 0, sum = 0, bump = 0;
    for (int xx = 0; xx < kW; ++xx) {
        int h = 0;
        for (int yy = kRows - 1; yy >= 0; --yy)
            if (taken[yy][xx]) {
                h = yy + 1;
                break;
            }
        heights[xx] = h;
        sum += h;
        for (int yy = 0; yy < h; ++yy) holes += taken[yy][xx] ? 0 : 1;
    }
    for (int xx = 0; xx + 1 < kW; ++xx) bump += heights[xx] > heights[xx + 1] ? heights[xx] - heights[xx + 1] : heights[xx + 1] - heights[xx];
    return -8 * holes - sum - 2 * bump + 10 * full;
}

}  // namespace

void Bot::plan(const World& w) {
    struct Opt {
        int score, r, x;
    } best[5];
    int n = 0;
    const int s = w.shape;
    for (int r = 0; r < 4; ++r) {
        if (!w.fits(s, r, w.ax, w.ay)) continue;  // turned in place, as a hand would first
        for (int dir = -1; dir <= 1; dir += 2)
            for (int x = dir < 0 ? w.ax : w.ax + 1;; x += dir) {
                if (!w.fits(s, r, x, w.ay)) break;
                const int y = w.dropY(s, r, x, w.ay);
                const Opt o{evaluate(w, s, r, x, y), r, x};
                // Keep the five best, highest first.
                int i = 4;
                if (n < 5) i = n++;
                else if (o.score <= best[4].score) continue;
                while (i > 0 && best[i - 1].score < o.score) {
                    best[i] = best[i - 1];
                    --i;
                }
                best[i] = o;
            }
    }
    if (n == 0) {
        targetRot_ = w.rot;
        targetX_ = w.ax;
        return;
    }
    const int pick = policy_ == BotPolicy::Sloppy ? int(rng_.next() % u32(n)) : 0;
    targetRot_ = best[pick].r;
    targetX_ = best[pick].x;
}

Input Bot::think(const World& w) {
    Input in;
    if (w.armed && !w.dropQueued && w.height() >= 10) in.presses |= kPressDrop;
    if (!w.hasActive || w.litMask) return in;
    const int id = w.shardsDealt * 16 + w.shape;
    if (id != planned_) {
        planned_ = id;
        plan(w);
        cooldown_ = policy_ == BotPolicy::Fast ? 0 : 6;  // a person looks before moving
    }
    if (cooldown_ > 0) {
        --cooldown_;
        return in;
    }
    cooldown_ = policy_ == BotPolicy::Fast ? 0 : 2;  // one input every 3 ticks
    if (w.rot != targetRot_) {
        in.presses |= ((targetRot_ - w.rot) & 3) == 3 ? kPressCCW : kPressCW;
    } else if (w.ax != targetX_) {
        in.dragCols = i8(targetX_ > w.ax ? 1 : -1);
    } else {
        in.presses |= kPressSlam;
    }
    return in;
}

}  // namespace lw::sim
