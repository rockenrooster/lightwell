#include "game/game.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "core/clock.h"
#include "core/log.h"
#include "core/rng.h"
#include "game/design_data.h"
#include "gfx/gl.h"

namespace lw {

namespace {
Rng g_rng(17);
}

void formatThousands(long long v, char* buf, int n) {
    char raw[32];
    std::snprintf(raw, sizeof raw, "%lld", v < 0 ? -v : v);
    const int len = int(std::strlen(raw));
    int o = 0;
    if (v < 0 && o < n - 1) buf[o++] = '-';
    for (int i = 0; i < len && o < n - 1; ++i) {
        if (i > 0 && (len - i) % 3 == 0 && o < n - 1) buf[o++] = ',';
        buf[o++] = raw[i];
    }
    buf[o] = 0;
}

bool Game::init(const Args& args, const GameEnv& env) {
    args_ = args;
    env_ = env;
    layout_ = {env.frameW, env.frameH, env.dpScale, env.safe};
    mixer_.init(48000, 0);
    mixer_.setTone(args.tone);
    if (!std::strcmp(args.scenario, "bench_idle")) burst(float(env.frameW) * 0.5f, float(env.frameH) * 0.5f, 200);
    return true;
}

bool Game::initGraphics() {
    if (!renderer_.init(env_.frameW, env_.frameH)) return false;
    graphicsReady_ = true;
    return true;
}

void Game::destroyGraphics() {
    renderer_.destroy();
    graphicsReady_ = false;
}

void Game::resize(const GameEnv& env) {
    env_ = env;
    layout_ = {env.frameW, env.frameH, env.dpScale, env.safe};
}

void Game::burst(float x, float y, int n) {
    const design::Palette& p = design::kPalettes[0];
    for (int i = 0; i < n; ++i) {
        Spark* s = nullptr;
        if (sparkCount_ < kSparks) s = &sparks_[sparkCount_++];
        else s = &sparks_[g_rng.rangei(0, kSparks - 1)];
        const float a = g_rng.range(0, 2 * kPi), v = g_rng.range(150, 900) * layout_.dp / 2.5f;
        const int k = g_rng.rangei(0, 2);
        *s = {x, y, std::cos(a) * v, std::sin(a) * v, g_rng.range(0.4f, 1.1f), 0, lerp(p.hue[k], p.partner[k], g_rng.f01())};
    }
}

void Game::pointer(const PointerEvent& e) {
    if (e.type == PtrType::Down) burst(e.x, e.y, 60);
}

void Game::key(Key k, bool down) {
    if (k == Key::Back && down) quit_ = true;
}

void Game::background() { LW_TAG("LWLIFE", "game: paused"); }
void Game::foreground() { LW_TAG("LWLIFE", "game: resumed"); }

void Game::tick() {
    const double t0 = nowSeconds();
    const float dt = 1.0f / 60.0f;
    int o = 0;
    for (int i = 0; i < sparkCount_; ++i) {
        Spark s = sparks_[i];
        s.age += dt;
        if (s.age >= s.life) continue;
        s.vx *= 1.0f - 2.5f * dt;
        s.vy = s.vy * (1.0f - 2.5f * dt) + 400.0f * dt;
        s.x += s.vx * dt;
        s.y += s.vy * dt;
        sparks_[o++] = s;
    }
    sparkCount_ = o;
    if (!std::strcmp(args_.scenario, "bench_idle") && frame_ % 20 == 0)
        burst(g_rng.range(0, float(env_.frameW)), g_rng.range(0, float(env_.frameH)), 40);
    lastTick_ = float(nowSeconds() - t0);
}

void Game::update(float dt, float alpha) {
    alpha_ = alpha;
    time_ += dt;
}

void Game::frameShown(float) {}

void Game::render(unsigned fbo, int w, int h) {
    ++frame_;
    const design::Palette& p = design::kPalettes[0];
    FrameDraw d;
    std::memset(&d.fu, 0, sizeof d.fu);
    d.fu.time = V4(float(time_), alpha_, 0, 0);
    d.fu.hdr = V4(1, float(minv(w, h)) / 1080.0f, 1, 0);
    d.clear = p.bg0;
    lines_.clear();
    glows_.clear();
    hud_.clear();
    hudGlows_.clear();
    // A soft bg1 glow behind the title, and the sparks.
    glows_.glow({float(w) * 0.5f, float(h) * 0.45f}, float(minv(w, h)) * 0.9f, p.bg1 * 6.0f);
    for (int i = 0; i < sparkCount_; ++i) {
        const Spark& s = sparks_[i];
        const float fade = 1.0f - s.age / s.life;
        const V3 c = s.col * (4.0f * fade * fade);
        const float len = 0.03f;
        lines_.line({s.x - s.vx * len, s.y - s.vy * len}, {s.x, s.y}, 1.4f * layout_.dp / 2.5f, c * 0.3f, c, 0, 0);
    }
    // The title in RAVEFORM's stroke font: lit in the scene (it blooms) for P0.
    TextStyle ts;
    ts.cap = float(w) * 0.085f;
    ts.top = V3(1, 1, 1) * 3.0f;
    ts.bottom = p.accent * 3.0f;
    renderer_.font().draw(lines_, float(w) * 0.5f, float(h) * 0.45f, ts, "LIGHTWELL", TextAlign::Center);
    TextStyle small;
    small.cap = float(w) * 0.03f;
    small.top = small.bottom = p.accent;
    small.skirt = 3.0f;
    char buf[64];
    std::snprintf(buf, sizeof buf, "P0  %s", renderer_.hdrName());
    renderer_.font().draw(hud_, float(w) * 0.5f, float(h) * 0.45f + float(w) * 0.08f, small, buf, TextAlign::Center);
    d.lines = &lines_;
    d.glows = &glows_;
    d.hudLines = &hud_;
    d.hudGlows = &hudGlows_;
    d.comp.exposure = design::kExposure;
    d.comp.bloomStrength = design::kBloomStrength;
    d.comp.vignette = design::kVignette;
    d.comp.fxaa = false;
    d.frameIndex = frame_;
    renderer_.draw(d, fbo, w, h);
}

}  // namespace lw
