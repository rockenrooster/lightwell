#include "audio/band.h"

#include <cmath>
#include <cstring>

#include "audio/synth.h"

namespace lw::audio {

namespace {

constexpr float kTau = 6.28318530718f;
int g_take = 0;

// Patterns (GAME_DESIGN 11.4): 16 steps a bar. Drums: X accent, x hit. Notes: 1 3 5 7 9 the chord's tones, o its root an
// octave up.
constexpr const char* K4 = "X...x...x...x...";
constexpr const char* K4D = "X...x...x...x..x";
constexpr const char* KB = "X.......x.......";
constexpr const char* KBB = "X.....x...X...x.";  // breakbeat
constexpr const char* KDUB = "X.......x..x....";
constexpr const char* N0 = "................";
constexpr const char* S24 = "....x.......x...";
constexpr const char* S24D = "....X.......X...";
constexpr const char* SBB = "....X..x....X...";
constexpr const char* HOFF = "..x...x...x...x.";
constexpr const char* H8 = "x.x.x.x.x.x.x.x.";
constexpr const char* H16 = "x.x.x.x.x.x.x.xx";
constexpr const char* HOPEN = "..X...X...X...X.";  // open hats on the off-beats
constexpr const char* P1 = "...x.....x...x..";
constexpr const char* P2 = ".x...x.x...x..x.";
constexpr const char* B1 = "1.....1...1.....";
constexpr const char* BD = "1..1..1.1..1..1.";
constexpr const char* BO = "1.o.1.o.1.o.1.o.";
constexpr const char* BDUB = "1.......1..1....";
constexpr const char* BSQ = "1.1.1.1.1.1.1.1.";
constexpr const char* PAD = "1...............";
constexpr const char* ARP = "1.3.5.7.5.3.5.7.";
constexpr const char* ARPB = "1...5...3...7...";
constexpr const char* ARP16 = "13571357o7531357";
constexpr const char* LEAD = "5...7.5.3...1...";
constexpr const char* LEAD2 = "o...7...5.3.5...";
constexpr const char* LEAD3 = "5.5.7...o...7.5.";

#define NC 127
// Chord shapes from their root: m9, maj7, m7, maj, min, 6, 7, sus.
#define M9 0, 3, 7, 10, 14
#define MAJ7 0, 4, 7, 11, 14
#define MIN7 0, 3, 7, 10, 12
#define MAJ 0, 4, 7, 12, 16
#define MIN 0, 3, 7, 12, 15
#define SIX 0, 4, 7, 9, 12
#define DOM7 0, 4, 7, 10, 12

// The ten songs (GAME_DESIGN 7): key, swing, chords (one a bar, four bars round), the parts by section
// (Groove, Build, Drop, Break) and layer (kick, snare, hat, perc, bass, pad, arp, lead), the layers' colour, the energy.
const Song kSongs[10] = {
    // 1 OCULUS, D minor, deep house: Dm9 | Bbmaj7 | Fmaj7 | C6.
    {50, 54, {{0, M9}, {-4, MAJ7}, {3, MAJ7}, {-2, SIX}},
     {{K4, S24, HOFF, N0, B1, PAD, ARP, N0}, {KB, N0, H8, N0, B1, PAD, ARP, N0}, {K4D, S24D, H16, P1, BD, PAD, ARP, LEAD},
      {N0, N0, N0, N0, N0, PAD, ARPB, N0}},
     {0.5f, 0.3f, 0.4f, 0.4f, 0.45f, 0.5f, 0.5f, 0.5f}, 0.8f},
    // 2 UNDERTOW, F minor, dub techno: Fm7 | Fm7 | Dbmaj7 | Eb.
    {53, 52, {{0, MIN7}, {0, MIN7}, {-4, MAJ7}, {-2, MAJ}},
     {{KDUB, S24, HOFF, P1, BDUB, PAD, ARPB, N0}, {KB, N0, H8, P1, BDUB, PAD, ARPB, N0}, {K4, S24D, H16, P2, BD, PAD, ARP, LEAD2},
      {N0, N0, N0, P1, N0, PAD, ARPB, N0}},
     {0.4f, 0.6f, 0.3f, 0.5f, 0.3f, 0.35f, 0.4f, 0.4f}, 0.7f},
    // 3 HALOGEN, A minor, electro: Am | F | C | G.
    {45, 50, {{0, MIN}, {-4, MAJ}, {3, MAJ}, {-2, MAJ}},
     {{KBB, SBB, H8, P1, BSQ, PAD, ARP16, N0}, {KB, N0, H16, P1, BSQ, PAD, ARP16, N0}, {KBB, SBB, H16, P2, BD, PAD, ARP16, LEAD3},
      {N0, N0, N0, N0, N0, PAD, ARPB, N0}},
     {0.7f, 0.3f, 0.7f, 0.6f, 0.8f, 0.4f, 0.7f, 0.7f}, 0.95f},
    // 4 BOREALIS, E minor, arpeggios over long pads: Em | C | G | D.
    {52, 50, {{0, MIN}, {-4, MAJ}, {3, MAJ}, {-2, MAJ}},
     {{K4, S24, HOFF, N0, B1, PAD, ARP16, N0}, {KB, N0, H8, N0, B1, PAD, ARP16, N0}, {K4D, S24D, H16, P1, BD, PAD, ARP16, LEAD},
      {N0, N0, N0, N0, N0, PAD, ARP, N0}},
     {0.5f, 0.4f, 0.4f, 0.4f, 0.5f, 0.7f, 0.6f, 0.6f}, 0.85f},
    // 5 KILN, G minor, techno: Gm | Gm | Eb | F.
    {43, 50, {{0, MIN}, {0, MIN}, {-4, MAJ}, {-2, MAJ}},
     {{K4, S24, HOFF, P2, BSQ, PAD, N0, N0}, {KB, N0, H16, P2, BSQ, PAD, ARPB, N0}, {K4D, S24D, H16, P2, BD, PAD, ARP, LEAD3},
      {N0, N0, N0, P1, N0, PAD, ARPB, N0}},
     {0.9f, 0.5f, 0.6f, 0.7f, 0.9f, 0.3f, 0.5f, 0.8f}, 1.0f},
    // 6 NOON, C lydian, bright house: C | D | Em | D.
    {48, 54, {{0, MAJ7}, {2, MAJ}, {4, MIN}, {2, MAJ}},
     {{K4, S24, HOPEN, P1, B1, PAD, ARP, N0}, {KB, N0, H8, P1, B1, PAD, ARP, N0}, {K4D, S24D, H16, P2, BO, PAD, ARP, LEAD2},
      {N0, N0, N0, N0, N0, PAD, ARPB, N0}},
     {0.5f, 0.5f, 0.6f, 0.5f, 0.5f, 0.6f, 0.6f, 0.7f}, 0.9f},
    // 7 AFTERIMAGE, B minor, synthwave: Bm | G | D | A.
    {47, 50, {{0, MIN}, {-4, MAJ}, {3, MAJ}, {-2, MAJ}},
     {{K4, S24D, H8, N0, BSQ, PAD, ARP16, N0}, {KB, N0, H8, N0, BSQ, PAD, ARP16, N0}, {K4D, S24D, H16, P1, BSQ, PAD, ARP16, LEAD},
      {N0, N0, N0, N0, N0, PAD, ARPB, N0}},
     {0.6f, 0.9f, 0.4f, 0.4f, 0.6f, 0.8f, 0.6f, 0.8f}, 0.85f},
    // 8 ARCADE, D minor, breakbeat and square leads: Dm | C | Bb | A.
    {50, 50, {{0, MIN}, {-2, MAJ}, {-4, MAJ}, {-5, MAJ}},
     {{KBB, SBB, H8, P2, BSQ, PAD, ARP16, N0}, {KB, N0, H16, P2, BSQ, PAD, ARP16, N0}, {KBB, SBB, H16, P2, BD, PAD, ARP16, LEAD3},
      {N0, N0, N0, N0, N0, PAD, ARPB, N0}},
     {0.7f, 0.5f, 0.6f, 0.8f, 0.7f, 0.3f, 0.9f, 0.9f}, 0.95f},
    // 9 MIRROR ROOM, F# minor, disco house: F#m7 | B7 | Emaj7 | C#m7.
    {42, 56, {{0, MIN7}, {5, DOM7}, {-2, MAJ7}, {7, MIN7}},
     {{K4, S24, HOPEN, P2, BO, PAD, ARP, N0}, {KB, N0, H16, P2, BO, PAD, ARP, N0}, {K4D, S24D, HOPEN, P2, BO, PAD, ARP, LEAD2},
      {N0, N0, N0, N0, N0, PAD, ARPB, N0}},
     {0.5f, 0.6f, 0.7f, 0.6f, 0.6f, 0.6f, 0.6f, 0.7f}, 0.95f},
    // 10 LIGHTS OUT, D minor, the finale (Track 1's arpeggio comes home in the Drop): Dm | Bb | F | C.
    {50, 52, {{0, M9}, {-4, MAJ7}, {3, MAJ}, {-2, SIX}},
     {{K4, S24, HOFF, P1, BD, PAD, ARP, N0}, {KB, N0, H16, P1, BD, PAD, ARP16, N0}, {K4D, S24D, H16, P2, BD, PAD, ARP, LEAD3},
      {N0, N0, N0, N0, N0, PAD, ARP, N0}},
     {0.7f, 0.6f, 0.6f, 0.6f, 0.7f, 0.6f, 0.6f, 0.9f}, 1.0f},
};

float midiToHz(float m) { return 440.0f * std::exp2((m - 69.0f) / 12.0f); }

}  // namespace

const Song& songFor(int track) { return kSongs[(track < 1 ? 1 : track > 10 ? 10 : track) - 1]; }
void setTake(int take) { g_take = take; }

void Band::init(int rate) {
    rate_ = rate;
    song_ = &kSongs[0];
    for (Voice& v : voices_) v.layer = 255;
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
    if (s == 2) risers_ = 0;
}

void Band::over() {
    over_ = true;
    overT_ = 0;
}

void Band::chordNow(int out[4], int& root) const {
    const int idx = chordAtomic_.load(std::memory_order_relaxed);
    const Song& s = *song_;
    const i8* ch = s.chords[idx & 3];
    for (int k = 0; k < 4; ++k) out[k] = ch[0] + (ch[1 + k] == NC ? 0 : ch[1 + k]);
    root = s.rootMidi;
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

void Band::note(int layer, float midi, float vel, float len) {
    // A free voice, else the oldest of the same layer, else the oldest.
    Voice* pick = nullptr;
    float oldest = -1;
    for (Voice& v : voices_)
        if (v.layer == 255) {
            pick = &v;
            break;
        }
    if (!pick)
        for (Voice& v : voices_)
            if (v.age > oldest) oldest = v.age, pick = &v;
    Voice& v = *pick;
    const float prevFreq = v.layer == u8(layer) ? v.freq : 0.0f;
    v = Voice{};
    v.layer = u8(layer);
    v.freq = midiToHz(midi);
    v.glide = layer == kLayLead && prevFreq > 0 ? prevFreq : v.freq;
    v.vel = vel;
    v.len = len;
    rng_ = rng_ * 1664525u + 1013904223u;
    v.noise = rng_ | 1u;
    for (float& p : v.ph) {
        rng_ = rng_ * 1664525u + 1013904223u;
        p = float(rng_ >> 8) / 16777216.0f;
    }
}

void Band::drum(int layer, float vel, bool open) {
    note(layer, 0, vel, 0);
    for (Voice& v : voices_)
        if (v.layer == u8(layer) && v.age == 0 && v.vel == vel) v.open = open;
    if (layer == kLayKick) kickEnv_ = 1.0f;
    if (layer == kLaySnare) snareEnv_ = 1.0f;
    if (layer == kLayHat) hatEnv_ = 1.0f;
}

void Band::stab(int size, int step) {
    // The burst's chord as a stab, a step up the chord for each chain step (GAME_DESIGN 9).
    const i8* ch = song_->chords[bar_ & 3];
    const int root = song_->rootMidi + 12 + ch[0];
    const int n = size >= 4 ? 4 : 3;
    for (int k = 0; k < n; ++k) {
        const int t = (k + step - 1) % 5;
        const int oct = (k + step - 1) / 5;
        note(kLayArp, float(root + ch[1 + t] + 12 * oct), 0.45f + 0.1f * float(size), 0.5f);
    }
}

void Band::trigger(int layer, int step, char c) {
    if (c == '.' || c == 0) return;
    const Song& s = *song_;
    const i8* ch = s.chords[bar_ & 3];
    switch (layer) {
        case kLayKick:
            if ((bar_ & 7) == 7 && step >= 12) return;  // a breath before the phrase turns
            drum(kLayKick, c == 'X' ? 1.0f : 0.8f, false);
            break;
        case kLaySnare: drum(kLaySnare, c == 'X' ? 1.0f : 0.7f, false); break;
        case kLayHat: drum(kLayHat, c == 'X' ? 0.8f : (step & 3) == 2 ? 0.55f : 0.32f, c == 'X'); break;
        case kLayPerc: drum(kLayPerc, (step & 7) == 3 ? 0.6f : 0.42f, false); break;
        default: {
            int semi = 0;
            switch (c) {
                case '1': semi = ch[1]; break;
                case '3': semi = ch[2]; break;
                case '5': semi = ch[3]; break;
                case '7': semi = ch[4]; break;
                case '9': semi = ch[5]; break;
                case 'o': semi = ch[1] + 12; break;
                default: return;
            }
            if (semi == NC) return;
            const int base = s.rootMidi + ch[0] + semi;
            if (layer == kLayBass) note(kLayBass, float(base - 12), 0.9f, 0.18f);
            else if (layer == kLayArp) {
                if ((bar_ & 3) == 3 && step >= 8) return;
                note(kLayArp, float(base + ((bar_ >> 1) & 1 ? 24 : 12)), (step & 3) == 0 ? 0.55f : 0.36f, 0.3f);
            } else if (layer == kLayLead) {
                if ((bar_ >> 2) & 1) return;
                note(kLayLead, float(base + 12), 0.6f, 0.4f);
            }
            else if (layer == kLayPad) {
                // The whole chord, held a bar.
                for (int k = 1; k <= 5; ++k)
                    if (ch[k] != NC && !(k == 5 && step != 0)) note(kLayPad, float(s.rootMidi + 12 + ch[0] + ch[k]), 0.35f, 4.0f);
            }
            break;
        }
    }
}

float Band::renderVoice(Voice& v, float dt) {
    const float t = v.age;
    float out = 0;
    auto noise = [&v]() {
        v.noise ^= v.noise << 13;
        v.noise ^= v.noise >> 17;
        v.noise ^= v.noise << 5;
        return float(v.noise) / 2147483648.0f - 1.0f;
    };
    const float take = float(g_take);
    switch (v.layer) {
        case kLayKick: {
            const float f = 44.0f + 115.0f * std::exp(-t / 0.035f);
            v.ph[0] += f * dt;
            const float env = std::exp(-t / (0.28f + 0.05f * take));
            out = std::sin(kTau * v.ph[0]) * env * 0.8f + std::sin(kTau * v.ph[0] * 2.0f) * env * env * 0.35f +
                  (t < 0.006f ? noise() * 0.55f * (1.0f - t / 0.006f) : 0.0f);
            if (t > 0.6f) v.layer = 255;
            break;
        }
        case kLaySnare: {
            v.ph[0] += 190.0f * dt;
            const float n = noise();
            v.bp += (n - v.bp) * 0.35f;
            const float clap = song_->patch[kLaySnare] > 0.55f ? (t < 0.03f ? (std::fmod(t, 0.01f) < 0.004f ? 1.0f : 0.3f) : 1.0f) : 1.0f;
            out = (std::sin(kTau * v.ph[0]) * std::exp(-t / 0.06f) * 0.5f + (n - v.bp) * std::exp(-t / 0.13f) * 0.8f) * clap;
            if (t > 0.4f) v.layer = 255;
            break;
        }
        case kLayHat: {
            const float n = noise();
            v.hp = 0.92f * (v.hp + n - v.lp);
            v.lp = n;
            v.bp += (v.hp - v.bp) * 0.45f;  // (the top octave of the hiss off)
            out = v.bp * std::exp(-t / (v.open ? 0.12f : 0.028f + 0.01f * take)) * 0.6f;
            if (t > (v.open ? 0.5f : 0.12f)) v.layer = 255;
            break;
        }
        case kLayPerc: {
            v.ph[0] += 820.0f * dt;
            const float n = noise();
            v.bp += (n - v.bp) * 0.5f;
            out = (std::sin(kTau * v.ph[0]) * 0.4f + v.bp * 0.6f) * std::exp(-t / 0.035f);
            if (t > 0.2f) v.layer = 255;
            break;
        }
        case kLayBass: {
            v.ph[0] += v.freq * dt;
            v.ph[1] += v.freq * 0.5f * dt;
            v.ph[0] -= std::floor(v.ph[0]);
            v.ph[1] -= std::floor(v.ph[1]);
            const float saw = 2.0f * v.ph[0] - 1.0f, sq = v.ph[1] < 0.5f ? 1.0f : -1.0f;
            const float x = saw * (0.8f + 0.2f * take) + sq * 0.3f;
            const float env = minv(1.0f, t * 300.0f) * (t < v.len ? 1.0f : std::exp(-(t - v.len) / 0.05f));
            const float cut = (420.0f + 1400.0f * song_->patch[kLayBass] * std::exp(-t / 0.12f) + 400.0f * take) / float(rate_);
            v.lp += (x - v.lp) * minv(1.0f, cut * kTau);
            v.bp += (v.lp - v.bp) * minv(1.0f, cut * kTau);
            out = v.bp * env * 0.9f;
            if (t > v.len + 0.3f) v.layer = 255;
            break;
        }
        case kLayPad: {
            float x = 0;
            const float det[3] = {-0.004f, 0.0f, 0.0043f};
            for (int k = 0; k < 3; ++k) {
                v.ph[k] += v.freq * (1.0f + det[k]) * dt;
                v.ph[k] -= std::floor(v.ph[k]);
                x += 2.0f * v.ph[k] - 1.0f;
            }
            const float env = minv(1.0f, t / 0.4f) * (t < v.len ? 1.0f : std::exp(-(t - v.len) / 0.5f));
            const float cut = (350.0f + 1700.0f * cutoff_ * (0.6f + 0.4f * song_->patch[kLayPad]) + 400.0f * take) / float(rate_);
            v.lp += (x - v.lp) * minv(1.0f, cut * kTau);
            v.bp += (v.lp - v.bp) * minv(1.0f, cut * kTau);
            out = v.bp * env * 0.33f;
            if (t > v.len + 2.0f) v.layer = 255;
            break;
        }
        case kLayArp: {
            // A glass pluck: a sine and its 2.76 partial, ringing out.
            v.ph[0] += v.freq * dt;
            v.ph[1] += v.freq * 2.76f * dt;
            out = (std::sin(kTau * v.ph[0]) * std::exp(-t / (0.35f + 0.3f * song_->patch[kLayArp])) +
                   0.12f * std::sin(kTau * v.ph[1]) * std::exp(-t / 0.05f)) *
                  minv(1.0f, t * 800.0f);
            if (t > 1.6f) v.layer = 255;
            break;
        }
        case kLayLead: {
            v.glide += (v.freq - v.glide) * minv(1.0f, dt / 0.06f);
            const float vib = 1.0f + 0.004f * std::sin(kTau * 5.2f * t) * minv(1.0f, t * 3.0f);
            v.ph[0] += v.glide * vib * dt;
            v.ph[0] -= std::floor(v.ph[0]);
            const float x = (2.0f * v.ph[0] - 1.0f) * (0.22f + 0.2f * take) + std::sin(kTau * v.ph[0]) * 0.8f;
            const float cut = (900.0f + 1300.0f * song_->patch[kLayLead]) / float(rate_);
            v.lp += (x - v.lp) * minv(1.0f, cut * kTau);
            v.bp += (v.lp - v.bp) * minv(1.0f, cut * kTau);
            const float env = minv(1.0f, t * 25.0f) * (t < v.len ? 1.0f : std::exp(-(t - v.len) / 0.2f));
            out = v.bp * env * 0.7f;
            if (t > v.len + 0.8f) v.layer = 255;
            break;
        }
        case 8: {  // the heartbeat in danger
            v.ph[0] += (38.0f + 50.0f * std::exp(-t / 0.03f)) * dt;
            out = std::sin(kTau * v.ph[0]) * std::exp(-t / 0.12f);
            if (t > 0.4f) v.layer = 255;
            break;
        }
        case 9: {  // the click track (P2)
            v.ph[0] += v.freq * dt;
            out = std::sin(kTau * v.ph[0]) * std::exp(-t / 0.012f) * 0.7f;
            if (t > 0.06f) v.layer = 255;
            break;
        }
        default: break;
    }
    v.age += dt;
    return out * v.vel;
}

void Band::render(float* music, float* send, int frames, bool songRunning, const Bank& bank) {
    (void)bank;
    const float dt0 = 1.0f / float(rate_);
    const Song& s = *song_;
    const u64 quarter = kWrap / 4;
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
                chordAtomic_.store(bar_ & 3, std::memory_order_relaxed);
                // Swing: the second and fourth sixteenths of a beat wait.
                const bool odd = (stepNow & 1) != 0;
                const float sixteenth = float(kWrap / 4) / float(phaseInc_);
                if (odd && s.swingPct > 50) {
                    swingPending_ = st;
                    swingDelay_ = sixteenth * float(s.swingPct - 50) / 50.0f;
                } else {
                    swingPending_ = -1;
                    for (int l = 0; l < kLayers; ++l) {
                        if (paused_ && l != kLayPad) continue;
                        const char* p = s.part[sectionNow_ & 3][l];
                        if (!enabled_ && !click_) continue;
                        if (l == kLayArp && sectionNow_ == 0 && intensity_ < 0.33f) continue;  // the arpeggio joins above height 6
                        if (l == kLayPerc && intensity_ < 0.15f && sectionNow_ == 0) continue;
                        if (enabled_) trigger(l, st, p[st]);
                    }
                    // The Build: a snare roll that doubles every two bars, a riser.
                    if (sectionNow_ == 1 && enabled_ && !paused_) {
                        const int every = bar_ < 2 ? 4 : bar_ < 4 ? 2 : 1;
                        if (st % every == 0) drum(kLaySnare, 0.35f + 0.08f * float(minv(bar_, 6)), false);
                    }
                    if (stepNow == 0 && click_) {
                        note(9, 0, beat_ % 4 == 0 ? 0.8f : 0.5f, 0);
                        for (Voice& v : voices_)
                            if (v.layer == 9 && v.age == 0) v.freq = beat_ % 4 == 0 ? 1500.0f : 1000.0f;
                    }
                    if (stepNow == 0 && danger_ > 0 && !paused_ && (danger_ == 2 || beat_ % 2 == 0)) note(8, 0, 0.7f, 0);
                }
            }
            if (swingPending_ >= 0) {
                swingDelay_ -= 1.0f;
                if (swingDelay_ <= 0) {
                    const int st = swingPending_;
                    swingPending_ = -1;
                    for (int l = 0; l < kLayers; ++l) {
                        if (paused_ && l != kLayPad) continue;
                        if (l == kLayArp && sectionNow_ == 0 && intensity_ < 0.33f) continue;
                        if (l == kLayPerc && intensity_ < 0.15f && sectionNow_ == 0) continue;
                        if (enabled_) trigger(l, st, s.part[sectionNow_ & 3][l][st]);
                    }
                }
            }
        }
        // The pad's filter opens through the Build and stands open in the Drop; danger closes the master.
        const float wantCut = sectionNow_ == 1 ? minv(1.0f, 0.35f + 0.12f * float(bar_)) : sectionNow_ == 2 ? 1.0f : sectionNow_ == 3 ? 0.55f : 0.35f;
        cutoff_ += (wantCut - cutoff_) * 0.0002f;
        const float dt = dt0 * speed;
        float l = 0, r = 0, sl = 0, sr = 0;
        const float duck = 1.0f - 0.55f * kickEnv_;
        for (Voice& v : voices_) {
            if (v.layer == 255) continue;
            const u8 layer = v.layer;
            float x = renderVoice(v, dt);
            float gain = 1, pan = 0, sendAmt = 0.15f;
            switch (layer) {
                case kLayKick: gain = 0.55f; sendAmt = 0.0f; break;
                case kLaySnare: gain = 0.55f; pan = 0.05f; sendAmt = 0.35f; break;
                case kLayHat: gain = 0.3f * s.drive; pan = 0.25f; sendAmt = 0.05f; break;
                case kLayPerc: gain = 0.2f; pan = -0.3f; sendAmt = 0.2f; break;
                case kLayBass: gain = 0.32f * duck; sendAmt = 0.0f; break;
                case kLayPad: gain = 0.42f * duck; pan = 0.0f; sendAmt = 0.6f; break;
                case kLayArp: gain = 0.42f; pan = 0.35f * std::sin(v.freq); sendAmt = 0.55f; break;
                case kLayLead: gain = 0.36f; pan = -0.1f; sendAmt = 0.4f; break;
                case 8: gain = 0.6f; sendAmt = 0.0f; break;
                case 9: gain = 0.5f; sendAmt = 0.0f; break;
                default: break;
            }
            x *= gain;
            const float gl = 0.5f * (1.0f - pan), gr = 0.5f * (1.0f + pan);
            l += x * gl * 2.0f;
            r += x * gr * 2.0f;
            sl += x * gl * 2.0f * sendAmt;
            sr += x * gr * 2.0f * sendAmt;
        }
        // Danger: the song loses its highs.
        const float cut = danger_ > 0 ? 1800.0f / float(rate_) : 0.45f;
        const float a = minv(1.0f, cut * kTau);
        masterLp_[0] += (l - masterLp_[0]) * a;
        masterLp_[1] += (r - masterLp_[1]) * a;
        music[i * 2] += (danger_ > 0 ? masterLp_[0] : l) * 0.5f;
        music[i * 2 + 1] += (danger_ > 0 ? masterLp_[1] : r) * 0.5f;
        send[i * 2] += sl * 0.5f;
        send[i * 2 + 1] += sr * 0.5f;
        kickEnv_ *= 0.99981f;  // 110 ms at 48 kHz
        snareEnv_ *= 0.99965f;
        hatEnv_ *= 0.99965f;
        bassEnv_ += (std::fabs(l) - bassEnv_) * 0.0005f;
    }
    kickOut_.store(kickEnv_, std::memory_order_relaxed);
    snareOut_.store(snareEnv_, std::memory_order_relaxed);
    hatOut_.store(hatEnv_, std::memory_order_relaxed);
    bassOut_.store(minv(1.0f, bassEnv_ * 4.0f), std::memory_order_relaxed);
    beatOut_.store(float(double(phase_) / double(kWrap)), std::memory_order_relaxed);
    barOut_.store((float(beat_ % 4) + float(double(phase_) / double(kWrap))) / 4.0f, std::memory_order_relaxed);
}

}  // namespace lw::audio
