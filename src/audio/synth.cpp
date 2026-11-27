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
    // Whole-number overtones (the note, its octave, the fifth over that, two octaves): a glass tone with a pitch, so that
    // played at a chord tone's ratio all of it is in the music's key (they were a bell's: 2.76, 5.40, 8.93, between the
    // notes; the owner, 2026-11-26: "shouldn't the bell sounds and everything else be in key with the music too?").
    float ratios[4] = {1.0f, 2.0f, 3.0f, 4.0f};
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

// A ring-out: the buffer's last part (from `from` of its length) fades to nothing, so a partial still ringing at the buffer's
// end dies away and is not cut (the owner, on the clears: "it seems to cut off suddenly").
void ringOut(float* x, int n, float from) {
    const int a = int(float(n) * from);
    for (int i = a; i < n; ++i) {
        const float u = float(i - a) / float(n - a);
        x[i] *= (1.0f - u) * (1.0f - u);
    }
}

// A crack (the hardest SLAMs, the owner's ask): glass giving way, the fifth design. The first rang like bells ("bell
// dings"); the second, dense crackle, was the closest but "more electrical" (the same six tones colouring every click: a
// buzz; half its energy hiss above 8 kHz; clicks evenly spread, like static); the third, struck fragments ringing 10-45 ms,
// was "chunky ice cubes falling into a glass cup"; the fourth rang each click at its own pitch: "watery" (damped sines at
// random pitches are drops). So: the second's dry clicks and snaps and nothing that rings. No modes: one fixed gentle
// tilt over everything (less hiss, no tone). The run breaks in avalanches as a fracture does: a click sets off a few or
// many more within milliseconds (a power law: most clusters small, a few big and loud), silence between, the gaps growing
// as it slows. The first snap carries more low-mid body: a stiff pane giving way.
void renderCrack(float* x, int n, int rate, int v) {
    const u32 seed = 7000 + u32(v) * 211;
    Rng rng(seed);
    // A burst of noise, high-passed by `hp` (0 none .. 0.97 a bright tick) and low-passed by `lp` (1 none .. 0.1 dull).
    auto click = [&](float at, float decay, float gain, float hp, float lp) {
        const int d0 = int(at * float(rate));
        if (d0 >= n) return;
        const int len = minv(n - d0, int(decay * 10.0f * float(rate)) + 1);
        float h = 0, prev = 0, l = 0;
        for (int i = 0; i < len; ++i) {
            const float r = rng.f01() * 2.0f - 1.0f;
            h = hp > 0 ? hp * (h + r - prev) : r;
            prev = r;
            l += (h - l) * lp;
            x[d0 + i] += gain * std::exp(-float(i) / (decay * float(rate))) * l;
        }
    };
    // The snaps (the crack and its branches): a broadband crack and a dull thock of low-passed noise (its bass left to the SLAM).
    const int snaps = 3 + int(rng.f01() * 2.0f);
    for (int s = 0; s < snaps; ++s) {
        const float at = s == 0 ? 0.0f : 0.03f + 0.3f * rng.f01();
        const float g = s == 0 ? 1.0f : 0.5f + 0.3f * rng.f01();
        click(at, 0.002f + 0.0015f * rng.f01(), 1.8f * g, 0.9f, 1.0f);
        click(at, 0.008f, 2.0f * g, 0.96f, 0.12f);
        if (s == 0) click(at, 0.004f, 1.2f, 0.6f, 0.3f);  // the body, a few hundred Hz to 3 kHz
    }
    // The run: avalanches over 0.62 s. A cluster's size is a power law; a bigger one is louder; its clicks fall off.
    float t = 0.002f;
    for (int left = 260; left > 0 && t < 0.62f;) {
        const float u = t / 0.62f;
        const int count = minv(left, 1 + int(minv(24.0f, 1.0f / (1.0f - rng.f01()) - 1.0f)));
        const float lead = (1.0f - 0.6f * u) * minv(1.2f, 0.2f * std::sqrt(float(count)) * (0.6f + 0.8f * rng.f01()));
        for (int j = 0; j < count; ++j) {
            const float q = rng.f01();
            const float gain = lead * (j == 0 ? 1.0f : 0.25f + 0.75f * q * q) * std::exp(-0.1f * float(j));
            click(t, 0.0002f + 0.0009f * rng.f01(), gain, 0.55f + 0.42f * rng.f01(), 0.5f + 0.5f * rng.f01());
            const float r = rng.f01();
            t += 0.0004f + 0.0035f * r * r;
        }
        left -= count;
        t += (0.002f + 0.025f * u) * -std::log(1.0f - rng.f01());  // the quiet before the next one
    }
    for (int k = 0; k < 6; ++k) click(0.62f + rng.f01() * 0.2f, 0.0004f, 0.2f, 0.95f, 1.0f);  // grains
    // The tilt: a one-pole low-pass at 5.5 kHz with a quarter of the dry signal kept (a shelf: nothing resonant).
    const float a = 1.0f - std::exp(-kTau * 5500.0f / float(rate));
    float lp = 0;
    for (int i = 0; i < n; ++i) {
        lp += (x[i] - lp) * a;
        x[i] = lp + 0.25f * (x[i] - lp);
    }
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
            g.f0 = D4 * 6.0f;  // (the fifth over the reference note: feedback.cpp plays it at the chord root's ratio)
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
            // A rising hum toward the beat: a tone and its octave, a tremolo, swelling, then let go over its last fifth (it
            // starts when the rows light, so it can outlast the burst: it must not stop dead at its loudest).
            float ph = 0, ph2 = 0;
            for (int i = 0; i < n; ++i) {
                const float t = float(i) / float(rate), u = t / seconds(kSndHum);
                const float f = D4 * 2.0f * (1.0f - 0.06f * maxv(0.0f, 1.0f - u / 0.8f));  // it rises onto the note, not past it
                ph += kTau * f / float(rate);
                ph2 += kTau * f * 2.0f / float(rate);
                const float trem = 0.75f + 0.25f * std::sin(kTau * 9.0f * t);
                const float env = u < 0.8f ? (u / 0.8f) * (u / 0.8f) : (1.0f - u) * (1.0f - u) * 25.0f;
                x[i] = (std::sin(ph) + 0.35f * std::sin(ph2)) * env * trem;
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
            g.f0 = D4 * 8.0f;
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
                a += kTau * D4 * 3.0f / float(rate);
                b += kTau * D4 * 3.012f / float(rate);
                c += kTau * D4 * 2.988f / float(rate);
                d += kTau * D4 * 6.0f / float(rate);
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
                // (In tune as the shatters: octaves and fifths of the reference note, a hair of detune each.)
                static const float kTuned[6] = {2, 3, 4, 6, 8, 12};
                const float pick = rng.f01() * 6.0f;
                g.f0 = D4 * kTuned[minv(5, int(pick))] * (1.0f + (pick - std::floor(pick) - 0.5f) * 0.004f);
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
                // (In tune as the shatters: octaves and a fifth of the reference note, whole-number overtones.)
                static const float kTuned[3] = {8, 12, 16};
                const float pick = rng.f01();
                g.f0 = kRefHz * kTuned[minv(2, int(pick * 3.0f))] * (1.0f + (pick - 0.5f) * 0.006f);
                g.ratios[1] = 2.0f, g.ratios[2] = 3.0f, g.ratios[3] = 4.0f;
                g.decayScale = 1.2f;
                g.gain = 0.12f;
                g.noiseGain = 0;
                addGlass(x, n, rate, g, 0, 200 + u32(k));
            }
            ringOut(x, n, 0.5f);
            normalize(x, n, 0.55f);
            break;
        }
        case kSndLevelUp:
        case kSndNewBest:
        case kSndEmpty: {
            // Glass plucks on the reference note, its fifth and octaves (no third: played at a chord root's ratio they fit a
            // major and a minor chord alike): a two-note rise, a four-note figure, a wide chord.
            const float semis[3][4] = {{7, 12, -99, -99}, {0, 7, 12, 19}, {0, 7, 12, 19}};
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
            g.f0 = D4 * (id == kSndUiPress ? 4.0f : 3.0f);  // (the note two octaves up; back, the fifth under it)
            g.decayScale = 0.08f;
            g.noiseGain = 0.1f;
            addGlass(x, n, rate, g, 0, 11);
            normalize(x, n, 0.3f);
            break;
        }
        case kSndClick:
        case kSndClickBar: {
            Glass g;
            g.f0 = D4 * (id == kSndClick ? 4.0f : 6.0f);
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
            // In tune (the owner: "I don't like the off keyness"): every partial is an octave or a fifth of the reference
            // note with whole-number overtones, so played at a chord tone's ratio (feedback.cpp) the whole cloud is that
            // tone, its octaves and fifths. Bigger ones sit lower. A hair of detune each keeps the shimmer.
            const int s = (id - kSndShatter0) / 3, v = (id - kSndShatter0) % 3;
            const u32 seed = 1000 + u32(id) * 17;
            addNoise(x, n, rate, 0.03f + 0.025f * float(s), 0.9f, 0.9f, seed);
            Rng rng(seed + 1);
            const int parts = 12 + 10 * s;
            for (int k = 0; k < parts; ++k) {
                Glass g;
                static const float kTuned[8] = {2, 3, 4, 6, 8, 12, 16, 24};
                const float pick = rng.f01();
                g.f0 = kRefHz * kTuned[minv(7, int(pick * 6.0f) + (s == 0 ? 2 : s == 1 ? 1 : 0))] * (1.0f + (pick * 6.0f - std::floor(pick * 6.0f) - 0.5f) * 0.004f);
                g.ratios[1] = 2.0f, g.ratios[2] = 3.0f, g.ratios[3] = 4.0f;
                g.decayScale = (0.08f + rng.f01() * 0.5f) * (1.0f + 0.5f * float(s));
                g.gain = 0.22f;
                g.noiseGain = 0.0f;
                g.attackMs = 0.5f;
                addGlass(x, n, rate, g, rng.f01() * (0.02f + 0.03f * float(s)) + float(v) * 0.004f, seed + 2 + u32(k));
            }
            if (s >= 2) addSine(x, n, rate, 110, 55, 0.12f + 0.05f * float(s), 0.9f);
            ringOut(x, n, 0.45f);  // (its slowest partials are still at a seventh of their level at the buffer's end)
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
