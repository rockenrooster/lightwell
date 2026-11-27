// Scripted pictures and strips (TECH_SPEC 8.1) and the graded benchmark's scene (PLAN 5).
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/log.h"
#include "game/design_data.h"
#include "game/game.h"
#include "game/tracks.h"

namespace lw {

namespace {

// The concept frame's well (docs/concept/make_concept.py): top row first, a letter a piece, '.' empty. No row is full.
const char* const kConcept[7] = {"qqq....r.", ".q..m..rr", ".k.mmm.n.", "kkk.jj.nn", "gghhj.iin", "geeh.ffii", "aaeebbcc."};
// A deep well for the danger picture and the benchmark: rows with one gap each, staggered (no full row).
// Each row's letters are its own pieces (setWell's perRow).
const char* const kDeep[15] = {"aa.bbbccc", "aaabb.ccc", ".aaabbbcc", "aaabbbc.c", "aaa.bbbcc", "aaabbb.cc", "a.aabbbcc",
                               "aaabb.ccc", "aaabbbcc.", "aa.bbbccc", "aaab.bccc", "aaabbbc.c", ".aabbbccc", "aaa.bbbcc", "aaabbb.cc"};

}  // namespace

void Game::setWell(const char* const* rows, int n, int hueOffset, bool perRow) {
    // Each letter a piece (each row's own with `perRow`): its hue by its order, its colour along its longer side (GAME_DESIGN 8.3).
    std::memset(world_.grid, 0, sizeof world_.grid);
    for (int i = 0; i < n; ++i) {
        const int y = n - 1 - i;
        for (int x = 0; x < sim::kW && rows[i][x]; ++x)
            if (rows[i][x] != '.') world_.grid[y][x].piece = u16(rows[i][x] - 'a' + 1 + (perRow ? 32 * y : 0));
    }
    for (int letter = 1; letter <= 32 * sim::kRows; ++letter) {
        int x0 = 99, x1 = -1, y0 = 99, y1 = -1, count = 0;
        for (int y = 0; y < sim::kRows; ++y)
            for (int x = 0; x < sim::kW; ++x)
                if (world_.grid[y][x].piece == letter) {
                    x0 = minv(x0, x), x1 = maxv(x1, x), y0 = minv(y0, y), y1 = maxv(y1, y);
                    ++count;
                }
        if (!count) continue;
        const bool alongX = x1 - x0 >= y1 - y0;
        const int span = maxv(1, alongX ? x1 - x0 : y1 - y0);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                sim::Cell& c = world_.grid[y][x];
                if (c.piece != letter) continue;
                c.hue = u8((letter % 32 + (perRow ? letter / 32 : 0) + hueOffset) % 3);
                c.grad = u8(255 * (alongX ? x - x0 : y1 - y) / span);
                c.piece = u16(1000 + letter);
            }
    }
    world_.litMask = 0;
}

