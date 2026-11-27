#pragma once
// The game (TECH_SPEC 9): screens, the rules, the view, sound and touch, and their drawing. App drives it.

#include "audio/mixer.h"
#include "core/args.h"
#include "game/feedback.h"
#include "game/gesture.h"
#include "game/hud.h"
#include "game/input.h"
#include "game/refresh.h"
#include "game/save.h"
#include "game/ui.h"
#include "game/view.h"
#include "gfx/renderer.h"
#include "sim/bot.h"
#include "sim/world.h"

namespace lw {

struct GameEnv {
    int frameW = 0, frameH = 0;
    float dpScale = 1;
    SafeArea safe;
    bool android = false;
    float refreshHz = 60;
};

enum class Screen { Notice, Title, Play, Pause, Results, Settings };
const char* screenName(Screen s);

class Game {
public:
    bool init(const Args& args, const GameEnv& env);
    // After the audio device opened (or not): the song clock runs on it, ahead of the speaker by `latencySeconds`.
    void setAudio(bool open, float latencySeconds);
    bool initGraphics();
    void destroyGraphics();
    void resize(const GameEnv& env);

    void pointer(const PointerEvent& e);
    void key(Key k, bool down);
    void background();
    void foreground();

    // Ticks the rules as far as the song has been heard (or the frame clock in pictures); App calls it once a frame.
    void advance(double frameSeconds, bool fixedStep);
    void update(float dt, float alpha);
    void frameShown(float intervalSeconds);
    void render(unsigned fbo, int w, int h);

    bool quitRequested() const { return quit_; }
    int exitCode() const { return exitCode_; }
    float lastTickSeconds() const { return lastTick_; }
    int drawCalls() const { return renderer_.lastDrawCalls(); }
    int cells() const { return view_.cellsDrawn(); }
    int debris() const { return view_.debrisAlive(); }
    int sparks() const { return view_.sparksAlive(); }
    audio::Mixer& mixer() { return mixer_; }
    int lintProblems() const { return lintProblems_; }
    bool lintRan() const { return lintRan_; }
    int hapticsSent() const { return hapticsSent_; }
    int hapticPeakPerSecond() const { return hapticPeak_; }
    const char* hdrName() const { return renderer_.hdrName(); }
    int tier() const { return view_.tier(); }

private:
    friend struct Pictures;
    // Runs and screens.
    void newRun(int track, bool fade);
    void tickRules();
    void setScreen(Screen s);
    void finishRun();
    void saveNow();
    void applySettings();
    void setTrackLook(int track, bool fade = false);
    sim::Input playerInput();
    BeatEnv beatEnv() const;
    // Drawing over the scene.
    void drawHud();
    void drawScreens(float dt);
    void drawTitle(float dt);
    void drawPause();
    void drawResults();
    void drawSettings(float dt);
    void drawNotice();
    void drawHints();
    void callout(const char* text, V3 colour, float seconds = 0.8f);
    void flowStep();
    void tap(float x, float y);
    // Pictures (pictures.cpp).
    bool setupPicture(const char* name);
    void tickPicture();
    void setWell(const char* const* rows, int n, int hueOffset = 0, bool perRow = false);
    void setupBenchBurst();

    Args args_;
    GameEnv env_;
    Layout layout_;
    bool quit_ = false;
    int exitCode_ = 0;
    float lastTick_ = 0;
    float alpha_ = 1;
    bool graphicsReady_ = false;

    sim::World world_;
    sim::Rules rules_;
    sim::Bot bot_;
    bool useBot_ = false;
    View view_;
    Renderer renderer_;
    Gesture gesture_;
    Ui ui_;
    UiBatch uiBatch_, uiTop_;
    CapsuleList hud_;
    GlowList hudGlows_;
    audio::Mixer mixer_;
    Feedback feedback_;
    SaveData save_;
    char savePath_[512] = "";
    bool saveEnabled_ = true;

    enum class Mode { Play, Picture, Bench, Idle } mode_ = Mode::Play;
    Screen screen_ = Screen::Title;
    Screen settingsReturn_ = Screen::Title;
    float screenTime_ = 0;
    float overTime_ = -1;       // seconds since the top (the lights going out)
    int startTrack_ = 1;
    int lastTrack_ = 1;
    double tickAcc_ = 0;        // the frame clock's backlog when no song clock runs
    i64 ticksRun_ = 0;
    bool running_ = false;      // the rules tick (play, the attract run)
    bool attract_ = false;      // the bot playing behind the title
    bool newBestShown_ = false;
    i64 bestAtStart_ = 0;
    float time_ = 0;
    float frameMs_ = 16.7f;
    bool debugReadout_ = false;
    int frame_ = 0;
    int lintProblems_ = 0;
    bool lintRan_ = false;
    int hapticsSent_ = 0, hapticPeak_ = 0;
    static constexpr int kHapticRing = 24;
    double hapticRing_[kHapticRing] = {};
    int levelFrames_ = 0, levelLate_ = 0;
    bool updateAsked_ = false;
    int probeTier_ = -1, probeFrames_ = 0, probeLate_ = 0;  // the first launch's tier probe (TECH_SPEC 5.9)
    int updateOverride_ = 0;
    char pictureName_[40] = "";
    int pictureTick_ = 0;
    bool pictureRules_ = false;  // the picture runs the rules (strips)
    // Callouts over the well (GAME_DESIGN 8.5).
    struct Callout {
        char text[32];
        V3 colour;
        float t, life;
    } callout_[3];
    int calloutN_ = 0;
    // Hints for a new player (GAME_DESIGN 10): DRAG, TAP TO TURN, FLICK DOWN.
    int hint_ = -1;
    float hintTime_ = 0;
    // Keys held (GAME_DESIGN 4.2).
    bool keyLeft_ = false, keyRight_ = false, keyDown_ = false;
    u8 keyPresses_ = 0;
    float slamForce_ = 1;
    bool musicUnsaved_ = false;  // the MUSIC slider moved: saved when it is let go  // how hard the next SLAM hits (a flick's speed; 1 for a key, the button, the bot)
    // The pause ring, the DROP button and KEEP's slot, pressed by touch.
    i64 uiFingers_[6] = {};
    int uiFingerCount_ = 0;
    bool confirmReset_ = false;
    float holdProgress_ = 0;
    // The flow test.
    int flowStep_ = 0, flowWait_ = 0, flowFailures_ = 0, flowChecks_ = 0;
    bool flowTapPending_ = false;
    float flowX_ = 0, flowY_ = 0;
};

}  // namespace lw
