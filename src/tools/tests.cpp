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
#include "game/design_data.h"

namespace {
int g_failures = 0, g_checks = 0;
}

#define LW_CHECK(cond)                                                              \
    do {                                                                            \
        ++g_checks;                                                                 \
        if (!(cond)) {                                                              \
            ++g_failures;                                                           \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);             \
        }                                                                           \
    } while (0)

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

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    testRng();
    testArgs();
    testPng(dir);
    testPalettes();
    std::printf("tests: %d checks, %d failed\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