bool Game::setupPicture(const char* name) {
    world_.init(1, args_.track > 0 ? args_.track : 1, rules_);
    setTrackLook(world_.track);
    screen_ = Screen::Play;
    running_ = false;
    pictureRules_ = false;
    pictureTick_ = 0;
    view_.showFalling = true;
    auto place = [&](int shape, int rot, int x, int y) {
        world_.hasActive = true;
        world_.phase = sim::Phase::Falling;
        world_.shape = u8(shape);
        world_.rot = u8(rot);
        world_.ax = i8(x);
        world_.ay = i8(y);
        world_.hue = 2;
        world_.landY = i8(world_.dropY(shape, rot, x, y));
    };
    // The concept frame (P1): the stack, a HOOK-L falling with its landing light, a burst a moment ago (its sparks).
    if (!std::strcmp(name, "concept") || !std::strncmp(name, "track_", 6) || !std::strncmp(name, "screen_", 7) ||
        !std::strcmp(name, "hud_wide")) {
        if (!std::strncmp(name, "track_", 6) && std::strcmp(name, "track_change")) {
            const int t = clampv(std::atoi(name + 6), 1, 10);
            world_.init(1, t, rules_);
            setTrackLook(t);
        }
        setWell(kConcept, 7);
        place(sim::HookL, 0, 3, 11);
        world_.next[0] = sim::Slab;
        world_.next[1] = sim::StepR;
        world_.next[2] = sim::Rod;
        world_.hasKeep = true;
        world_.keepShape = sim::Beam;
        world_.score = 128450;
        world_.rows = world_.startRows + 24;
        world_.level = 1 + world_.rows / rules_.rowsPerLevel;
        world_.gain = 11;
        world_.section = sim::Build;
        if (!std::strncmp(name, "screen_", 7)) {
            const char* s = name + 7;
            if (!std::strcmp(s, "notice")) screen_ = Screen::Notice;
            else if (!std::strcmp(s, "title") || !std::strcmp(s, "title_update")) screen_ = Screen::Title;
            else if (!std::strcmp(s, "pause")) screen_ = Screen::Pause;
            else if (!std::strcmp(s, "results")) screen_ = Screen::Results;
            else if (!std::strncmp(s, "settings", 8)) screen_ = Screen::Settings;
            else return false;
            if (!std::strcmp(s, "title_update")) updateOverride_ = 999;
            if (screen_ == Screen::Title) save_.furthestTrack = 4;
        }
        return true;
    }
    if (!std::strcmp(name, "danger")) {
        setWell(kDeep, 15, 0, true);
        place(sim::Tee, 0, 3, 17);
        world_.danger = 1;
        return true;
    }
    // Strips: the rules run with a scripted shard. burst1: one row; burst4: four; chain3: a chain of three; drop: the Drop.
    pictureRules_ = true;
    if (!std::strcmp(name, "burst1")) {
        const char* w[3] = {"..b......", ".bbb.....", "aaaaaaaa."};
        setWell(w, 3);
        place(sim::Rod, 1, 7, 12);
        return true;
    }
    if (!std::strcmp(name, "burst4") || !std::strcmp(name, "burst3") || !std::strcmp(name, "burst2")) {
        // A standing beam into the right-hand column: four, three or two rows at once (the bottom rows' gaps elsewhere).
        const char* w4[6] = {"..c..d...", ".cc.ddd..", "aaaaeeee.", "bbbbffff.", "aaaaeeee.", "bbbbffff."};
        const char* w3[6] = {"..c..d...", ".cc.ddd..", "aaaaeeee.", "bbbbffff.", "aaaaeeee.", "bbbb.fffb"};
        const char* w2[6] = {"..c..d...", ".cc.ddd..", "aaaaeeee.", "bbbbffff.", "aaaa.eeeb", "bbbb.fffb"};
        setWell(name[5] == '4' ? w4 : name[5] == '3' ? w3 : w2, 6);
        place(sim::Beam, 1, 6, 10);
        return true;
    }
    if (!std::strcmp(name, "chain3")) {
        // Row 0 bursts; d falls into row 0's new gap (a chain of two); e falls into row 1's (three).
        const char* w[5] = {"......e..", ".......d.", "ccccc....", "bbbbbb.b.", "aaaaaaaa."};
        setWell(w, 5);
        place(sim::Rod, 1, 7, 12);
        return true;
    }
    if (!std::strcmp(name, "slam") || !std::strcmp(name, "slam_soft") || !std::strcmp(name, "slam_hard") || !std::strcmp(name, "moves")) {
        // slam: a SLAM from high onto the concept's stack (slam_soft and slam_hard: the slowest and the fastest flick).
        // moves: a turn, two moves right, a turn back, a push into the stack, a soft drop, then the SLAM (GAME_DESIGN 9).
        setWell(kConcept, 7);
        place(sim::HookL, 0, 3, 16);
        return true;
    }
    if (!std::strcmp(name, "drop")) {
        setWell(kDeep + 5, 10, 0, true);
        place(sim::Slab, 0, 3, 16);
        world_.gain = u8(rules_.gainSize);
        world_.armed = true;
        return true;
    }
    if (!std::strcmp(name, "track_change")) {
        const char* w[2] = {"..b......", "aaaaaaaa."};
        setWell(w, 2);
        world_.rows = 39;
        world_.startRows = 0;
        place(sim::Rod, 1, 7, 12);
        return true;
    }
    return false;
}

