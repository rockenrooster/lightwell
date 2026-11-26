#pragma once
// The band (GAME_DESIGN 11.2, 11.3; TECH_SPEC 7.3) in RAVEFORM's sound (its design/music/README.md recipes and
// patches.json numbers, the owner's ask of 2026-11-26): a step sequencer on sixteenths with swing playing RAVEFORM's voices
// (a tuned kick with its click, a clap, the rolls' snare, six-square hats, a shaker, a saw-and-square bass with its sub, a
// detuned saw pluck lead with a ping-pong delay, saw stabs, a four-note pad on a slow filter, a pulse, the Build's riser,
// the Drop's impact), the kick's sidechain on every bus but the drums, section gains and a soft master. The songs are
// LIGHTWELL's own (src/audio/songs.inc, from tools/songs.py). Its beat phase is the rules' (the same increment a tick,
// anchored to the run's tick 0), so a burst scheduled on a beat is on the band's beat. Danger's low-pass and heartbeat; the
// top's tape stop; the pause's pad.

#include <atomic>

#include "core/types.h"

namespace lw::audio {

class Bank;
struct Song;

// The sound: 0 Club (RAVEFORM's reference), 1 Arcade (crisp and bright), 2 Velvet (deep and soft).
void setTake(int take);

struct BeatLevels {
    float kick = 0, snare = 0, hat = 0, bass = 0;
    float beatPhase = 0, barPhase = 0;
};

class Band {
public:
    void init(int rate);
    // Audio thread (the mixer's commands).
    void anchor(u32 beatInc, int track);
    void tempo(u32 beatInc, int track);
    void section(int s);
    void danger(int level) { danger_ = level; }
    void click(bool on) { click_ = on; }
    void stab(int size, int step);
    void level(float intensity) { intensity_ = intensity; }
    void over();
    void setPaused(bool p) { paused_ = p; }
    void setEnabled(bool on) { enabled_ = on; }
    // Adds n frames of music (stereo) and its reverb send. `songRunning`: the song clock advances.
    void render(float* music, float* send, int frames, bool songRunning, const Bank& bank);
    // Game thread: the bar's chord (semitones from the key's root) and the key's root.
    void chordNow(int out[4], int& root) const;
    BeatLevels levels() const;

    enum Drum : u8 { kKick, kClap, kSnare, kHat, kOhat, kShaker, kPulse, kImpact, kHeart, kClick, kDrums };

private:
    struct Biq {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        float tick(float x) {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };
    struct Svf {
        float ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0;
        void set(float fc, float q, float rate);
        float tick(float x) {
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2 * v1 - ic1;
            ic2 = 2 * v2 - ic2;
            return v2;
        }
    };
    struct Lead {
        bool on = false;
        u32 age = 0, len = 0;
        float hz = 0, vel = 0, gl = 0, gr = 0, amp = 0;
        float ph[3] = {};
        Svf svf;
    };
    struct Bass {
        bool on = false;
        u32 age = 0, len = 0;
        float hz = 0, vel = 0, amp = 0, rel = 1;
        float ph[3] = {};
        Svf svf;
    };
    struct Stab {
        bool on = false;
        u32 age = 0, len = 0;
        int n = 0;
        float hz[4] = {}, vel = 0, gl = 0, gr = 0, amp = 0;
        float ph[8] = {};
        Svf svf;
    };
    struct Pad {
        bool on = false;
        u32 age = 0, hold = 0;
        float hz[4] = {}, level = 0, amp = 0;
        float ph[2][8] = {};
        Svf svf[2];
        Biq hp[2];
    };
    struct Hit {
        u8 kind = kDrums;  // kDrums: free
        u32 age = 0;
        float vel = 0, ph[6] = {}, freq = 0;
        u32 noise = 1;
        Biq f1, f2;
    };
    void step(int st);
    void playLead(float midi, float vel);
    void playBass(float midi, float vel, float steps);
    void playStab(const u8* notes, int n, float vel);
    void playPad(int chord, float level);
    Hit* hit(Drum kind, float vel);
    float stepSamples() const;

    int rate_ = 48000;
    const Song* song_ = nullptr;
    int track_ = 1;
    u64 phase_ = 0, phaseInc_ = 0;  // the rules' beat phase x 800, per sample
    static constexpr u64 kWrap = u64(800) << 32;
    int beat_ = 0, step_ = 0;       // beats since the anchor, sixteenths in the beat (0..3)
    int bar_ = 0;                   // bars since the section began
    int sectionNow_ = 0;
    int danger_ = 0;
    bool click_ = false, paused_ = false, enabled_ = true, over_ = false;
    float overT_ = 0;
    float intensity_ = 0;
    float swingDelay_ = 0;          // samples a swung sixteenth waits
    int swingPending_ = -1;
    float songT_ = 0;               // seconds of song (the lead's slow pan)

    Lead lead_[12];
    Bass bass_[4];
    Stab stab_[6];
    Pad pad_[3];
    Hit hits_[20];
    u32 rng_ = 0x2468ACEu;
    float duck_ = 0;                // the kick's sidechain, 1 on a kick
    float riser_ = -1;              // the Build's riser: its seconds, -1 off
    Svf riserSvf_;
    float secGain_ = 0.84f;
    // The lead's ping-pong delay (dotted eighths).
    static constexpr int kDelayLen = 1 << 15;
    float delayL_[kDelayLen] = {}, delayR_[kDelayLen] = {};
    int delayPos_ = 0;
    Biq masterHp_[2];
    float masterLp_[2] = {};
    float sendHp_[2] = {}, sendLp_[2] = {}, sendX_[2] = {};
    float kickEnv_ = 0, snareEnv_ = 0, hatEnv_ = 0, bassEnv_ = 0;
    std::atomic<int> chordAtomic_{0};
    std::atomic<float> kickOut_{0}, snareOut_{0}, hatOut_{0}, bassOut_{0}, beatOut_{0}, barOut_{0};
};

}  // namespace lw::audio
