// lightwell_headless: the rules and the bot without a window (TECH_SPEC 2), and offline audio renders (P4).
//   --sim determinism [--seed N]                   two runs of one seed, hashes compared every second
//   --sim soak --minutes M --policy P [--seed N]   one LWSIM JSON line: rows, level, score, chains, Drops, minutes survived
//   --sim stats --seeds N --policy P [--track T]   the soak over many seeds, a table (P2 task 4, P5 task 10)
//   --render-audio <name> --out x.wav              (audio_render.cpp, when it exists)
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "build_stamp.h"
#include "core/clock.h"
#include "core/log.h"
#include "core/tuning.h"
#include "sim/bot.h"
#include "sim/world.h"

#if __has_include("tools/audio_render.h")
#include "tools/audio_render.h"
#define LW_HAVE_AUDIO_RENDER 1
#endif

using namespace lw;
using namespace lw::sim;

namespace {

struct Opt {
    const char* sim = nullptr;
    const char* render = nullptr;
    const char* out = nullptr;
    const char* take = "warm";
    float minutes = 10;
    int seeds = 20, track = 1, songTrack = 1;
    u64 seed = 1;
    BotPolicy policy = BotPolicy::Play;
    float seconds = 0;
};

struct RunResult {
    int rows = 0, level = 0, track = 0, drops = 0, longest = 0, largest = 0, bursts = 0, chained = 0;
    int chains[8] = {};  // bursts by chain step (1..7+)
    i64 score = 0;
    float minutes = 0;
    bool over = false;
    double tickMs[2] = {};  // mean, max
};

RunResult soak(u64 seed, int track, float minutes, BotPolicy policy) {
    static World w;
    Bot bot;
    w.init(seed, track, rulesFromTuning());
    bot.init(policy, seed);
    RunResult r;
    const int ticks = int(minutes * 60.0f * 60.0f);
    double sum = 0, mx = 0;
    int t = 0;
    for (; t < ticks && w.phase != Phase::Over; ++t) {
        const double t0 = nowSeconds();
        w.step(bot.think(w));
        const double dt = nowSeconds() - t0;
        sum += dt;
        mx = dt > mx ? dt : mx;
        for (int e = 0; e < w.eventCount; ++e) {
            const Event& ev = w.events[e];
            if (ev.type == EvBurst) {
                ++r.bursts;
                ++r.chains[minv(7, int(ev.b))];
                if (ev.b >= 2) ++r.chained;
            }
        }
    }
    r.rows = w.rows - w.startRows;
    r.level = w.level;
    r.track = w.track;
    r.drops = w.drops;
    r.longest = w.longestChain;
    r.largest = w.largestBurst;
    r.score = w.score;
    r.minutes = float(t) / 3600.0f;
    r.over = w.phase == Phase::Over;
    r.tickMs[0] = t ? sum / t * 1000.0 : 0;
    r.tickMs[1] = mx * 1000.0;
    return r;
}

int simDeterminism(const Opt& o) {
    static World a, b;
    Bot ba, bb;
    a.init(o.seed, o.track, rulesFromTuning());
    b.init(o.seed, o.track, rulesFromTuning());
    ba.init(BotPolicy::Play, o.seed);
    bb.init(BotPolicy::Play, o.seed);
    const int ticks = int((o.seconds > 0 ? o.seconds : 600.0f) * 60.0f);
    for (int t = 0; t < ticks; ++t) {
        a.step(ba.think(a));
        b.step(bb.think(b));
        if (a.hash() != b.hash()) {
            std::printf("LWSIM {\"determinism\":false,\"tick\":%d}\n", t);
            return 1;
        }
        if (a.phase == Phase::Over) {
            a.init(o.seed + u64(t), o.track, rulesFromTuning());
            b.init(o.seed + u64(t), o.track, rulesFromTuning());
        }
    }
    // The hash a phone compares with (scripts\simhash-android.ps1): seed 1, Track 1, 10,000 ticks of the play bot.
    static World h;
    Bot hb;
    h.init(1, 1, rulesFromTuning());
    hb.init(BotPolicy::Play, 1);
    for (int t = 0; t < 10000; ++t) h.step(hb.think(h));
    std::printf("LWSIM {\"determinism\":true,\"ticks\":%d,\"hash_seed1\":\"%016llx\"}\n", ticks, (unsigned long long)h.hash());
    return 0;
}

int simSoak(const Opt& o) {
    const RunResult r = soak(o.seed, o.track, o.minutes, o.policy);
    std::printf("LWSIM {\"soak\":true,\"seed\":%llu,\"track\":%d,\"minutes\":%.2f,\"over\":%s,\"rows\":%d,\"level\":%d,\"track_end\":%d,"
                "\"score\":%lld,\"bursts\":%d,\"chained\":%d,\"longest_chain\":%d,\"largest_burst\":%d,\"drops\":%d,"
                "\"tick_ms\":[%.4f,%.3f]}\n",
                (unsigned long long)o.seed, o.track, double(r.minutes), r.over ? "true" : "false", r.rows, r.level, r.track,
                (long long)r.score, r.bursts, r.chained, r.longest, r.largest, r.drops, r.tickMs[0], r.tickMs[1]);
    return 0;
}

int simStats(const Opt& o) {
    double minutes = 0, rows = 0, bursts = 0, chained = 0, drops = 0, tickMax = 0;
    int chains[8] = {}, over = 0;
    for (int s = 0; s < o.seeds; ++s) {
        const RunResult r = soak(o.seed + u64(s), o.track, o.minutes, o.policy);
        minutes += r.minutes;
        rows += r.rows;
        bursts += r.bursts;
        chained += r.chained;
        drops += r.drops;
        over += r.over ? 1 : 0;
        tickMax = r.tickMs[1] > tickMax ? r.tickMs[1] : tickMax;
        for (int k = 0; k < 8; ++k) chains[k] += r.chains[k];
    }
    const double n = o.seeds;
    std::printf("| start Track | runs | topped out | minutes (mean) | rows a minute | bursts | chained (2+) share | Drops a run | chain 2 / 3 / 4+ | tick max ms |\n");
    std::printf("|---|---|---|---|---|---|---|---|---|---|\n");
    std::printf("| %d | %d | %d | %.1f | %.1f | %.0f | %.2f | %.1f | %d / %d / %d | %.3f |\n", o.track, o.seeds, over, minutes / n,
                minutes > 0 ? rows / minutes : 0.0, bursts / n, bursts > 0 ? chained / bursts : 0.0, drops / n, chains[2], chains[3],
                chains[4] + chains[5] + chains[6] + chains[7], tickMax);
    return 0;
}

bool parse(int argc, char** argv, Opt& o) {
    for (int i = 1; i < argc; ++i) {
        const char* k = argv[i];
        const char* v = i + 1 < argc ? argv[i + 1] : nullptr;
        auto take = [&]() -> const char* {
            if (!v) {
                std::fprintf(stderr, "%s needs a value\n", k);
                std::exit(2);
            }
            ++i;
            return v;
        };
        if (!std::strcmp(k, "--sim")) o.sim = take();
        else if (!std::strcmp(k, "--render-audio")) o.render = take();
        else if (!std::strcmp(k, "--out")) o.out = take();
        else if (!std::strcmp(k, "--take")) o.take = take();
        else if (!std::strcmp(k, "--minutes")) o.minutes = float(std::atof(take()));
        else if (!std::strcmp(k, "--seconds")) o.seconds = float(std::atof(take()));
        else if (!std::strcmp(k, "--seeds")) o.seeds = std::atoi(take());
        else if (!std::strcmp(k, "--seed")) o.seed = u64(std::atoll(take()));
        else if (!std::strcmp(k, "--track")) o.track = o.songTrack = std::atoi(take());
        else if (!std::strcmp(k, "--policy")) {
            if (!botFromName(take(), o.policy)) return false;
        } else if (!std::strcmp(k, "--set")) {
            if (!setTuningPair(take())) return false;
        } else {
            std::fprintf(stderr, "unknown argument %s\n", k);
            return false;
        }
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Opt o;
    if (!parse(argc, argv, o)) return 2;
    if (o.sim && !std::strcmp(o.sim, "determinism")) return simDeterminism(o);
    if (o.sim && !std::strcmp(o.sim, "soak")) return simSoak(o);
    if (o.sim && !std::strcmp(o.sim, "stats")) return simStats(o);
#if defined(LW_HAVE_AUDIO_RENDER)
    if (o.render) return renderAudio(o.render, o.out, o.seconds, o.songTrack, o.take);
#endif
    std::printf("lightwell_headless %s (%s): --sim determinism|soak|stats, --render-audio\n", LW_VERSION, LW_COMMIT);
    return o.sim || o.render ? 2 : 0;
}
