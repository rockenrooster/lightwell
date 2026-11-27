#include "audio/synth.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/rng.h"

namespace lw::audio {

namespace {

constexpr float kTau = 6.28318530718f;

const char* const kNames[kSndShatter0] = {"tick", "pluck", "knock", "slam", "hum", "clink", "gain", "armed", "drop", "crash",
                                          "levelup", "newbest", "empty", "ui", "back", "click", "clickbar", "heart", "tapestop"};

// GAME_DESIGN 11.1: glass partials near 1, 2.76, 5.40, 8.93 with decays from 0.6 s down to 0.08 s, under a noise burst.
struct Glass {
    float f0 = 440, decayScale = 1, noiseMs = 3, noiseGain = 0.25f, attackMs = 1.5f, gain = 1;
    float ratios[4] = {1.0f, 2.76f, 5.40f, 8.93f};
    float decays[4] = {0.6f, 0.30f, 0.15f, 0.08f};
    float amps[4] = {1.0f, 0.55f, 0.30f, 0.18f};
};

void addGlass(float* out, int n, int rate, const Glass& g, float delaySec, u32 seed) {
    Rng rng(seed);
    const int d0 = int(delaySec * float(rate));
    float hp = 0, prev = 0;
    for (int k = 0; k < 4; ++k) {
        const float f = g.f0 * g.ratios[k] * (1.0f + (rng.f01() - 0.5f) * 0.004f);
        if (f > float(rate) * 0.45f) continue;
        const float dec = g.decays[k] * g.decayScale;
        const float w = kTau * f / float(rate);
        float ph = rng.f01() * kTau;
        for (int i = d0; i < n; ++i) {
            const float t = float(i - d0) / float(rate);
            const float env = std::exp(-t / dec) * minv(1.0f, t * 1000.0f / g.attackMs);
            if (env < 1e-4f && t > 0.05f) break;
            out[i] += g.gain * g.amps[k] * env * std::sin(ph);
            ph += w;
            if (ph > kTau) ph -= kTau;
        }
    }
    for (int i = d0; i < n; ++i) {
        const float t = float(i - d0) / float(rate);
        const float env = std::exp(-t * 1000.0f / g.noiseMs);
        if (env < 1e-4f) break;
        const float x = rng.f01() * 2.0f - 1.0f;
        hp = 0.85f * (hp + x - prev);  // a one-pole high-pass: the glassy tick
        prev = x;
        out[i] += g.gain * g.noiseGain * env * hp;
    }
}

void addSine(float* out, int n, int rate, float f0, float f1, float decay, float gain, float delaySec = 0) {
    const int d0 = int(delaySec * float(rate));
    float ph = 0;
    for (int i = d0; i < n; ++i) {
        const float t = float(i - d0) / float(rate);
        const float f = f1 + (f0 - f1) * std::exp(-t / (decay * 0.6f));
        ph += kTau * f / float(rate);
        out[i] += gain * std::exp(-t / decay) * minv(1.0f, t * 400.0f) * std::sin(ph);
    }
}

void addNoise(float* out, int n, int rate, float decay, float gain, float hpCoef, u32 seed, float delaySec = 0) {
    Rng rng(seed);
    float hp = 0, prev = 0, lp = 0;
    const int d0 = int(delaySec * float(rate));
    for (int i = d0; i < n; ++i) {
        const float t = float(i - d0) / float(rate);
        const float x = rng.f01() * 2.0f - 1.0f;
        hp = hpCoef * (hp + x - prev);
        prev = x;
        lp += (hp - lp) * 0.6f;
        out[i] += gain * std::exp(-t / decay) * lp;
    }
}

void normalize(float* x, int n, float peak) {
    float m = 0;
    for (int i = 0; i < n; ++i) m = maxv(m, std::fabs(x[i]));
    if (m > 1e-6f)
        for (int i = 0; i < n; ++i) x[i] *= peak / m;
    // A short fade at the end, so a cut never clicks.
    const int f = minv(n, 256);
    for (int i = 0; i < f; ++i) x[n - 1 - i] *= float(i) / float(f);
}

// A crack (the hardest SLAMs, the owner's ask): glass or ice giving way. Not bells (the first try: "bell dings"), not static
// (the second: "more electrical"). What makes it a solid cracking: every crack rings the solid for a moment, a few
// inharmonic modes in the mids dying in 8 to 28 ms (long enough to be a hard thing, too short to be a bell), new tones each
// time (a new fragment); the cracks come in bursts that slow down ("crk-k-k  k") with gaps between, not evenly; little hiss
// (the attacks band-limited). The first crack is the biggest fragment (lowest, longest) with a dull thock and a quick
// falling chirp (ice's tension letting go); the fragments get smaller (higher, shorter) as it runs; splinters tick last.
// Two-pole resonators struck by impulses, run only while they ring: cheap to bake at start-up.
void renderCrack(float* x, int n, int rate, int v) {
    const u32 seed = 7000 + u32(v) * 131;
    Rng rng(seed);
    // A crack's attack: a few ms of noise, high-passed by `hp` (0 none) and low-passed by `lp` (1 none .. 0.08 dull).
    auto attack = [&](int d0, float decay, float gain, float hp, float lp) {
        const int len = minv(n - d0, int(decay * 8.0f * float(rate)) + 1);
        float h = 0, prev = 0, l = 0;
        for (int i = 0; i < len; ++i) {
            const float r = rng.f01() * 2.0f - 1.0f;
            h = hp > 0 ? hp * (h + r - prev) : r;
            prev = r;
            l += (h - l) * lp;
            x[d0 + i] += gain * std::exp(-float(i) / (decay * float(rate))) * l;
        }
    };
    // A mode struck at `times` (sample, ascending) by `amps`: an impulse rings at its amplitude (times `amp`).
    auto mode = [&](const int* times, const float* amps, int count, float f, float dec, float amp) {
        if (f > float(rate) * 0.45f || count <= 0) return;
        const float w = kTau * f / float(rate), r = std::exp(-1.0f / (dec * float(rate))), c = 2.0f * r * std::cos(w), s = std::sin(w);
        const int end = minv(n, times[count - 1] + int(dec * 7.0f * float(rate)));
        float y1 = 0, y2 = 0;
        int k = 0;
        for (int i = times[0]; i < end; ++i) {
            float in = 0;
            while (k < count && times[k] == i) in += amps[k++] * amp * s;
            const float y = c * y1 - r * r * y2 + in;
            y2 = y1;
            y1 = y;
            x[i] += y;
        }
    };
    // A burst: `clicks` cracks from `at`, each gap longer than the last (the crack slowing), all ringing one fragment's modes
    // (from fLo..fHi up in inharmonic steps, decaying in decLo..decHi, the higher ones shorter and quieter).
    auto burst = [&](float at, int clicks, float gain, float fLo, float fHi, float decLo, float decHi, bool thock) {
        int times[12];
        float amps[12];
        int cnt = 0;
        float t = at, gap = 0.0025f + 0.004f * rng.f01();
        for (int c = 0; c < minv(clicks, 12); ++c) {
            const int i = int(t * float(rate));
            if (i >= n) break;
            const float a = gain * (c == 0 ? 1.0f : (0.35f + 0.5f * rng.f01()) * std::pow(0.85f, float(c)));
            times[cnt] = i;
            amps[cnt++] = a;
            attack(i, 0.0006f + 0.0012f * rng.f01(), 0.9f * a, 0.75f + 0.15f * rng.f01(), 0.45f + 0.3f * rng.f01());
            t += gap * (0.8f + 0.4f * rng.f01());
            gap *= 1.15f + 0.2f * rng.f01();
        }
        if (cnt == 0) return;
        float f = fLo + (fHi - fLo) * rng.f01();
        const int modes = 3 + int(rng.f01() * 2.0f);
        for (int m = 0; m < modes; ++m) {
            mode(times, amps, cnt, f, (decLo + (decHi - decLo) * rng.f01()) / (1.0f + 0.5f * float(m)), 0.55f / (1.0f + 0.6f * float(m)));
            f *= 1.45f + 0.5f * rng.f01();
        }
        if (thock) attack(times[0], 0.01f, 1.6f * gain, 0.0f, 0.08f);
    };
    burst(0.0f, 2 + int(rng.f01() * 2.0f), 1.0f, 650.0f, 1500.0f, 0.015f, 0.028f, true);  // the crack
    {
        // Its chirp: a quick fall from about 5 kHz to 1.5 kHz, gone in 20 ms.
        float ph = 0;
        for (int i = 0; i < int(0.02f * float(rate)) && i < n; ++i) {
            const float t = float(i) / float(rate), u = t / 0.02f;
            ph += kTau * (1500.0f + 3500.0f * (1.0f - u) * (1.0f - u)) / float(rate);
            x[i] += 0.25f * std::exp(-t / 0.006f) * std::sin(ph);
        }
    }
    float t = 0.025f + 0.03f * rng.f01();
    const int bursts = 5 + int(rng.f01() * 3.0f);
    for (int b = 0; b < bursts && t < 0.62f; ++b) {
        const float u = t / 0.62f;
        burst(t, 2 + int(rng.f01() * 6.0f), (0.85f - 0.55f * u) * (0.6f + 0.6f * rng.f01()), 900.0f + 1600.0f * u, 2200.0f + 2600.0f * u,
              0.008f, 0.022f, false);
        t += 0.035f + (0.03f + 0.1f * u) * rng.f01();
    }
    for (int k = 0; k < 6; ++k) burst(0.3f + 0.5f * rng.f01(), 1, 0.12f + 0.1f * rng.f01(), 3500.0f, 6500.0f, 0.004f, 0.009f, false);  // splinters
    normalize(x, n, 0.85f);
}

float seconds(int id) {
    if (id >= kSndCrack0) return 0.9f;
    if (id >= kSndShatter0) return 0.7f + 0.35f * float((id - kSndShatter0) / 3);
    switch (id) {
        case kSndTick: return 0.08f;
        case kSndPluck: return 1.3f;
        case kSndKnock: return 0.7f;
        case kSndSlam: return 1.0f;
        case kSndHum: return 0.75f;
        case kSndClink: return 0.3f;
        case kSndGainClick: return 0.08f;
        case kSndArmed: return 1.6f;
        case kSndDropImpact: return 2.4f;
        case kSndCrash: return 1.8f;
        case kSndLevelUp: return 1.0f;
        case kSndNewBest: return 1.4f;
        case kSndEmpty: return 2.4f;
        case kSndUiPress: return 0.06f;
        case kSndUiBack: return 0.07f;
        case kSndClick: return 0.04f;
        case kSndClickBar: return 0.05f;
        case kSndHeart: return 0.45f;
        case kSndTapeStop: return 1.6f;
        default: return 0.5f;
    }
}

void render(int id, float* x, int n, int rate) {
    const float D4 = kRefHz;
    if (id >= kSndCrack0) {
        renderCrack(x, n, rate, id - kSndCrack0);
        return;
    }
    switch (id) {
        case kSndTick: {
            Glass g;
            g.f0 = 1760;
            g.decayScale = 0.05f;
            g.noiseMs = 2;
            addGlass(x, n, rate, g, 0, 1);
            normalize(x, n, 0.35f);
            break;
        }
        case kSndPluck: {
            Glass g;
            g.f0 = D4 * 2.0f;
            g.decayScale = 1.4f;
            g.noiseGain = 0.12f;
            addGlass(x, n, rate, g, 0, 2);
            normalize(x, n, 0.6f);
            break;
        }
        case kSndKnock: {
            Glass g;
            g.f0 = D4;
            g.decayScale = 0.55f;
            g.noiseMs = 4;
            g.noiseGain = 0.35f;
            addGlass(x, n, rate, g, 0, 3);
            addSine(x, n, rate, 140, 80, 0.07f, 0.9f);
            normalize(x, n, 0.7f);
            break;
        }
        case kSndSlam: {
            // Impact only, no ring (the owner: no dings or bongs on slams): the low thud, a short bright tick, a dull thump.
            addSine(x, n, rate, 120, 50, 0.14f, 1.4f);
            addNoise(x, n, rate, 0.008f, 0.5f, 0.85f, 4);
            addNoise(x, n, rate, 0.035f, 0.6f, 0.3f, 14);
            normalize(x, n, 0.85f);
            break;
        }
        case kSndHum: {
            // A rising hum toward the beat: a tone and its octave, a tremolo, swelling.
            float ph = 0, ph2 = 0;
            for (int i = 0; i < n; ++i) {
                const float t = float(i) / float(rate), u = t / seconds(kSndHum);
                const float f = D4 * 2.0f * (1.0f + 0.06f * u);
                ph += kTau * f / float(rate);
                ph2 += kTau * f * 2.0f / float(rate);
                const float trem = 0.75f + 0.25f * std::sin(kTau * 9.0f * t);
                x[i] = (std::sin(ph) + 0.35f * std::sin(ph2)) * u * u * trem;
            }
            normalize(x, n, 0.4f);
            break;
        }
        case kSndClink: {
            Glass g;
            g.f0 = D4 * 4.0f;
            g.decayScale = 0.2f;
            g.noiseMs = 1.5f;
            addGlass(x, n, rate, g, 0, 5);
            normalize(x, n, 0.4f);
            break;
        }
        case kSndGainClick: {
            Glass g;
            g.f0 = 2400;
            g.decayScale = 0.06f;
            g.noiseGain = 0.05f;
            addGlass(x, n, rate, g, 0, 6);
            normalize(x, n, 0.25f);
            break;
        }
        case kSndArmed: {
            float a = 0, b = 0, c = 0, d = 0;
            for (int i = 0; i < n; ++i) {
                const float t = float(i) / float(rate), u = t / seconds(kSndArmed);
                a += kTau * 880.0f / float(rate);
                b += kTau * 883.5f / float(rate);
                c += kTau * 876.5f / float(rate);
                d += kTau * 1760.0f / float(rate);
                const float env = minv(1.0f, t * 8.0f) * (1.0f - u) * (0.7f + 0.3f * std::sin(kTau * 6.0f * t));
                x[i] = env * (std::sin(a) + std::sin(b) + std::sin(c) + 0.4f * std::sin(d));
            }
            normalize(x, n, 0.3f);
            break;
        }
        case kSndDropImpact: {
            addSine(x, n, rate, 120, 34, 0.55f, 1.6f);
            addNoise(x, n, rate, 0.35f, 0.9f, 0.5f, 7);
            Rng rng(8);
            for (int k = 0; k < 22; ++k) {
                Glass g;
                g.f0 = 700.0f + rng.f01() * 5000.0f;
                g.decayScale = 0.3f + rng.f01() * 1.6f;
                g.gain = 0.25f;
                g.noiseGain = 0.0f;
                addGlass(x, n, rate, g, rng.f01() * 0.05f, 100 + u32(k));
            }
            normalize(x, n, 0.95f);
            break;
        }
        case kSndCrash: {
            addNoise(x, n, rate, 0.9f, 1.0f, 0.95f, 9);
            Rng rng(10);
            for (int k = 0; k < 8; ++k) {
                Glass g;
                g.f0 = 3000.0f + rng.f01() * 6000.0f;
                g.decayScale = 1.2f;
                g.gain = 0.12f;
                g.noiseGain = 0;
                addGlass(x, n, rate, g, 0, 200 + u32(k));
            }
            normalize(x, n, 0.55f);
            break;
        }
        case kSndLevelUp:
        case kSndNewBest:
        case kSndEmpty: {
            // Notes of D major as glass plucks: a two-note rise, a four-note figure, a wide chord.
            const float semis[3][4] = {{7, 12, -99, -99}, {0, 4, 7, 12}, {0, 4, 7, 12}};
            const int which = id == kSndLevelUp ? 0 : id == kSndNewBest ? 1 : 2;
            for (int k = 0; k < 4; ++k) {
                if (semis[which][k] < -50) continue;
                Glass g;
                g.f0 = D4 * 2.0f * std::pow(2.0f, semis[which][k] / 12.0f);
                g.decayScale = which == 2 ? 2.4f : 1.1f;
                g.noiseGain = 0.1f;
                addGlass(x, n, rate, g, which == 2 ? 0.0f : 0.11f * float(k), 300 + u32(k) + u32(which) * 10);
            }
            normalize(x, n, which == 2 ? 0.7f : 0.55f);
            break;
        }
        case kSndUiPress:
        case kSndUiBack: {
            Glass g;
            g.f0 = id == kSndUiPress ? 1320 : 880;
            g.decayScale = 0.08f;
            g.noiseGain = 0.1f;
            addGlass(x, n, rate, g, 0, 11);
            normalize(x, n, 0.3f);
            break;
        }
        case kSndClick:
        case kSndClickBar: {
            Glass g;
            g.f0 = id == kSndClick ? 1000 : 1500;
            g.decayScale = 0.04f;
            g.noiseGain = 0.3f;
            addGlass(x, n, rate, g, 0, 12);
            normalize(x, n, id == kSndClick ? 0.4f : 0.55f);
            break;
        }
        case kSndHeart:
            addSine(x, n, rate, 90, 45, 0.07f, 1.0f, 0.0f);
            addSine(x, n, rate, 80, 42, 0.09f, 0.8f, 0.17f);
            normalize(x, n, 0.7f);
            break;
        case kSndTapeStop: {
            float ph = 0;
            for (int i = 0; i < n; ++i) {
                const float t = float(i) / float(rate), u = t / seconds(kSndTapeStop);
                ph += kTau * (220.0f * (1.0f - u) * (1.0f - u) + 20.0f) / float(rate);
                x[i] = (1.0f - u) * (std::sin(ph) + 0.5f * std::sin(ph * 2.0f));
            }
            addNoise(x, n, rate, 0.6f, 0.3f, 0.2f, 13);
            normalize(x, n, 0.5f);
            break;
        }
        default: {
            // A shatter: size s (0..3) and variant v. A bright noise burst, a cloud of short glass partials, a thump from size 2.
            const int s = (id - kSndShatter0) / 3, v = (id - kSndShatter0) % 3;
            const u32 seed = 1000 + u32(id) * 17;
            addNoise(x, n, rate, 0.03f + 0.025f * float(s), 0.9f, 0.9f, seed);
            Rng rng(seed + 1);
            const int parts = 12 + 10 * s;
            for (int k = 0; k < parts; ++k) {
                Glass g;
                g.f0 = (900.0f + rng.f01() * 6500.0f) / (1.0f + 0.25f * float(s));
                g.decayScale = (0.08f + rng.f01() * 0.5f) * (1.0f + 0.5f * float(s));
                g.gain = 0.22f;
                g.noiseGain = 0.0f;
                g.attackMs = 0.5f;
                addGlass(x, n, rate, g, rng.f01() * (0.02f + 0.03f * float(s)) + float(v) * 0.004f, seed + 2 + u32(k));
            }
            if (s >= 2) addSine(x, n, rate, 110, 55, 0.12f + 0.05f * float(s), 0.9f);
            normalize(x, n, 0.55f + 0.12f * float(s));
            break;
        }
    }
}

}  // namespace

const char* soundName(int id) {
    static char buf[16];
    if (id < kSndShatter0) return kNames[id];
    if (id >= kSndCrack0) std::snprintf(buf, sizeof buf, "crack%c", 'a' + (id - kSndCrack0));
    else std::snprintf(buf, sizeof buf, "shatter%d%c", (id - kSndShatter0) / 3, 'a' + (id - kSndShatter0) % 3);
    return buf;
}

float midiHz(float midi) { return 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f); }

Bank::~Bank() { std::free(store_); }

void Bank::build(int sampleRate) {
    rate_ = sampleRate;
    int total = 0;
    for (int id = 0; id < kSndCount; ++id) total += int(seconds(id) * float(rate_));
    std::free(store_);
    store_ = static_cast<float*>(std::calloc(size_t(total), sizeof(float)));
    float* p = store_;
    for (int id = 0; id < kSndCount; ++id) {
        const int n = int(seconds(id) * float(rate_));
        render(id, p, n, rate_);
        s_[id] = {p, n};
        p += n;
    }
}

}  // namespace lw::audio
