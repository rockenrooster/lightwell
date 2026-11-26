#pragma once
// The band (GAME_DESIGN 11.2, 11.3; TECH_SPEC 7.3): a step sequencer on sixteenths with swing, reading a Song, playing
// synthesized voices on the audio thread: kick, snare or clap, hats, percussion, bass, pad, arpeggio (glass plucks), lead,
// risers. Its beat phase is the rules' (the same increment a tick, anchored to the run's tick 0), so a burst scheduled on a
// beat is on the band's beat. The song follows the play: Groove, Build, Drop, Break; danger's low-pass and heartbeat; the
// top's tape stop; the pause's pad.

#include <atomic>

#include "core/types.h"

namespace lw::audio {

class Bank;

enum Layer { kLayKick, kLaySnare, kLayHat, kLayPerc, kLayBass, kLayPad, kLayArp, kLayLead, kLayers };

struct Song {
    int rootMidi;          // the key's root (D3 = 50)
    int swingPct;          // 50 straight
    i8 chords[4][6];       // a bar each: the chord's root (semitones from the key) then five tones from it (127 none)
    const char* part[4][kLayers];  // [section][layer]: 16 steps; drums x X . ; notes 1 3 5 7 9 (chord tones), o (root up), . rest
    float patch[kLayers];  // a layer's colour 0..1 (filter, drive, decay), by the take
    float drive;           // the song's energy (the hats' level, the bass's grit)
};
const Song& songFor(int track);  // 1..10
void setTake(int take);          // 0 warm, 1 bright, 2 hard (GAME_DESIGN 11.5)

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

private:
    struct Voice {
        u8 layer = 255;
        float freq = 0, glide = 0, age = 0, len = 0, vel = 0;
        float ph[3] = {};
        float lp = 0, bp = 0, hp = 0, env = 0;
        u32 noise = 1;
        bool open = false;
    };
    void trigger(int layer, int step, char c);
    void note(int layer, float midi, float vel, float len);
    void drum(int layer, float vel, bool open);
    float renderVoice(Voice& v, float dt);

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
    Voice voices_[28];
    float kickEnv_ = 0, snareEnv_ = 0, hatEnv_ = 0, bassEnv_ = 0;
    float masterLp_[2] = {}, cutoff_ = 1;
    float risers_ = 0;
    u32 rng_ = 0x2468ACEu;
    std::atomic<int> chordAtomic_{0};
    std::atomic<float> kickOut_{0}, snareOut_{0}, hatOut_{0}, bassOut_{0}, beatOut_{0}, barOut_{0};
};

}  // namespace lw::audio
