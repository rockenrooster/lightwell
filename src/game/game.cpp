#include "game/game.h"

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "core/clock.h"
#include "core/log.h"
#include "core/tuning.h"
#include "game/design_data.h"
#include "game/tracks.h"
#include "gfx/gl.h"
#include "platform/platform.h"

namespace lw {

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

const char* screenName(Screen s) {
    static const char* const names[] = {"NOTICE", "TITLE", "PLAY", "PAUSE", "RESULTS", "SETTINGS"};
    return names[int(s)];
}

namespace {
// Not on the stack: big (the event log and the burst cells).
i64 g_anchor = 0;       // the song sample of the run's tick 0
bool g_songClock = false;
float g_latency = 0.08f;
bool g_audioOpen = false;
}  // namespace

void Game::setAudio(bool open, float latencySeconds) {
    g_audioOpen = open;
    g_latency = latencySeconds;
}

bool Game::init(const Args& args, const GameEnv& env) {
    args_ = args;
    env_ = env;
    layout_ = {env.frameW, env.frameH, env.dpScale, env.safe};
    const bool bench = !std::strncmp(args.scenario, "bench_", 6);
    saveEnabled_ = !args.fresh && !args.picture[0] && !bench && !args.bot[0];
    if (char* pref = SDL_GetPrefPath("lightwell", "lightwell")) {
        std::snprintf(savePath_, sizeof savePath_, "%ssave.txt", pref);
        SDL_free(pref);
    }
    if (saveEnabled_ && savePath_[0]) {
        platform::restoreFile(savePath_);
        if (!loadSave(savePath_, save_)) LW_LOG("save: none or damaged at %s; defaults", savePath_);
        else LW_LOG("save: furthest Track %d, start %d, best %lld", save_.furthestTrack, save_.startTrack, (long long)save_.best[0]);
    }
    if (args.reduceFlashing) save_.reduceFlashing = true;
    {
        const double t0 = nowSeconds();
        mixer_.init(48000);
        LW_LOG("audio: glass bank built in %.0f ms", (nowSeconds() - t0) * 1000.0);
    }
    feedback_.init(&mixer_);
    mixer_.setTone(args.tone);
    applySettings();

    // The effects tier (TECH_SPEC 5.9): the argument, the setting, the first launch's probe, else by platform.
    int tier = args.tier >= 0 ? args.tier : save_.tier >= 0 ? save_.tier : save_.probedTier >= 0 ? save_.probedTier : -1;
    if (tier < 0) tier = args.picture[0] ? 2 : platform::isWeb() ? (env.android ? 1 : 2) : env.android ? 1 : 2;
    view_.init(env.frameW, env.frameH, env.dpScale, env.safe, tier);
    view_.reduceFlashing = save_.reduceFlashing;
    rules_ = sim::rulesFromTuning();

    if (!std::strcmp(args.scenario, "sim_hash")) {
        // The determinism hash on this device (scripts\simhash-android.ps1): seed 1, Track 1, 10,000 ticks of the play bot.
        world_.init(1, 1, rules_);
        bot_.init(sim::BotPolicy::Play, 1);
        for (int t = 0; t < 10000; ++t) world_.step(bot_.think(world_));
        LW_TAG("LWSIM", "determinism seed 1: hash %016llx", (unsigned long long)world_.hash());
        quit_ = true;
        return true;
    }
    if (args.picture[0]) {
        mode_ = Mode::Picture;
        std::snprintf(pictureName_, sizeof pictureName_, "%s", args.picture);
        if (!setupPicture(args.picture)) {
            LW_ERR("unknown picture %s", args.picture);
            return false;
        }
        return true;
    }
    if (!std::strcmp(args.scenario, "bench_idle")) {
        mode_ = Mode::Idle;
        world_.init(1, args.track > 0 ? args.track : 1, rules_);
        setTrackLook(world_.track);
        return true;
    }
    if (!std::strcmp(args.scenario, "bench_burst")) {
        mode_ = Mode::Bench;
        setupBenchBurst();
        return true;
    }
    if (!std::strcmp(args.scenario, "bench_play")) {
        mode_ = Mode::Bench;
        bot_.init(sim::BotPolicy::Play, 1);
        useBot_ = true;
        newRun(args.track > 0 ? args.track : 1, false);
        setScreen(Screen::Play);
        return true;
    }
    mode_ = Mode::Play;
    startTrack_ = args.track > 0 ? args.track : clampv(save_.startTrack, 1, save_.furthestTrack);
    if (args.bot[0]) {
        sim::BotPolicy p;
        if (sim::botFromName(args.bot, p)) {
            bot_.init(p, args.seed >= 0 ? u64(args.seed) : 1u);
            useBot_ = true;
        }
    }
    world_.init(1, startTrack_, rules_);
    setTrackLook(startTrack_);
    if (env.android && save_.tier < 0 && save_.probedTier < 0 && !args.flowTest && !useBot_ && args.tier < 0) {
        probeTier_ = 2;
        probeFrames_ = probeLate_ = 0;
        view_.setTier(2);
        mode_ = Mode::Bench;
        setupBenchBurst();
        LW_TAG("LWLIFE", "tier probe: starting at High");
        return true;
    }
    if (args.flowTest) {
        flowStep_ = 1;
        setScreen(Screen::Title);
    } else if (useBot_) {
        newRun(startTrack_, false);
        setScreen(Screen::Play);
    } else {
        setScreen(save_.noticeSeen ? Screen::Title : Screen::Notice);
        // The title's attract run: the bot plays behind the menu (GAME_DESIGN 10, P5).
        attract_ = true;
        bot_.init(sim::BotPolicy::Play, 7);
        newRun(1, false);
    }
    return true;
}

void Game::applySettings() {
    // The slider's 100% is the band at a fifth of its level (the owner, 2026-11-26: "20% should be the new 100%").
    constexpr float kMusicFull = 0.2f;
    mixer_.setEnabled(save_.sound, float(save_.musicPct) / 100.0f * kMusicFull);
    feedback_.setEnabled(save_.sound, save_.haptics);
    view_.reduceFlashing = save_.reduceFlashing;
    tune.dragCell = 0.9f * 100.0f / float(clampv(save_.dragPct, 50, 200));
    tune.audioLatencyMs = float(save_.syncMs);
}

void Game::saveNow() {
    if (!saveEnabled_ || !savePath_[0]) return;
    if (!writeSave(savePath_, save_)) LW_WARN("save: could not write %s", savePath_);
    else platform::persistFile(savePath_);
}

void Game::setTrackLook(int track, bool fade) {
    lastTrack_ = track;
    view_.setTrack(track, fade);
    if (graphicsReady_) renderer_.world().setLook(vaultLook(track));
}

void Game::newRun(int track, bool fade) {
    (void)fade;
    const u64 seed = args_.seed >= 0 ? u64(args_.seed) : u64(nowSeconds() * 1000.0) ^ 0x5EEDu;
    rules_ = sim::rulesFromTuning();
    world_.init(mode_ == Mode::Bench || useBot_ || attract_ ? (args_.seed >= 0 ? u64(args_.seed) : 1u) : seed, track, rules_);
    view_.reset();
    setTrackLook(world_.track);
    gesture_.cancel();
    keyPresses_ = 0;
    overTime_ = -1;
    newBestShown_ = false;
    bestAtStart_ = save_.best[clampv(track, 1, 10) - 1];
    calloutN_ = 0;
    running_ = true;
    tickAcc_ = 0;
    // The song: the run's tick 0 is the song's sample now (as far as it has been heard).
    g_songClock = g_audioOpen && !args_.fixedStep && mode_ != Mode::Picture;
    if (g_songClock) {
        const double heard = double(mixer_.songSamples()) + (nowSeconds() - mixer_.songStamp()) * 48000.0;
        g_anchor = i64(heard - double(g_latency + tune.audioLatencyMs / 1000.0f) * 48000.0);
        if (g_anchor < 0) g_anchor = 0;
    } else {
        g_anchor = mixer_.songSamples();
    }
    mixer_.anchor(g_anchor, world_.beatInc, world_.track);
    mixer_.pause(false);
    mixer_.danger(0);
    LW_TAG("LWLIFE", "run: Track %d, seed %llu, song anchor %lld", track, (unsigned long long)seed, (long long)g_anchor);
}

bool Game::initGraphics() {
    if (!renderer_.init(env_.frameW, env_.frameH)) return false;
    graphicsReady_ = true;
    renderer_.world().setLook(vaultLook(lastTrack_));
    checkGl("Game::initGraphics");
    return true;
}

void Game::destroyGraphics() {
    renderer_.destroy();
    graphicsReady_ = false;
}

void Game::resize(const GameEnv& env) {
    env_ = env;
    if (save_.refresh60 && args_.fps <= 0.0f) env_.refreshHz = minv(env_.refreshHz, 60.0f);
    layout_ = {env.frameW, env.frameH, env.dpScale, env.safe};
    view_.resize(env.frameW, env.frameH, env.dpScale, env.safe);
}

void Game::key(Key k, bool down) {
    switch (k) {
        case Key::Back:
            if (!down) break;
            if (mode_ != Mode::Play) {
                quit_ = true;
                break;
            }
            switch (screen_) {
                case Screen::Play: setScreen(Screen::Pause); break;
                case Screen::Pause: setScreen(Screen::Play); break;
                case Screen::Settings: setScreen(settingsReturn_); break;
                case Screen::Results: setScreen(Screen::Title); break;
                case Screen::Notice: setScreen(Screen::Title); break;
                case Screen::Title: quit_ = true; break;
            }
            break;
        case Key::Pause:
            if (down && screen_ == Screen::Play) setScreen(Screen::Pause);
            break;
        case Key::Left: keyLeft_ = down; break;
        case Key::Right: keyRight_ = down; break;
        case Key::Down: keyDown_ = down; break;
        case Key::TurnCW:
            if (down) keyPresses_ |= sim::kPressCW;
            break;
        case Key::TurnCCW:
            if (down) keyPresses_ |= sim::kPressCCW;
            break;
        case Key::Slam:
            if (down) {
                keyPresses_ |= sim::kPressSlam;
                if (screen_ == Screen::Title) {
                    newRun(startTrack_, true);
                    setScreen(Screen::Play);
                }
            }
            break;
        case Key::Keep:
            if (down) keyPresses_ |= sim::kPressKeep;
            break;
        case Key::Drop:
            if (down) {
                if (screen_ == Screen::Play) keyPresses_ |= sim::kPressDrop;
                else if (screen_ == Screen::Title) {
                    attract_ = false;
                    useBot_ = false;
                    newRun(startTrack_, true);
                    setScreen(Screen::Play);
                } else if (screen_ == Screen::Results) {
                    newRun(startTrack_, true);
                    setScreen(Screen::Play);
                }
            }
            break;
        case Key::Debug:
            if (down) debugReadout_ = !debugReadout_;
            break;
    }
}

void Game::pointer(const PointerEvent& e) {
    auto removeFrom = [](i64* list, int& n, i64 id) {
        for (int i = 0; i < n; ++i)
            if (list[i] == id) {
                for (int j = i; j + 1 < n; ++j) list[j] = list[j + 1];
                --n;
                return true;
            }
        return false;
    };
    const double t = e.t > 0 ? e.t : nowSeconds();  // (a gesture's samples all come from one clock: the events')
    if (e.type == PtrType::Down) {
        // UI first: a touch that begins on a control belongs to the UI until it ends.
        if (ui_.pointerDown(e.id, e.x, e.y)) {
            if (uiFingerCount_ < 6) uiFingers_[uiFingerCount_++] = e.id;
            return;
        }
        if (screen_ == Screen::Play && mode_ != Mode::Picture) gesture_.down(e.id, e.x, e.y, t);
        return;
    }
    if (e.type == PtrType::Move) {
        ui_.pointerMove(e.id, e.x, e.y);
        if (screen_ == Screen::Play) gesture_.move(e.id, e.x, e.y, t);
        return;
    }
    if (removeFrom(uiFingers_, uiFingerCount_, e.id)) {
        ui_.pointerUp(e.id, e.x, e.y);
        return;
    }
    if (screen_ == Screen::Play) gesture_.up(e.id, e.x, e.y, t);
}

void Game::background() {
    LW_TAG("LWLIFE", "game: paused");
    if (mode_ == Mode::Play && screen_ == Screen::Play) setScreen(Screen::Pause);
    gesture_.cancel();
    uiFingerCount_ = 0;
    saveNow();
}

void Game::foreground() { LW_TAG("LWLIFE", "game: resumed on %s", screenName(screen_)); }

void Game::setScreen(Screen s) {
    if (s != screen_ && mode_ == Mode::Play) LW_TAG("LWLIFE", "screen %s -> %s", screenName(screen_), screenName(s));
    const Screen was = screen_;
    screen_ = s;
    screenTime_ = 0;
    confirmReset_ = false;
    gesture_.cancel();
    // PAUSE stops the song's clock and keeps the pad alone; RESUME counts one bar in (the band picks up on its bar).
    if (s == Screen::Pause) mixer_.pause(true);
    if (was == Screen::Pause && s == Screen::Play) mixer_.pause(false);
    running_ = s == Screen::Play || (attract_ && (s == Screen::Title || s == Screen::Notice || s == Screen::Settings)) ||
               mode_ == Mode::Bench;
    if (s == Screen::Title && was != Screen::Title && was != Screen::Settings && was != Screen::Notice && mode_ == Mode::Play) {
        attract_ = true;
        useBot_ = true;
        bot_.init(sim::BotPolicy::Play, 7);
        newRun(1, false);
        running_ = true;
    }
}

sim::Input Game::playerInput() {
    sim::Input in = gesture_.take();
    if (const float f = gesture_.takeSlamForce(); f > 0) slamForce_ = f;
    in.left = keyLeft_;
    in.right = keyRight_;
    in.soft = in.soft || keyDown_;
    in.presses |= keyPresses_;
    keyPresses_ = 0;
    return in;
}

void Game::advance(double frameSeconds, bool fixedStep) {
    lastTick_ = 0;
    if (mode_ == Mode::Picture) {
        tickPicture();
        return;
    }
    if (args_.flowTest) flowStep();
    if (!running_ || world_.phase == sim::Phase::Over) {
        if (world_.phase == sim::Phase::Over) {
            // The top: the rules stop; the view keeps going (the lights going out).
            if (overTime_ < 0) overTime_ = 0;
        }
        return;
    }
    int n = 0;
    if (g_songClock && !fixedStep && mixer_.mixCalls() > 0) {
        // The song's heard position (TECH_SPEC 7.2): samples mixed, moved on by the time since, less the output latency.
        const double heard = double(mixer_.songSamples()) + (nowSeconds() - mixer_.songStamp()) * 48000.0 -
                             double(g_latency + tune.audioLatencyMs / 1000.0f) * 48000.0;
        const i64 target = i64((heard - double(g_anchor)) / 800.0);
        i64 behind = target - world_.tick;
        if (behind > 30) {
            // A stall: drop the gap and re-anchor the band to the rules.
            g_anchor = i64(heard) - i64(world_.tick) * 800;
            mixer_.anchor(g_anchor, world_.beatInc, world_.track);
            LW_WARN("song clock: %lld ticks behind; re-anchored", (long long)behind);
            behind = 1;
        }
        n = int(clampv<i64>(behind, 0, 4));
    } else {
        tickAcc_ += fixedStep ? 1.0 / 60.0 : frameSeconds * double(args_.speed);
        while (tickAcc_ >= 1.0 / 60.0 && n < 4) {
            tickAcc_ -= 1.0 / 60.0;
            ++n;
        }
        if (tickAcc_ > 1.0 / 60.0) tickAcc_ = 1.0 / 60.0;
    }
    const double t0 = nowSeconds();
    for (int i = 0; i < n; ++i) {
        const double s = nowSeconds();
        tickRules();
        lastTick_ = maxv(lastTick_, float(nowSeconds() - s));
        if (world_.phase == sim::Phase::Over) break;
    }
    (void)t0;
}

void Game::tickRules() {
    sim::Input in = useBot_ ? bot_.think(world_) : playerInput();
    if (useBot_) {
        // Keys still steer while a bot plays in a picture or the attract run: none.
        gesture_.take();
        keyPresses_ = 0;
    }
    world_.step(in);
    ++ticksRun_;
    view_.slamForce = useBot_ ? 1.0f : slamForce_;
    feedback_.slamForce = view_.slamForce;
    view_.onTick(world_, in);
    if (in.presses & sim::kPressSlam) slamForce_ = 1;
    feedback_.onTick(world_, g_anchor);
    for (int e = 0; e < world_.eventCount; ++e) {
        const sim::Event& ev = world_.events[e];
        switch (ev.type) {
            case sim::EvBurst:
                if (ev.b >= 2) {
                    char b[32];
                    std::snprintf(b, sizeof b, "X%d CHAIN", ev.b);  // (the stroke font has no multiplication sign)
                    callout(b, V3(1, 0.85f, 0.4f));
                } else if (ev.a >= 4) {
                    char b[32];
                    std::snprintf(b, sizeof b, "%d ROWS", ev.a);
                    callout(b, V3(1, 1, 1));
                }
                break;
            case sim::EvEmpty: callout("EMPTY WELL", V3(1, 1, 1), 1.2f); break;
            case sim::EvDropFired: callout("DROP TIME", design::kGold, 1.2f); break;
            case sim::EvTrack: {
                setTrackLook(world_.track, true);
                char b[40];
                std::snprintf(b, sizeof b, "TRACK %d  %s", world_.track, trackDef(world_.track).name);
                callout(b, V3(1, 1, 1), 2.0f);
                if (mode_ == Mode::Play && !attract_ && !useBot_ && world_.track > save_.furthestTrack && !world_.setComplete) {
                    save_.furthestTrack = world_.track;
                    saveNow();
                }
                break;
            }
            case sim::EvSetComplete:
                callout("SET COMPLETE", design::kGold, 3.0f);
                if (mode_ == Mode::Play && !attract_ && !useBot_) {
                    save_.furthestTrack = 10;
                    saveNow();
                }
                break;
            case sim::EvArrived:
                // A new player's first shards (GAME_DESIGN 10): DRAG, TAP TO TURN, FLICK DOWN.
                if (mode_ == Mode::Play && !attract_ && !useBot_ && hint_ < 0) {
                    for (int h = 0; h < 3; ++h)
                        if (!(save_.hints & (1u << h))) {
                            hint_ = h;
                            hintTime_ = 0;
                            break;
                        }
                }
                break;
            case sim::EvMoved:
                if (hint_ == 0) save_.hints |= 1u, hint_ = -1;
                break;
            case sim::EvTurned:
                if (hint_ == 1) save_.hints |= 2u, hint_ = -1;
                break;
            case sim::EvLocked:
                if (hint_ == 2 && ev.a) save_.hints |= 4u, hint_ = -1;
                break;
            case sim::EvOver: finishRun(); break;
            default: break;
        }
    }
    if (mode_ == Mode::Play && !attract_ && !useBot_ && !newBestShown_ && bestAtStart_ > 0 && world_.score > bestAtStart_) {
        newBestShown_ = true;
        callout("NEW BEST", design::kGold, 1.4f);
        {
            // On the bar's chord root, as feedback.cpp's sounds (62: the reference note, D4).
            int chord[4], root;
            mixer_.chord(chord, root);
            float r = std::pow(2.0f, float(root + chord[0] - 62) / 12.0f);
            while (r >= 1.5f) r *= 0.5f;
            while (r < 0.75f) r *= 2.0f;
            mixer_.play(audio::kSndNewBest, 0.7f, 0, r, -1);
        }
    }
}

void Game::finishRun() {
    overTime_ = 0;
    if (mode_ != Mode::Play || attract_ || args_.bot[0]) return;  // (the flow test's bot counts: it plays the run)
    const int t = clampv(world_.startTrack, 1, 10) - 1;
    if (world_.score > save_.best[t]) save_.best[t] = world_.score;
    save_.longestChain = maxv(save_.longestChain, world_.longestChain);
    save_.largestBurst = maxv(save_.largestBurst, world_.largestBurst);
    save_.furthestTrack = maxv(save_.furthestTrack, world_.setComplete ? 10 : world_.track);
    saveNow();
}

void Game::callout(const char* text, V3 colour, float seconds) {
    Callout c;
    std::snprintf(c.text, sizeof c.text, "%s", text);
    c.colour = colour;
    c.t = 0;
    c.life = seconds;
    if (calloutN_ < 3) callout_[calloutN_++] = c;
    else {
        callout_[0] = callout_[1];
        callout_[1] = callout_[2];
        callout_[2] = c;
    }
}

BeatEnv Game::beatEnv() const {
    BeatEnv b;
    if (g_songClock && mixer_.mixCalls() > 0) {
        const audio::BeatLevels l = mixer_.beatLevels();
        b.kick = l.kick;
        b.snare = l.snare;
        b.hat = l.hat;
        b.bass = l.bass;
        b.beatPhase = l.beatPhase;
        b.barPhase = l.barPhase;
        return b;
    }
    // Without a song: the rules' beat phase drives the envelopes.
    const float phase = float(double(world_.beatPhase) / 4294967296.0);
    const float beatSec = 60.0f / float(sim::trackBpm(world_.track));
    b.kick = std::exp(-phase * beatSec / 0.11f);
    b.snare = (world_.beats % 2 == 1) ? std::exp(-phase * beatSec / 0.06f) : 0.0f;
    b.hat = std::exp(-std::fmod(phase * 2.0f, 1.0f) * beatSec * 0.5f / 0.06f);
    b.bass = 0.5f + 0.5f * b.kick;
    b.beatPhase = phase;
    b.barPhase = (float(world_.beats % 4) + phase) / 4.0f;
    return b;
}

void Game::frameShown(float intervalSeconds) {
    if (probeTier_ >= 0) {
        // A second a tier (after a quarter second to settle): kept when under 2% of its frames are late.
        ++probeFrames_;
        if (probeFrames_ > 15 && lateFrame(intervalSeconds, env_.refreshHz)) ++probeLate_;
        if (probeFrames_ >= 15 + int(env_.refreshHz)) {
            const int counted = probeFrames_ - 15;
            const bool ok = probeLate_ * 50 < counted;
            LW_TAG("LWLIFE", "tier probe: tier %d, %d of %d frames late", probeTier_, probeLate_, counted);
            if (ok || probeTier_ == 0) {
                save_.probedTier = probeTier_;
                saveNow();
                view_.setTier(probeTier_);
                probeTier_ = -1;
                mode_ = Mode::Play;
                useBot_ = false;
                world_.init(1, startTrack_, rules_);
                setScreen(save_.noticeSeen ? Screen::Title : Screen::Notice);
                attract_ = true;
                useBot_ = true;
                bot_.init(sim::BotPolicy::Play, 7);
                newRun(1, false);
            } else {
                --probeTier_;
                view_.setTier(probeTier_);
                probeFrames_ = probeLate_ = 0;
            }
        }
        return;
    }
    if (screen_ != Screen::Play || mode_ != Mode::Play) return;
    ++levelFrames_;
    if (lateFrame(intervalSeconds, env_.refreshHz)) ++levelLate_;
}

void Game::update(float dt, float alpha) {
    alpha_ = alpha;
    time_ += dt;
    frameMs_ = frameMs_ * 0.9f + dt * 1000.0f * 0.1f;
    screenTime_ += dt;
    if (hint_ >= 0) hintTime_ += dt;
    for (int i = 0; i < calloutN_;) {
        callout_[i].t += dt;
        if (callout_[i].t >= callout_[i].life) {
            for (int j = i; j + 1 < calloutN_; ++j) callout_[j] = callout_[j + 1];
            --calloutN_;
        } else {
            ++i;
        }
    }
    if (overTime_ >= 0) {
        overTime_ += dt;
        // The lights go out over a bar, then the results; the attract run and benchmarks start again.
        if (overTime_ > maxv(2.2f, 240.0f / float(sim::trackBpm(world_.track)) + 0.4f)) {
            if (mode_ == Mode::Bench || attract_ || args_.bot[0]) {
                if (mode_ == Mode::Bench && !std::strcmp(args_.scenario, "bench_burst")) setupBenchBurst();
                else newRun(attract_ ? 1 : world_.startTrack, false);
                overTime_ = -1;
            } else if (screen_ == Screen::Play) {
                setScreen(Screen::Results);
            }
        }
    }
    if (mode_ == Mode::Bench && !std::strcmp(args_.scenario, "bench_burst")) tickPicture();
    gesture_.configure(view_.cam.pixelsPerUnit(length(view_.cam.eye - view_.cam.target)), float(layout_.w), layout_.dp);
    view_.update(dt, world_, beatEnv());
    int kinds[16];
    const int n = feedback_.takeHaptics(kinds, 16);
    for (int i = 0; i < n; ++i) {
        platform::haptic(kinds[i]);
        const double now = nowSeconds();
        hapticRing_[hapticsSent_ % kHapticRing] = now;
        ++hapticsSent_;
        int inLastSecond = 0;
        for (double t : hapticRing_)
            if (t > 0 && now - t < 1.0) ++inLastSecond;
        hapticPeak_ = maxv(hapticPeak_, inLastSecond);
    }
}

void Game::render(unsigned fbo, int w, int h) {
    ++frame_;
    FrameDraw d;
    std::memset(&d.fu, 0, sizeof d.fu);
    const BeatEnv beat = beatEnv();
    // The HUD's minis (KEEP and the coming shards) are glass in the scene: their places from the HUD's layout.
    hud_.clear();
    hudGlows_.clear();
    uiBatch_.clear();
    uiTop_.clear();
    ui_.begin(&uiTop_, layout_);
    if (!args_.noHud) {
        drawHud();
        drawScreens(frameMs_ / 1000.0f);
    } else {
        view_.miniCount = 0;
    }
    if (debugReadout_ || tune.debugReadout > 0) {
        char buf[160];
        std::snprintf(buf, sizeof buf, "%.1f MS  TIER %d  CELLS %d  SPARKS %d  TICK %lld  GAIN %d", double(frameMs_), view_.tier(),
                      view_.cellsDrawn(), view_.sparksAlive(), (long long)world_.tick, world_.gain);
        uiTop_.text(buf, layout_.px(8), float(h) - layout_.safe.bottom - layout_.px(14), layout_.px(12), rgba(kWhite), rgba(kInk), 2);
    }
    ui_.end();
    if (args_.lint && args_.frames > 0) {
        lintRan_ = true;
        lintProblems_ = ui_.lint(layout_);
    }
    view_.build(d, world_, alpha_);
    d.fu.beat = V4(beat.kick, beat.snare, beat.hat, beat.bass);
    d.fu.time.z = beat.beatPhase;
    d.fu.time.w = beat.barPhase;
    const float rf = view_.reduceFlashing ? 0.5f : 1.0f;
    d.comp.exposure *= 1.0f + 0.08f * beat.kick * rf;
    d.comp.bloomStrength *= 1.0f + 0.10f * beat.kick * rf;
    if (view_.tier() >= 1 && !view_.reduceFlashing) d.comp.aberrationPx += 1.5f * beat.snare * float(minv(w, h)) / 1080.0f;
    // The mute list of an analysis picture.
    if (args_.mute[0]) {
        if (std::strstr(args_.mute, "bloom")) d.comp.bloomStrength = 0;
        if (std::strstr(args_.mute, "lines")) d.lines = nullptr;
    }
    d.hudLines = &hud_;
    d.hudGlows = &hudGlows_;
    d.ui = &uiBatch_;
    d.uiTop = &uiTop_;
    d.frameIndex = frame_;
    renderer_.draw(d, fbo, w, h);
    checkGl("Game::render");
}

}  // namespace lw
