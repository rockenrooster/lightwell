#pragma once
// The game (TECH_SPEC 9): screens, the world, the view and their drawing. App drives it. (P0: the empty frame.)

#include "audio/mixer.h"
#include "core/args.h"
#include "game/hud.h"
#include "game/input.h"
#include "game/refresh.h"
#include "game/ui.h"
#include "gfx/renderer.h"

namespace lw {

struct GameEnv {
    int frameW = 0, frameH = 0;
    float dpScale = 1;
    SafeArea safe;
    bool android = false;
    float refreshHz = 60;
};

class Game {
public:
    bool init(const Args& args, const GameEnv& env);
    bool initGraphics();
    void destroyGraphics();
    void resize(const GameEnv& env);

    void pointer(const PointerEvent& e);
    void key(Key k, bool down);
    void background();
    void foreground();

    void tick();
    void update(float dt, float alpha);
    void frameShown(float intervalSeconds);
    void render(unsigned fbo, int w, int h);

    bool quitRequested() const { return quit_; }
    int exitCode() const { return exitCode_; }
    float lastTickSeconds() const { return lastTick_; }
    int drawCalls() const { return renderer_.lastDrawCalls(); }
    int cells() const { return 0; }
    int debris() const { return 0; }
    int sparks() const { return sparkCount_; }
    audio::Mixer& mixer() { return mixer_; }
    int lintProblems() const { return lintProblems_; }
    bool lintRan() const { return lintRan_; }
    int hapticsSent() const { return 0; }
    int hapticPeakPerSecond() const { return 0; }
    const char* hdrName() const { return renderer_.hdrName(); }

private:
    Args args_;
    GameEnv env_;
    Layout layout_;
    bool quit_ = false;
    int exitCode_ = 0;
    float lastTick_ = 0;
    float alpha_ = 1;
    double time_ = 0;
    int frame_ = 0;
    int lintProblems_ = 0;
    bool lintRan_ = false;
    bool graphicsReady_ = false;
    audio::Mixer mixer_;
    Renderer renderer_;
    Ui ui_;
    UiBatch uiBatch_;
    CapsuleList lines_, hud_;
    GlowList glows_, hudGlows_;
    struct Spark {
        float x, y, vx, vy, life, age;
        V3 col;
    };
    static constexpr int kSparks = 600;
    Spark sparks_[kSparks];
    int sparkCount_ = 0;
    void burst(float x, float y, int n);
};

}  // namespace lw
