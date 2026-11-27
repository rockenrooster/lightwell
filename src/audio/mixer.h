#pragma once
// The mixer (TECH_SPEC 7): one-shots from the glass bank, each started on the exact song sample it was scheduled for; the
// band (audio/band.h); a reverb send; a soft limiter at -1 dBFS. The song clock is the count of samples mixed while the song
// runs: the game reads it to tick the rules as far as the song has been heard. The game thread talks to the audio thread
// through one lock-free ring; the callback never locks, allocates or logs.

#include <atomic>

#include "audio/band.h"
#include "audio/synth.h"

namespace lw::audio {

enum CmdType : u8 { kCmdPlay, kCmdSettings, kCmdAnchor, kCmdTempo, kCmdSection, kCmdSong, kCmdDanger, kCmdPause, kCmdClick,
                    kCmdStab, kCmdLevel, kCmdOver };

struct Command {
    u8 type = kCmdPlay;
    u8 sound = 0;
    float gain = 1, pan = 0, pitch = 1;
    i64 atSample = -1;  // song sample to start on; -1: now
    i32 i = 0;
    float a = 0, b = 0;
};

class Mixer {
public:
    static constexpr int kVoices = 40;
    ~Mixer();
    void init(int sampleRate);
    int rate() const { return rate_; }

    // Game thread.
    bool push(const Command& c);
    void play(int sound, float gain, float pan, float pitch = 1.0f, i64 atSample = -1);
    void setEnabled(bool effects, float musicVolume);  // the music's volume 0..1 (0 off)
    void setTone(bool on) { tone_.store(on); }
    // The song: tick 0 of a run is song sample `sample` (the band's beat phase is the rules' from there); the tempo (the
    // rules' beat increment a tick) from `atSample`; the song's section; the Track's song; danger; pause.
    void anchor(i64 sample, u32 beatInc, int track);
    void tempo(u32 beatInc, int track, i64 atSample);
    void section(int s, i64 atSample);
    void danger(int level);
    void pause(bool paused);
    void click(bool on);
    void stab(int size, int step, i64 atSample);
    void level(float intensity);
    void over(i64 atSample);
    int dropped() const { return dropped_.load(); }
    int pushed() const { return int(head_.load()); }

    // The song clock, published after each mix: samples mixed while the song ran, and when (seconds, steady clock).
    i64 songSamples() const { return songOut_.load(std::memory_order_acquire); }
    double songStamp() const { return stampOut_.load(std::memory_order_acquire); }
    int mixCalls() const { return mixCalls_.load(std::memory_order_relaxed); }
    float musicLevel() const { return musicLevelOut_.load(std::memory_order_relaxed); }
    int voicesInUse() const { return voicesInUse_.load(); }
    // The bar's chord tones (semitones from the key's root) and the key, for pitching the one-shots (TECH_SPEC 7.5).
    void chord(int out[4], int& root) const { band_.chordNow(out, root); }
    BeatLevels beatLevels() const { return band_.levels(); }

    // Audio thread (or an offline render).
    void mix(float* stereo, int frames);
    const Bank& bank() const { return bank_; }

private:
    struct Voice {
        int sound = -1;
        float pos = 0, step = 1;
        float gl = 0, gr = 0;
        int delay = 0;
        u32 age = 0;
        float send = 0.3f;
        float fade = 1, fadeStep = 0;  // a replaced voice dies away over 30 ms (fadeStep > 0) and is not cut
    };
    struct Pending {
        Command c;
        bool used = false;
    };
    void start(const Command& c, int delay);
    void mixChunk(float* out, int frames);
    void reverb(const float* in, float* out, int frames);

    Bank bank_;
    Band band_;
    int rate_ = 48000;
    Voice voices_[kVoices];
    Pending pending_[96];
    static constexpr int kRing = 1024;
    Command ring_[kRing];
    std::atomic<u32> head_{0}, tail_{0};
    std::atomic<int> dropped_{0}, voicesInUse_{0};
    std::atomic<bool> tone_{false};
    bool effectsOn_ = true, paused_ = false;
    float musicVolume_ = 0.2f;  // SETTINGS, MUSIC (the save's default, 100% = 0.2 (game.cpp kMusicFull), until its settings arrive)
    i64 song_ = 0;  // samples mixed while the song ran
    std::atomic<i64> songOut_{0};
    std::atomic<double> stampOut_{0.0};
    float limGain_ = 1;
    u32 voiceAge_ = 0;
    double tonePhase_ = 0;
    float musicLevel_ = 0.5f;
    std::atomic<float> musicLevelOut_{0.5f};
    std::atomic<int> mixCalls_{0};
    static constexpr int kChunk = 512;
    float fx_[kChunk * 2], music_[kChunk * 2], send_[kChunk * 2], wet_[kChunk * 2];
    // The reverb (a small feedback delay network, after RAVEFORM's design).
    static constexpr int kLines = 8;
    float* lineMem_ = nullptr;
    int lineLen_[kLines] = {}, linePos_[kLines] = {};
    float* line_[kLines] = {};
    float lineLp_[kLines] = {};
};

}  // namespace lw::audio
