#include "audio/band.h"

#include <cmath>
#include <cstring>

#include "audio/synth.h"

namespace lw::audio {

struct BassNote {
    int step, semi;
    float vel, len;  // velocity 0..1, length in sixteenths
};
struct ChordV {
    u8 bass;        // MIDI
    u8 pad[4];      // the pad's voicing
    u8 stab[3];     // the stab's triad
    u8 arp[16];     // the lead's sixteen steps
    i8 tones[4];    // the chord's tones in semitones from the key's root (the effects' pitches)
};
struct Song {
    const char* name;
    int rootMidi;   // the key's root (D3 = 50)
    int swingPct;   // 50 straight
    float kickHz;   // the kick's body, tuned to the key
    int lead;       // 0 the saw pluck, 1 the square pluck
    ChordV chords[4];
    const char *kick, *clap, *hatOff, *hat16, *ohat, *shaker, *stab, *pulse;  // velocity ninths a step, '.' rest
    BassNote groove[12];
    int grooveN;
    BassNote drop[12];
    int dropN;
};

namespace {

#include "audio/songs.inc"

constexpr float kTau = 6.28318530718f;
int g_take = 0;

// RAVEFORM's design/music/patches.json (Club) and variants.json (Arcade, Velvet): mix levels, sends, patches.
struct Patch {
    float kick, clap, snare, hat, ohat, shaker, bass, lead, pad, stab, pulse, riser, impact;  // mix
    float sLead, sStab, sClap, sSnare, sPad, sPulse;                                         // reverb sends
    float kSweepTau, kDecay, kClick;
    float lDetune, lSub, lFc0, lFc1, lQ, lDecay, lLen;
    float bSq, bSub, bFc0, bFc1, bDecay, bDrive;
    float sFc0, sFc1, sDecay, sDetune;
    float pDetune, pFc;
    float dFb, dMix;
};
const Patch kPatch[3] = {
    {0.62f, 0.95f, 0.40f, 0.11f, 0.13f, 0.07f, 0.68f, 0.38f, 0.50f, 0.75f, 0.36f, 0.26f, 0.70f,
     0.22f, 0.30f, 0.22f, 0.25f, 0.30f, 0.20f,
     0.018f, 0.115f, 0.70f,
     7.0f, 0.18f, 4200.0f, 750.0f, 2.2f, 0.16f, 0.36f,
     0.50f, 0.35f, 2400.0f, 360.0f, 0.22f, 1.5f,
     3600.0f, 900.0f, 0.11f, 9.0f,
     6.0f, 950.0f,
     0.36f, 0.22f},
    {0.64f, 0.95f, 0.40f, 0.16f, 0.18f, 0.09f, 0.60f, 0.46f, 0.40f, 0.82f, 0.36f, 0.26f, 0.70f,
     0.16f, 0.22f, 0.22f, 0.25f, 0.24f, 0.20f,
     0.014f, 0.095f, 1.00f,
     5.0f, 0.08f, 7000.0f, 1100.0f, 2.6f, 0.12f, 0.36f,
     0.65f, 0.35f, 3000.0f, 440.0f, 0.16f, 1.5f,
     5200.0f, 1200.0f, 0.09f, 9.0f,
     6.0f, 950.0f,
     0.28f, 0.18f},
    {0.62f, 0.95f, 0.40f, 0.075f, 0.09f, 0.055f, 0.68f, 0.40f, 0.66f, 0.62f, 0.36f, 0.26f, 0.70f,
     0.30f, 0.36f, 0.22f, 0.25f, 0.38f, 0.20f,
     0.022f, 0.140f, 0.40f,
     11.0f, 0.30f, 2500.0f, 600.0f, 1.5f, 0.22f, 0.42f,
     0.30f, 0.45f, 1600.0f, 360.0f, 0.26f, 1.2f,
     2300.0f, 700.0f, 0.14f, 12.0f,
     9.0f, 1050.0f,
     0.42f, 0.26f},
};
// Ducking by the kick (patches.json "duck"), the sidechain's time constant, the master's drive.
constexpr float kDuckBass = 0.80f, kDuckPad = 0.55f, kDuckStab = 0.30f, kDuckLead = 0.22f, kDuckTau = 0.11f;
constexpr float kMasterDrive = 1.25f;
constexpr float kOut = 0.62f;  // the band into the mixer (calibrated: Track 1's render near -16 LUFS)

const Song& songFor(int track) { return kSongs[(track < 1 ? 1 : track > 10 ? 10 : track) - 1]; }
float midiToHz(float m) { return 440.0f * std::exp2((m - 69.0f) / 12.0f); }
float cents(float c) { return std::exp2(c / 1200.0f); }
float vel(const char* p, int st) {
    const char c = p[st];
    return c >= '1' && c <= '9' ? float(c - '0') / 9.0f : 0.0f;
}
// PolyBLEP (RAVEFORM dsp.h): t the phase in [0, 1), dt its step.
inline float blep(float t, float dt) {
    if (t < dt) {
        const float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        const float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}
inline float saw(float& ph, float dt) {
    const float y = 2.0f * ph - 1.0f - blep(ph, dt);
    ph += dt;
    ph -= std::floor(ph);
    return y;
}
inline float square(float& ph, float dt) {
    float t2 = ph + 0.5f;
    t2 -= std::floor(t2);
    const float y = (ph < 0.5f ? 1.0f : -1.0f) + blep(ph, dt) - blep(t2, dt);
    ph += dt;
    ph -= std::floor(ph);
    return y;
}
void setHp(float& b0, float& b1, float& b2, float& a1, float& a2, float fc, float rate) {
    const double w = 2.0 * 3.14159265358979 * fc / rate, c = std::cos(w), al = std::sin(w) / (2.0 * 0.70710678);
    const double a0 = 1.0 + al;
    b0 = float((1.0 + c) * 0.5 / a0);
    b1 = float(-(1.0 + c) / a0);
    b2 = b0;
    a1 = float(-2.0 * c / a0);
    a2 = float((1.0 - al) / a0);
}
void setLp(float& b0, float& b1, float& b2, float& a1, float& a2, float fc, float rate) {
    const double w = 2.0 * 3.14159265358979 * fc / rate, c = std::cos(w), al = std::sin(w) / (2.0 * 0.70710678);
    const double a0 = 1.0 + al;
    b0 = float((1.0 - c) * 0.5 / a0);
    b1 = float((1.0 - c) / a0);
    b2 = b0;
    a1 = float(-2.0 * c / a0);
    a2 = float((1.0 - al) / a0);
}

}  // namespace

void setTake(int take) { g_take = take < 0 ? 0 : take > 2 ? 2 : take; }

void Band::Svf::set(float fc, float q, float rate) {
    const float hi = 0.45f * rate;
    fc = fc < 20.0f ? 20.0f : fc > hi ? hi : fc;
    const float g = std::tan(3.14159265f * fc / rate), k = 1.0f / q;
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

void Band::init(int rate) {
    rate_ = rate;
    song_ = &kSongs[0];
    for (int c = 0; c < 2; ++c) {
        Biq& h = masterHp_[c];
        setHp(h.b0, h.b1, h.b2, h.a1, h.a2, 30.0f, float(rate));
    }
}

void Band::anchor(u32 beatInc, int track) {
    track_ = track;
    song_ = &songFor(track);
    phaseInc_ = beatInc;
    phase_ = 0;
    beat_ = 0;
    step_ = -1;
    bar_ = 0;
    over_ = false;
    overT_ = 0;
    sectionNow_ = 0;
    riser_ = -1;
}

void Band::tempo(u32 beatInc, int track) {
    phaseInc_ = beatInc;
    if (track != track_) {
        track_ = track;
        song_ = &songFor(track);
        bar_ = 0;
    }
}

void Band::section(int s) {
    sectionNow_ = s;
    bar_ = 0;
    riser_ = s == 1 ? 0.0f : -1.0f;
    if (s == 2 && enabled_) hit(kImpact, 1.0f);
}

void Band::over() {
    over_ = true;
    overT_ = 0;
}

void Band::chordNow(int out[4], int& root) const {
    const ChordV& c = song_->chords[chordAtomic_.load(std::memory_order_relaxed) & 3];
    for (int k = 0; k < 4; ++k) out[k] = c.tones[k];
    root = song_->rootMidi;
}

BeatLevels Band::levels() const {
    BeatLevels b;
    b.kick = kickOut_.load(std::memory_order_relaxed);
    b.snare = snareOut_.load(std::memory_order_relaxed);
    b.hat = hatOut_.load(std::memory_order_relaxed);
    b.bass = bassOut_.load(std::memory_order_relaxed);
    b.beatPhase = beatOut_.load(std::memory_order_relaxed);
    b.barPhase = barOut_.load(std::memory_order_relaxed);
    return b;
}

float Band::stepSamples() const { return phaseInc_ ? float(kWrap / 4) / float(phaseInc_) : float(rate_) / 8.0f; }

// ---- Voices ---------------------------------------------------------------------------------------------------------

void Band::playLead(float midi, float v) {
    Lead* pick = nullptr;
    for (Lead& l : lead_)
        if (!l.on) {
            pick = &l;
            break;
        }
    if (!pick) {
        pick = &lead_[0];
        for (Lead& l : lead_)
            if (l.age > pick->age) pick = &l;
    }
    Lead& l = *pick;
    l = Lead{};
    l.on = true;
    l.hz = midiToHz(midi);
    l.vel = v;
    l.len = u32(kPatch[g_take].lLen * float(rate_));
    // RAVEFORM's slow pan on the lead (0.25 deep).
    const float pan = 0.25f * std::sin(kTau * 0.9f * songT_ * 0.25f);
    l.gl = 1.0f - pan;
    l.gr = 1.0f + pan;
    rng_ = rng_ * 1664525u + 1013904223u;
    l.ph[0] = float(rng_ >> 8) / 16777216.0f;
    l.ph[1] = 1.0f - l.ph[0];
}

void Band::playBass(float midi, float v, float steps) {
    Bass* pick = &bass_[0];
    for (Bass& b : bass_)
        if (!b.on || b.age > pick->age) {
            pick = &b;
            if (!b.on) break;
        }
    Bass& b = *pick;
    b = Bass{};
    b.on = true;
    b.hz = midiToHz(midi);
    b.vel = v;
    b.len = u32(steps * stepSamples());
}

void Band::playStab(const u8* notes, int n, float v) {
    Stab* pick = &stab_[0];
    for (Stab& s : stab_)
        if (!s.on || s.age > pick->age) {
            pick = &s;
            if (!s.on) break;
        }
    Stab& s = *pick;
    s = Stab{};
    s.on = true;
    s.n = n > 4 ? 4 : n;
    for (int k = 0; k < s.n; ++k) s.hz[k] = midiToHz(float(notes[k]));
    s.vel = v;
    s.len = u32(0.26f * float(rate_));
    s.gl = 1.0f - 0.3f;
    s.gr = 1.0f + 0.3f;
}

void Band::playPad(int chord, float level) {
    // The previous chord releases; the new one swells in over 350 ms and holds for the bar.
    for (Pad& p : pad_)
        if (p.on && p.hold > p.age) p.hold = p.age;
    Pad* pick = &pad_[0];
    for (Pad& p : pad_)
        if (!p.on || p.age > pick->age) {
            pick = &p;
            if (!p.on) break;
        }
    Pad& p = *pick;
    p = Pad{};
    p.on = true;
    const ChordV& c = song_->chords[chord & 3];
    for (int k = 0; k < 4; ++k) p.hz[k] = midiToHz(float(c.pad[k]));
    p.level = level;
    p.hold = u32(16.0f * stepSamples());
    for (int ch = 0; ch < 2; ++ch) {
        setHp(p.hp[ch].b0, p.hp[ch].b1, p.hp[ch].b2, p.hp[ch].a1, p.hp[ch].a2, 220.0f, float(rate_));
        for (int k = 0; k < 8; ++k) {
            rng_ = rng_ * 1664525u + 1013904223u;
            p.ph[ch][k] = float(rng_ >> 8) / 16777216.0f;
        }
    }
}

Band::Hit* Band::hit(Drum kind, float v) {
    if (v <= 0) return nullptr;
    Hit* pick = nullptr;
    for (Hit& h : hits_)
        if (h.kind == kDrums) {
            pick = &h;
            break;
        }
    if (!pick) {
        pick = &hits_[0];
        for (Hit& h : hits_)
            if (h.age > pick->age) pick = &h;
    }
    Hit& h = *pick;
    h = Hit{};
    h.kind = kind;
    h.vel = v;
    rng_ = rng_ * 1664525u + 1013904223u;
    h.noise = rng_ | 1u;
    const float r = float(rate_);
    switch (kind) {
        case kKick:
            setHp(h.f1.b0, h.f1.b1, h.f1.b2, h.f1.a1, h.f1.a2, 1800.0f, r);
            setLp(h.f2.b0, h.f2.b1, h.f2.b2, h.f2.a1, h.f2.a2, 6000.0f, r);
            kickEnv_ = 1.0f;
            duck_ = 1.0f;
            break;
        case kClap:
            setHp(h.f1.b0, h.f1.b1, h.f1.b2, h.f1.a1, h.f1.a2, 750.0f, r);
            setLp(h.f2.b0, h.f2.b1, h.f2.b2, h.f2.a1, h.f2.a2, 3600.0f, r);
            snareEnv_ = 1.0f;
            break;
        case kSnare:
            setHp(h.f1.b0, h.f1.b1, h.f1.b2, h.f1.a1, h.f1.a2, 1800.0f, r);
            setLp(h.f2.b0, h.f2.b1, h.f2.b2, h.f2.a1, h.f2.a2, 8500.0f, r);
            snareEnv_ = 1.0f;
            break;
        case kHat:
        case kOhat:
            setHp(h.f1.b0, h.f1.b1, h.f1.b2, h.f1.a1, h.f1.a2, 6500.0f, r);
            setHp(h.f2.b0, h.f2.b1, h.f2.b2, h.f2.a1, h.f2.a2, 7000.0f, r);
            hatEnv_ = 1.0f;
            break;
        case kShaker: setHp(h.f1.b0, h.f1.b1, h.f1.b2, h.f1.a1, h.f1.a2, 5000.0f, r); break;
        case kPulse:
            setHp(h.f1.b0, h.f1.b1, h.f1.b2, h.f1.a1, h.f1.a2, 1500.0f, r);
            setLp(h.f2.b0, h.f2.b1, h.f2.b2, h.f2.a1, h.f2.a2, 5000.0f, r);
            break;
        case kImpact:
            setHp(h.f1.b0, h.f1.b1, h.f1.b2, h.f1.a1, h.f1.a2, 140.0f, r);
            setLp(h.f2.b0, h.f2.b1, h.f2.b2, h.f2.a1, h.f2.a2, 650.0f, r);
            break;
        default: break;
    }
    return &h;
}

void Band::stab(int size, int step) {
    // A burst's chord as a stab on the band's own stab voice; a chain climbs it an inversion a step (GAME_DESIGN 9).
    const ChordV& c = song_->chords[chordAtomic_.load(std::memory_order_relaxed) & 3];
    u8 n[4] = {c.stab[0], c.stab[1], c.stab[2], u8(c.stab[0] + 12)};
    for (int k = 1; k < step && k < 6; ++k) {
        // Raise the lowest note an octave.
        int lo = 0;
        for (int j = 1; j < 3; ++j)
            if (n[j] < n[lo]) lo = j;
        n[lo] = u8(n[lo] + 12);
    }
    playStab(n, size >= 4 ? 4 : 3, minv(1.0f, 0.6f + 0.1f * float(size)));
}

// ---- The sequencer --------------------------------------------------------------------------------------------------

void Band::step(int st) {
    const Song& s = *song_;
    const ChordV& c = s.chords[bar_ & 3];
    if (st == 0) chordAtomic_.store(bar_ & 3, std::memory_order_relaxed);
    if (st % 4 == 0) {
        if (click_)
            if (Hit* h = hit(kClick, st == 0 ? 0.8f : 0.5f)) h->freq = st == 0 ? 1500.0f : 1000.0f;
        if (danger_ > 0 && !paused_ && (danger_ == 2 || (beat_ & 1) == 0)) hit(kHeart, 0.7f);
    }
    if (paused_) {
        if (st == 0) playPad(bar_ & 3, 0.45f);
        return;
    }
    if (!enabled_) return;
    const float I = intensity_;
    const int sec = sectionNow_ & 3;
    const float accent = st % 4 == 0 ? 1.0f : st % 2 == 0 ? 0.82f : 0.7f;
    auto bassLine = [&](const BassNote* notes, int count, bool alt) {
        for (int k = 0; k < count; ++k)
            if (notes[k].step == st) {
                const bool pickup = alt && k == count - 1;
                playBass(float(c.bass + notes[k].semi + (pickup ? 12 : 0)), notes[k].vel * (pickup ? 0.8f : 1.0f), notes[k].len);
            }
    };
    switch (sec) {
        case 0: {  // Groove: the bed, the lead, more of the band as the stack rises (RAVEFORM's conductor by intensity)
            hit(kKick, vel(s.kick, st));
            hit(kHat, vel(s.hatOff, st));
            bassLine(s.groove, s.grooveN, (bar_ & 3) == 3);
            if (I >= 0.2f || st % 2 == 0) playLead(float(c.arp[st]), I >= 0.2f ? accent : 0.8f);
            if (st == 0) playPad(bar_ & 3, 0.5f + 0.3f * minv(1.0f, I * 2.0f));
            if (I >= 0.2f) hit(kClap, vel(s.clap, st));
            if (I >= 0.35f) {
                if (vel(s.stab, st) > 0) playStab(c.stab, 3, vel(s.stab, st));
                hit(kShaker, vel(s.shaker, st));
            }
            if (I >= 0.5f) hit(kPulse, vel(s.pulse, st));
            if (I >= 0.65f) hit(kHat, vel(s.hat16, st) * 0.8f);
            break;
        }
        case 1: {  // Build: a snare roll that doubles every two bars, the riser, the bass thinning out
            if (bar_ < 7 || st < 12) hit(kKick, vel(s.kick, st));
            hit(kHat, vel(s.hatOff, st));
            if (bar_ < 2) bassLine(s.groove, s.grooveN, false);
            else if (st == 0 && bar_ < 7) playBass(float(c.bass), 0.8f, 2.0f);
            playLead(float(c.arp[st]), accent);
            if (st == 0) playPad(bar_ & 3, 0.8f);
            if (vel(s.stab, st) > 0) playStab(c.stab, 3, vel(s.stab, st));
            const int every = bar_ < 2 ? 4 : bar_ < 4 ? 2 : 1;
            if (st % every == 0) hit(kSnare, 0.35f + 0.08f * float(minv(bar_, 6)));
            break;
        }
        case 2: {  // Drop: everything
            hit(kKick, vel(s.kick, st));
            hit(kClap, vel(s.clap, st));
            hit(kHat, vel(s.hat16, st));
            hit(kOhat, vel(s.ohat, st));
            bassLine(s.drop, s.dropN, false);
            playLead(float(c.arp[st]), accent);
            if (vel(s.stab, st) > 0) playStab(c.stab, 3, vel(s.stab, st));
            hit(kPulse, vel(s.pulse, st));
            hit(kShaker, vel(s.shaker, st));
            if (st == 0) playPad(bar_ & 3, 1.0f);
            break;
        }
        default: {  // Break: soft hats, the lead sparse, the pad
            hit(kHat, vel(s.hatOff, st) * 0.5f);
            if (st % 4 == 0) playLead(float(c.arp[st]), 0.8f);
            if (st == 0) playPad(bar_ & 3, 0.9f);
            break;
        }
    }
}

// ---- Render -----------------------------------------------------------------------------------------------------------

void Band::render(float* music, float* send, int frames, bool songRunning, const Bank& bank) {
    (void)bank;
    const Patch& P = kPatch[g_take];
    const Song& s = *song_;
    const float rate = float(rate_), dt0 = 1.0f / rate;
    const u64 quarter = kWrap / 4;
    const float duckMul = std::exp(-1.0f / (kDuckTau * rate));
    const float secK = 1.0f - std::exp(-1.0f / (0.03f * rate));
    const float leadSaw = P.lDetune * 0.5f;
    const float rA = cents(leadSaw), rB = 1.0f / rA;
    const float bassSq = P.bSq;
    const float stabR = cents(P.sDetune * 0.5f);
    const float pR = cents(P.pDetune * 0.5f);
    const int delaySamples = minv(kDelayLen - 1, maxv(1, int(3.0f * stepSamples())));
    const float lpDanger = 1.0f - std::exp(-kTau * 1800.0f / rate);
    const float hpSend = std::exp(-kTau * 320.0f / rate), lpSend = 1.0f - std::exp(-kTau * 7000.0f / rate);
    for (int i = 0; i < frames; ++i) {
        float speed = 1.0f;
        if (over_) {
            overT_ += dt0;
            speed = maxv(0.0f, 1.0f - overT_ / 1.3f);
            speed *= speed;
        }
        const bool run = songRunning && !over_;
        if (run && phaseInc_) {
            // Sixteenths from the beat phase: the band's beat is the rules' beat.
            const u64 before = phase_;
            phase_ += phaseInc_;
            int stepNow = -1;
            if (phase_ >= kWrap) {
                phase_ -= kWrap;
                ++beat_;
                if (beat_ % 4 == 0) ++bar_;
                stepNow = 0;
            } else if (before / quarter != phase_ / quarter) {
                stepNow = int(phase_ / quarter);
            }
            if (step_ < 0) stepNow = 0, step_ = 0;
            if (stepNow >= 0) {
                const int st = (beat_ % 4) * 4 + stepNow;
                // Swing: the second and fourth sixteenths of a beat wait.
                if ((stepNow & 1) && s.swingPct > 50) {
                    swingPending_ = st;
                    swingDelay_ = stepSamples() * float(s.swingPct - 50) / 50.0f;
                } else {
                    swingPending_ = -1;
                    step(st);
                }
            }
            if (swingPending_ >= 0 && (swingDelay_ -= 1.0f) <= 0) {
                const int st = swingPending_;
                swingPending_ = -1;
                step(st);
            }
            songT_ += dt0;
        }
        const float dt = dt0 * speed;
        const bool ctl = (i & 15) == 0;  // filters move at the control rate, every 16 samples
        // Section gains (patches.json section_gain): the Build thins toward the Drop.
        const float secTarget = sectionNow_ == 1 ? 0.84f - 0.18f * float(minv(bar_, 8)) / 8.0f
                                : sectionNow_ == 2 ? 1.0f
                                : sectionNow_ == 3 ? 0.92f
                                                   : 0.84f;
        secGain_ += (secTarget - secGain_) * secK;
        duck_ *= duckMul;
        const float dBass = 1.0f - kDuckBass * duck_, dPad = 1.0f - kDuckPad * duck_, dStab = 1.0f - kDuckStab * duck_,
                    dLead = 1.0f - kDuckLead * duck_;
        float L = 0, R = 0, sL = 0, sR = 0, leadMono = 0;

        // The lead: two saws 7 cents apart and a square an octave down (or two squares), a low-pass closing from a bright
        // pluck, keytracked; 2 ms attack, an exponential decay.
        for (Lead& l : lead_) {
            if (!l.on) continue;
            const float t = float(l.age) * dt0;
            if (ctl) {
                const float kt = std::sqrt(l.hz / 440.0f);
                if (s.lead == 1) l.svf.set((700.0f + 3100.0f * std::exp(-t / 0.06f)) * kt, 1.8f, rate);
                else l.svf.set((P.lFc1 + (P.lFc0 - P.lFc1) * std::exp(-t / 0.07f)) * kt, P.lQ, rate);
                l.amp = minv(1.0f, t / 0.002f) * std::exp(-t / (s.lead == 1 ? 0.15f : P.lDecay));
                if (l.age > l.len) l.amp *= maxv(0.0f, 1.0f - float(l.age - l.len) / 240.0f);
            }
            const float d0 = l.hz * rA * dt, d1 = l.hz * rB * dt;
            float x;
            if (s.lead == 1) x = 0.42f * (square(l.ph[0], d0) + square(l.ph[1], d1));
            else x = 0.5f * (saw(l.ph[0], d0) + saw(l.ph[1], d1)) + P.lSub * square(l.ph[2], l.hz * 0.5f * dt);
            const float y = l.svf.tick(x) * l.amp * l.vel * P.lead * dLead;
            L += y * l.gl;
            R += y * l.gr;
            leadMono += y;
            sL += y * l.gl * P.sLead;
            sR += y * l.gr * P.sLead;
            if (++l.age > l.len + 240) l.on = false;
        }
        // The lead's ping-pong delay, dotted eighths.
        {
            const int rp = (delayPos_ - delaySamples) & (kDelayLen - 1);
            const float yl = delayL_[rp], yr = delayR_[rp];
            delayL_[delayPos_] = leadMono + yr * P.dFb;
            delayR_[delayPos_] = yl * P.dFb;
            delayPos_ = (delayPos_ + 1) & (kDelayLen - 1);
            L += yl * P.dMix * 2.0f;
            R += yr * P.dMix * 2.0f;
        }
        // The bass: saw and square through a low-pass closing in 90 ms, Q 0.8, driven; a sine an octave down.
        float bassSum = 0;
        for (Bass& b : bass_) {
            if (!b.on) continue;
            const float t = float(b.age) * dt0;
            if (ctl) {
                b.svf.set(P.bFc1 + (P.bFc0 - P.bFc1) * std::exp(-t / 0.09f), 0.8f, rate);
                b.amp = minv(1.0f, t / 0.003f) * std::exp(-t / P.bDecay);
                if (b.age > b.len) b.amp *= std::exp(-float(b.age - b.len) * dt0 / 0.03f);
            }
            const float d = b.hz * dt;
            const float x = saw(b.ph[0], d) * (1.0f - bassSq) + square(b.ph[1], d) * bassSq;
            const float y = std::tanh(P.bDrive * b.svf.tick(x)) + P.bSub * std::sin(kTau * b.ph[2]);
            b.ph[2] += d * 0.5f;
            b.ph[2] -= std::floor(b.ph[2]);
            bassSum += y * b.amp * b.vel;
            if (++b.age > b.len + u32(0.15f * rate)) b.on = false;
        }
        bassSum *= P.bass * dBass;
        L += bassSum;
        R += bassSum;
        // Stabs: the triad of detuned saw pairs through a low-pass falling 3600 to 900 Hz in 55 ms.
        for (Stab& st : stab_) {
            if (!st.on) continue;
            const float t = float(st.age) * dt0;
            if (ctl) {
                st.svf.set(P.sFc1 + (P.sFc0 - P.sFc1) * std::exp(-t / 0.055f), 1.5f, rate);
                st.amp = minv(1.0f, t / 0.002f) * std::exp(-t / P.sDecay);
                // Let go over a quarter of a second after its length (it was 5 ms: the chord of a clear stopped dead).
                if (st.age > st.len) {
                    const float r = maxv(0.0f, 1.0f - float(st.age - st.len) / (0.25f * rate));
                    st.amp *= r * r;
                }
            }
            float x = 0;
            for (int k = 0; k < st.n; ++k) {
                x += saw(st.ph[k * 2], st.hz[k] * stabR * dt);
                x += saw(st.ph[k * 2 + 1], st.hz[k] / stabR * dt);
            }
            const float y = st.svf.tick(x * (0.5f / float(st.n))) * st.amp * st.vel * P.stab * dStab;
            L += y * st.gl;
            R += y * st.gr;
            sL += y * st.gl * P.sStab;
            sR += y * st.gr * P.sStab;
            if (++st.age > st.len + u32(0.25f * rate)) st.on = false;
        }
        // The pad: four notes of detuned saw pairs, mirrored a channel; a low-pass on a slow LFO; 220 Hz high-pass.
        {
            const float bright = sectionNow_ == 1 ? 1.0f + 0.6f * float(minv(bar_, 8)) / 8.0f
                                 : sectionNow_ == 2 ? 1.4f
                                 : sectionNow_ == 3 ? 0.7f
                                                    : 1.0f;
            const float fc = (P.pFc + 650.0f * std::sin(kTau * 0.125f * songT_)) * bright * (danger_ ? 0.6f : 1.0f);
            for (Pad& p : pad_) {
                if (!p.on) continue;
                const float t = float(p.age) * dt0;
                if (ctl) {
                    for (int ch = 0; ch < 2; ++ch) p.svf[ch].set(fc, 0.9f, rate);
                    p.amp = minv(1.0f, t / 0.35f);
                    if (p.age > p.hold) p.amp *= std::exp(-float(p.age - p.hold) * dt0 / 0.25f);
                }
                for (int ch = 0; ch < 2; ++ch) {
                    float x = 0;
                    for (int k = 0; k < 4; ++k) {
                        const float up = ch == 0 ? pR : 1.0f / pR;
                        x += saw(p.ph[ch][k * 2], p.hz[k] * up * dt) + saw(p.ph[ch][k * 2 + 1], p.hz[k] / up * dt);
                    }
                    const float y = p.hp[ch].tick(p.svf[ch].tick(x * 0.125f)) * p.amp * p.level * P.pad * dPad;
                    (ch == 0 ? L : R) += y;
                    (ch == 0 ? sL : sR) += y * P.sPad;
                }
                if (++p.age > p.hold + u32(2.0f * rate)) p.on = false;
            }
        }
        // Drums and hits.
        for (Hit& h : hits_) {
            if (h.kind == kDrums) continue;
            const float t = float(h.age) * dt0;
            auto noise = [&h]() {
                h.noise ^= h.noise << 13;
                h.noise ^= h.noise >> 17;
                h.noise ^= h.noise << 5;
                return float(i32(h.noise)) / 2147483648.0f;
            };
            float y = 0, sendAmt = 0, pan = 0, end = 0.5f;
            switch (h.kind) {
                case kKick: {
                    const float f = s.kickHz + 240.0f * std::exp(-t / P.kSweepTau) + 30.0f * std::exp(-t / 0.1f);
                    h.ph[0] += f * dt;
                    const float body = std::sin(kTau * h.ph[0]) * minv(1.0f, t / 0.0015f) * std::exp(-t / P.kDecay);
                    const float click = h.f2.tick(h.f1.tick(noise())) * P.kClick * std::exp(-t / 0.005f);
                    y = std::tanh(1.8f * (body + click)) * P.kick;
                    end = 0.6f;
                    break;
                }
                case kClap: {
                    const float n = h.f2.tick(h.f1.tick(noise()));
                    float env = 0;
                    if (t < 0.026f) env = std::exp(-std::fmod(t, 0.01f) / 0.003f);
                    if (t >= 0.02f) env = maxv(env, std::exp(-(t - 0.02f) / 0.085f));
                    y = n * env * 1.6f * P.clap;
                    sendAmt = P.sClap;
                    pan = 0.08f;
                    end = 0.45f;
                    break;
                }
                case kSnare: {
                    h.ph[0] += (185.0f + 140.0f * std::exp(-t / 0.03f)) * dt;
                    y = (std::sin(kTau * h.ph[0]) * std::exp(-t / 0.07f) * 0.6f +
                         h.f2.tick(h.f1.tick(noise())) * std::exp(-t / 0.09f)) *
                        P.snare;
                    sendAmt = P.sSnare;
                    end = 0.4f;
                    break;
                }
                case kHat:
                case kOhat: {
                    static const float kF[6] = {3136.0f, 4410.0f, 5274.0f, 6211.0f, 7102.0f, 8372.0f};
                    float sq = 0;
                    for (int k = 0; k < 6; ++k) {
                        h.ph[k] += kF[k] * dt;
                        h.ph[k] -= std::floor(h.ph[k]);
                        sq += h.ph[k] < 0.5f ? 1.0f : -1.0f;
                    }
                    const bool open = h.kind == kOhat;
                    const float x = 0.6f * h.f1.tick(sq * (1.0f / 6.0f)) + 0.4f * h.f2.tick(noise());
                    y = x * std::exp(-t / (open ? 0.17f : 0.03f)) * 2.2f * (open ? P.ohat : P.hat);
                    pan = open ? 0.2f : -0.25f;
                    end = open ? 0.7f : 0.15f;
                    break;
                }
                case kShaker:
                    y = h.f1.tick(noise()) * minv(1.0f, t / 0.004f) * std::exp(-t / 0.03f) * 2.0f * P.shaker;
                    pan = 0.45f;
                    end = 0.15f;
                    break;
                case kPulse: {
                    h.ph[0] += (170.0f + 650.0f * std::exp(-t / 0.015f)) * dt;
                    y = (std::sin(kTau * h.ph[0]) * std::exp(-t / 0.13f) + h.f2.tick(h.f1.tick(noise())) * 0.5f * std::exp(-t / 0.004f)) *
                        P.pulse;
                    sendAmt = P.sPulse;
                    end = 0.6f;
                    break;
                }
                case kImpact: {
                    h.ph[0] += (38.0f + 82.0f * std::exp(-t / 0.08f)) * dt;
                    y = (std::sin(kTau * h.ph[0]) * std::exp(-t / 0.7f) + h.f2.tick(h.f1.tick(noise())) * 0.6f * std::exp(-t / 0.35f)) *
                        P.impact;
                    sendAmt = 0.2f;
                    end = 2.5f;
                    break;
                }
                case kHeart:
                    h.ph[0] += (38.0f + 50.0f * std::exp(-t / 0.03f)) * dt;
                    y = std::sin(kTau * h.ph[0]) * std::exp(-t / 0.12f) * 0.6f;
                    end = 0.4f;
                    break;
                case kClick:
                    h.ph[0] += h.freq * dt;
                    y = std::sin(kTau * h.ph[0]) * std::exp(-t / 0.012f) * 0.5f;
                    end = 0.06f;
                    break;
                default: break;
            }
            y *= h.vel;
            L += y * (1.0f - pan);
            R += y * (1.0f + pan);
            sL += y * sendAmt;
            sR += y * sendAmt;
            if (t > end) h.kind = kDrums;
            ++h.age;
        }
        // The Build's riser: noise opening from 300 Hz to 9 kHz and swelling over eight bars.
        if (riser_ >= 0 && sectionNow_ == 1 && !paused_) {
            const float bars = riser_ / maxv(0.1f, 16.0f * stepSamples() * dt0);
            const float u = minv(1.0f, bars / 8.0f);
            if (ctl) riserSvf_.set(300.0f * std::pow(30.0f, u), 0.9f, rate);
            rng_ ^= rng_ << 13;
            rng_ ^= rng_ >> 17;
            rng_ ^= rng_ << 5;
            const float y = riserSvf_.tick(float(i32(rng_)) / 2147483648.0f) * u * u * P.riser;
            L += y;
            R += y;
            sL += y * 0.4f;
            sR += y * 0.4f;
            riser_ += dt0;
        }
        // The master: 30 Hz high-pass, the section's gain, the soft drive; danger's low-pass.
        for (int ch = 0; ch < 2; ++ch) {
            float x = masterHp_[ch].tick(ch == 0 ? L : R) * secGain_;
            x = std::tanh(kMasterDrive * x) * kOut;
            masterLp_[ch] += (x - masterLp_[ch]) * lpDanger;
            music[i * 2 + ch] += danger_ > 0 ? masterLp_[ch] : x;
            // The reverb's send, band-limited 320 Hz to 7 kHz.
            const float in = (ch == 0 ? sL : sR) * kOut;
            sendHp_[ch] = hpSend * (sendHp_[ch] + in - sendX_[ch]);
            sendX_[ch] = in;
            sendLp_[ch] += (sendHp_[ch] - sendLp_[ch]) * lpSend;
            send[i * 2 + ch] += sendLp_[ch];
        }
        kickEnv_ *= 0.99981f;  // 110 ms at 48 kHz
        snareEnv_ *= 0.99965f;
        hatEnv_ *= 0.99965f;
        bassEnv_ += (std::fabs(bassSum) - bassEnv_) * 0.0005f;
    }
    kickOut_.store(kickEnv_, std::memory_order_relaxed);
    snareOut_.store(snareEnv_, std::memory_order_relaxed);
    hatOut_.store(hatEnv_, std::memory_order_relaxed);
    bassOut_.store(minv(1.0f, bassEnv_ * 4.0f), std::memory_order_relaxed);
    beatOut_.store(float(double(phase_) / double(kWrap)), std::memory_order_relaxed);
    barOut_.store((float(beat_ % 4) + float(double(phase_) / double(kWrap))) / 4.0f, std::memory_order_relaxed);
}

}  // namespace lw::audio
