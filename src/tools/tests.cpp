// lightwell_tests: plain checks, no framework (TECH_SPEC 8.2). Exit 0 when every check passed.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/args.h"
#include "core/clock.h"
#include "core/png.h"
#include "core/rng.h"
#include "core/tuning.h"
#include "audio/mixer.h"
#include "game/design_data.h"
#include "game/gesture.h"
#include "game/save.h"
#include "sim/world.h"
#include "tools/tests_sim.h"

namespace lw::test {
int g_failures = 0, g_checks = 0;
}
using lw::test::g_checks;
using lw::test::g_failures;

using namespace lw;

static void testRng() {
    Rng a(42), b(42), c(43);
    const u32 a0 = a.next();
    LW_CHECK(a0 == b.next());
    LW_CHECK(a0 != c.next());
    Rng s(12345);
    for (int i = 0; i < 1000; ++i) {
        const int v = s.rangei(2, 5);
        LW_CHECK(v >= 2 && v <= 5);
    }
}

static void testArgs() {
    Args a;
    const char* argv[] = {"x", "--scenario", "bench_burst", "--track", "7", "--res", "1080x2400", "--set", "minFuse=10", "--tier", "low"};
    LW_CHECK(parseArgs(11, const_cast<char**>(argv), a));
    LW_CHECK(!std::strcmp(a.scenario, "bench_burst") && a.track == 7 && a.resW == 1080 && a.resH == 2400 && a.tier == 0);
    LW_CHECK(tune.minFuse == 10.0f);
    tune.minFuse = 12.0f;
    Args b;
    const char* bad[] = {"x", "--scenario", "nope"};
    LW_CHECK(!parseArgs(3, const_cast<char**>(bad), b));
    Args c;
    const char* bad2[] = {"x", "--set", "noSuchThing=1"};
    LW_CHECK(!parseArgs(3, const_cast<char**>(bad2), c));
}

static void testPng(const char* dir) {
    u8 px[4 * 3 * 2];
    for (int i = 0; i < 6; ++i) {
        px[i * 4] = u8(i * 40);
        px[i * 4 + 1] = 200;
        px[i * 4 + 2] = 7;
        px[i * 4 + 3] = 255;
    }
    char path[512];
    std::snprintf(path, sizeof path, "%s/test_png.png", dir);
    LW_CHECK(writePng(path, px, 3, 2, false));
}

// The ten Track palettes load, each with three distinct shard hues, none of them the danger colour (GAME_DESIGN 8.3).
static void testPalettes() {
    LW_CHECK(design::kPaletteCount == 12);
    for (int i = 0; i < design::kPaletteCount; ++i) {
        const design::Palette& p = design::kPalettes[i];
        for (int k = 0; k < 3; ++k) {
            const V3 h = p.hue[k];
            LW_CHECK(h.x + h.y + h.z > 0.2f);
            const V3 d = h - design::kDanger;
            LW_CHECK(dot(d, d) > 0.05f);
            for (int j = k + 1; j < 3; ++j) {
                const V3 e = h - p.hue[j];
                LW_CHECK(dot(e, e) > 0.01f);
            }
        }
    }
    LW_CHECK(!std::strcmp(design::kPalettes[0].id, "ultraviolet"));
    LW_CHECK(std::strstr(design::kVectorFont, "A 00 05 16 46 40") != nullptr);
}

// A one-shot scheduled for a song sample starts on that sample (TECH_SPEC 7.4); the band's beat stays the rules' beat after
// ten minutes (TECH_SPEC 7.2); a mix never allocates.
static void testMixer() {
    static audio::Mixer m;
    m.init(48000);
    m.setEnabled(true, false);
    const i64 at = 48000 / 2 + 123;
    m.play(audio::kSndClick, 1.0f, 0, 1, at);
    static float buf[48000 * 2];
    const u64 a0 = allocationCount();
    m.mix(buf, 48000);
    LW_CHECK(allocationCount() == a0);
    int first = -1;
    for (int i = 0; i < 48000 && first < 0; ++i)
        if (std::fabs(buf[i * 2]) > 1e-4f) first = i;
    LW_CHECK(first >= at - 1 && first <= at + 2);
    // The hardest SLAMs' glass cracks bake: 0.9 s each, at their level, and different.
    for (int k = 0; k < 3; ++k) {
        const audio::Sound& s = m.bank().get(audio::kSndCrack0 + k);
        float peak = 0;
        for (int i = 0; i < s.len; ++i) peak = maxv(peak, std::fabs(s.data[i]));
        LW_CHECK(s.len == 48000 * 9 / 10 && peak > 0.80f && peak < 0.86f);
    }
    LW_CHECK(m.bank().get(audio::kSndCrack0).data[2000] != m.bank().get(audio::kSndCrack0 + 1).data[2000]);
    // Ten minutes of the band at Track 6's tempo against the rules' beat phase, tick by tick at the end.
    static audio::Mixer b;
    b.init(48000);
    b.setEnabled(false, true);
    static sim::World w;
    w.init(1, 6, sim::rulesFromTuning());
    b.anchor(0, w.beatInc, 6);
    static float blk[800 * 2];
    for (int t = 0; t < 60 * 60 * 10; ++t) {
        b.mix(blk, 800);
        w.step(sim::Input{});
    }
    const float band = b.beatLevels().beatPhase;
    const float rules = float(double(w.beatPhase) / 4294967296.0);
    LW_CHECK(std::fabs(band - rules) < 1e-3f || std::fabs(band - rules) > 0.999f);
}