void Game::tickPicture() {
    ++pictureTick_;
    if (mode_ == Mode::Bench) {
        // bench_burst (PLAN 5): the well kept at row 14, a four-row burst with a three-step chain every two bars, the Drop every
        // eight bars, the bot playing between them.
        static int lastBar = -1;
        const int bar = world_.beats / 4;
        if (bar != lastBar && world_.beats % 4 == 0) {
            lastBar = bar;
            if (world_.height() < 12 && !world_.litMask) {
                setWell(kDeep + 1, 14, bar, true);
                world_.hasActive = false;
                world_.arriveAt = world_.tick + 2;
                world_.phase = sim::Phase::Waiting;
            }
            if (bar % 2 == 0) {
                V3 cols[9];
                int xs[9];
                const design::Palette& p = design::kPalettes[trackDef(world_.track).palette];
                for (int i = 0; i < 9; ++i) cols[i] = lerp(p.hue[i % 3], p.partner[i % 3], 0.5f), xs[i] = i;
                const bool drop = bar % 8 == 0;
                for (int r = 0; r < 4; ++r) view_.burstRow(2 + r, 9, cols, xs, 1 + r % 3, drop);
            }
        }
        return;
    }
    if (!pictureRules_) {
        // A still: the concept's burst of a moment ago, just before the shot.
        if (!std::strcmp(pictureName_, "concept") || !std::strncmp(pictureName_, "track_", 6) || !std::strcmp(pictureName_, "hud_wide")) {
            if (args_.frames > 0 && pictureTick_ == args_.frames - 8) {
                V3 cols[9];
                int xs[9];
                const design::Palette& p = design::kPalettes[trackDef(world_.track).palette];
                for (int i = 0; i < 9; ++i) cols[i] = lerp(p.hue[i % 3], p.partner[i % 3], 0.5f), xs[i] = i;
                view_.burstRow(7, 9, cols, xs, 1, false);
            }
        }
        return;
    }
    // The strips' script: the shard SLAMs at tick 20 (the Drop is pressed then); `moves` has its own.
    if (!std::strcmp(pictureName_, "moves")) {
        const int t = pictureTick_;
        if (t == 4) keyPresses_ |= sim::kPressCW;
        keyRight_ = (t >= 12 && t < 13) || (t >= 20 && t < 21);
        if (t == 28) keyPresses_ |= sim::kPressCCW;
        keyLeft_ = t >= 36 && t < 37;
        keyDown_ = t >= 44 && t < 70;
        if (t == 80) keyPresses_ |= sim::kPressSlam;
    } else if (pictureTick_ == 20) {
        keyPresses_ |= !std::strcmp(pictureName_, "drop") ? sim::kPressDrop : sim::kPressSlam;
        if (!std::strcmp(pictureName_, "slam_soft")) slamForce_ = 0.6f;
        if (!std::strcmp(pictureName_, "slam_hard")) slamForce_ = 2.5f;
    }
    tickRules();
}

void Game::setupBenchBurst() {
    world_.init(1, args_.track > 0 ? args_.track : 1, rules_);
    setTrackLook(world_.track);
    setWell(kDeep + 1, 14, 0, true);
    bot_.init(sim::BotPolicy::Play, 1);
    useBot_ = true;
    running_ = true;
    screen_ = Screen::Play;
}

}  // namespace lw