// GAME_DESIGN 4.1: a drag moves a column for every 0.9 of a cell; a short tap turns by the half it is on; a flick down SLAMs
// and a gesture that moved never SLAMs; a flick up KEEPs; a finger held a cell below soft-drops.
static void testGesture() {
    Gesture g;
    g.configure(100.0f, 1000.0f);
    g.down(1, 300, 500, 0.0);
    for (int k = 1; k <= 10; ++k) g.move(1, 300.0f + 20.0f * float(k), 500, 0.02 * k);
    g.up(1, 500, 500, 0.3);
    sim::Input in = g.take();
    LW_CHECK(in.dragCols == 2 && in.presses == 0);
    g.down(1, 800, 500, 1.0);
    g.up(1, 802, 501, 1.1);
    LW_CHECK(g.take().presses == sim::kPressCW);
    g.down(1, 200, 500, 2.0);
    g.up(1, 200, 500, 2.05);
    LW_CHECK(g.take().presses == sim::kPressCCW);
    g.down(1, 500, 300, 3.0);
    g.move(1, 500, 400, 3.03);
    g.move(1, 500, 620, 3.08);
    g.up(1, 500, 650, 3.1);
    LW_CHECK(g.take().presses == sim::kPressSlam);
    {
        // How hard (dp a second; dp 1 here): this flick (4400 at its end) is about the standard (flickRef 4500), the default
        // impact; one nearly three times as fast hits as hard as it gets; a flick just fast enough to SLAM hits softly.
        const float normal = g.takeSlamForce();
        LW_CHECK(normal > 0.85f && normal < 1.15f);
        LW_CHECK(g.takeSlamForce() == 0.0f);
        g.down(1, 500, 300, 7.0);
        g.move(1, 500, 450, 7.01);
        g.move(1, 500, 700, 7.03);
        g.up(1, 500, 720, 7.04);
        LW_CHECK(g.take().presses == sim::kPressSlam);
        LW_CHECK(g.takeSlamForce() > 1.8f);
        g.down(1, 500, 300, 8.0);
        g.move(1, 500, 400, 8.04);
        g.move(1, 500, 500, 8.08);
        g.move(1, 500, 610, 8.12);
        g.up(1, 500, 615, 8.13);
        LW_CHECK(g.take().presses == sim::kPressSlam);
        LW_CHECK(g.takeSlamForce() < 0.8f);
    }
    g.down(1, 500, 700, 4.0);
    g.move(1, 500, 560, 4.04);
    g.move(1, 500, 380, 4.08);
    g.up(1, 500, 370, 4.1);
    LW_CHECK(g.take().presses == sim::kPressKeep);
    g.down(1, 300, 300, 5.0);
    g.move(1, 420, 300, 5.05);
    g.move(1, 420, 700, 5.10);
    in = g.take();
    LW_CHECK(!(in.presses & sim::kPressSlam));
    g.up(1, 420, 700, 5.2);
    g.down(1, 500, 300, 6.0);
    g.move(1, 500, 330, 6.2);
    g.move(1, 500, 420, 6.6);
    LW_CHECK(g.take().soft);
    g.up(1, 500, 420, 6.7);
}

static void testSave(const char* dir) {
    SaveData s;
    s.furthestTrack = 7;
    s.startTrack = 3;
    s.best[2] = 123456789012LL;
    s.syncMs = -40;
    s.tier = 1;
    s.buttons = true;
    s.hints = 5;
    s.musicPct = 35;
    char path[512];
    std::snprintf(path, sizeof path, "%s/test_save.txt", dir);
    LW_CHECK(writeSave(path, s));
    SaveData r;
    LW_CHECK(loadSave(path, r));
    LW_CHECK(r.furthestTrack == 7 && r.startTrack == 3 && r.best[2] == 123456789012LL && r.syncMs == -40 && r.tier == 1 && r.buttons &&
             r.hints == 5 && r.musicPct == 35);
    // An old save's MUSIC switch: off stays off, on takes the default volume.
    FILE* f = std::fopen(path, "wb");
    std::fputs("music=0\n", f);
    std::fclose(f);
    LW_CHECK(loadSave(path, r) && r.musicPct == 0);
    f = std::fopen(path, "wb");
    std::fputs("music=1\n", f);
    std::fclose(f);
    LW_CHECK(loadSave(path, r) && r.musicPct == 100);
    f = std::fopen(path, "wb");  // the old 5x scale: off stays off, any other level becomes the new default
    std::fputs("music_volume=0\n", f);
    std::fclose(f);
    LW_CHECK(loadSave(path, r) && r.musicPct == 0);
    f = std::fopen(path, "wb");
    std::fputs("music_volume=50\n", f);
    std::fclose(f);
    LW_CHECK(loadSave(path, r) && r.musicPct == 100);
    f = std::fopen(path, "wb");
    std::fputs("furthest=99\n", f);
    std::fclose(f);
    LW_CHECK(!loadSave(path, r) && r.furthestTrack == 1);
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    testRng();
    testArgs();
    testPng(dir);
    testPalettes();
    runSimTests();
    testMixer();
    testGesture();
    testSave(dir);
    std::printf("tests: %d checks, %d failed\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
