#include "audio/mixer.h"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace lw::audio {

namespace {

// A sound's voice limit (the same glass repeated stays a sound, not a roar).
int limitOf(int s) {
    if (s >= kSndShatter0) return 6;
    switch (s) {
        case kSndClink: return 6;
        case kSndTick: case kSndPluck: return 5;
        case kSndHum: case kSndArmed: case kSndDropImpact: case kSndTapeStop: return 1;
        default: return 3;
    }
}

double steadyNow() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

constexpr float kEffectsGain = 0.5f, kMusicGain = 0.85f;

}  // namespace

Mixer::~Mixer() { std::free(lineMem_); }

void Mixer::init(int sampleRate) {
    rate_ = sampleRate;
    bank_.build(sampleRate);
    band_.init(sampleRate);
    for (Voice& v : voices_) v.sound = -1;
    for (Pending& p : pending_) p.used = false;
    // The reverb's delay lines (prime lengths, about 21 to 44 ms at 48 kHz).
    static const int kLen[kLines] = {1009, 1201, 1361, 1499, 1657, 1811, 1987, 2129};
    int total = 0;
    for (int k = 0; k < kLines; ++k) total += kLen[k] * sampleRate / 48000;
    std::free(lineMem_);
    lineMem_ = static_cast<float*>(std::calloc(size_t(total), sizeof(float)));
    float* p = lineMem_;
    for (int k = 0; k < kLines; ++k) {
        lineLen_[k] = kLen[k] * sampleRate / 48000;
        line_[k] = p;
        p += lineLen_[k];
        linePos_[k] = 0;
        lineLp_[k] = 0;
    }
}

bool Mixer::push(const Command& c) {
    const u32 h = head_.load(std::memory_order_relaxed);
    const u32 t = tail_.load(std::memory_order_acquire);
    if (h - t >= u32(kRing)) {
        dropped_.fetch_add(1);
        return false;
    }
    ring_[h % kRing] = c;
    head_.store(h + 1, std::memory_order_release);
    return true;
}

void Mixer::play(int sound, float gain, float pan, float pitch, i64 atSample) {
    Command c;
    c.type = kCmdPlay;
    c.sound = u8(sound);
    c.gain = gain;
    c.pan = pan;
    c.pitch = pitch;
    c.atSample = atSample;
    push(c);
}

void Mixer::setEnabled(bool effects, float musicVolume) {
    Command c;
    c.type = kCmdSettings;
    c.a = effects ? 1.0f : 0.0f;
    c.b = clampv(musicVolume, 0.0f, 1.0f);
    push(c);
}

void Mixer::anchor(i64 sample, u32 beatInc, int track) {
    Command c;
    c.type = kCmdAnchor;
    c.atSample = sample;
    c.i = track;
    c.a = float(beatInc & 0xFFFF);
    c.b = float(beatInc >> 16);
    push(c);
}

void Mixer::tempo(u32 beatInc, int track, i64 atSample) {
    Command c;
    c.type = kCmdTempo;
    c.atSample = atSample;
    c.i = track;
    c.a = float(beatInc & 0xFFFF);
    c.b = float(beatInc >> 16);
    push(c);
}

void Mixer::section(int s, i64 atSample) {
    Command c;
    c.type = kCmdSection;
    c.i = s;
    c.atSample = atSample;
    push(c);
}

void Mixer::danger(int level) {
    Command c;
    c.type = kCmdDanger;
    c.i = level;
    push(c);
}

void Mixer::pause(bool paused) {
    Command c;
    c.type = kCmdPause;
    c.i = paused ? 1 : 0;
    push(c);
}

void Mixer::click(bool on) {
    Command c;
    c.type = kCmdClick;
    c.i = on ? 1 : 0;
    push(c);
}

void Mixer::stab(int size, int step, i64 atSample) {
    Command c;
    c.type = kCmdStab;
    c.i = size;
    c.a = float(step);
    c.atSample = atSample;
    push(c);
}

void Mixer::level(float intensity) {
    Command c;
    c.type = kCmdLevel;
    c.a = intensity;
    push(c);
}

void Mixer::over(i64 atSample) {
    Command c;
    c.type = kCmdOver;
    c.atSample = atSample;
    push(c);
}

void Mixer::start(const Command& c, int delay) {
    const int s = c.sound;
    if (s < 0 || s >= kSndCount || !effectsOn_) return;
    const int limit = limitOf(s);
    int count = 0, oldestSame = -1, freeV = -1, oldest = -1;
    u32 oldestSameAge = ~0u, oldestAge = ~0u;
    for (int i = 0; i < kVoices; ++i) {
        const Voice& v = voices_[i];
        if (v.sound < 0) {
            if (freeV < 0) freeV = i;
            continue;
        }
        if (v.sound == s && v.fadeStep == 0) {
            ++count;
            if (v.age < oldestSameAge) oldestSameAge = v.age, oldestSame = i;
        }
        if (v.age < oldestAge) oldestAge = v.age, oldest = i;
    }
    const int slot = count >= limit ? oldestSame : (freeV >= 0 ? freeV : oldest);
    if (slot < 0) return;
    Voice& v = voices_[slot];
    // The voice it replaces (its sound at the limit, or every voice busy) is not cut dead: it moves to a free voice, if
    // there is one, and dies away there over 30 ms (the owner: the clears "cut off suddenly"; a chain's hum did).
    if (v.sound >= 0 && freeV >= 0) {
        voices_[freeV] = v;
        voices_[freeV].fadeStep = 1.0f / (0.03f * float(rate_));
    }
    v.fade = 1;
    v.fadeStep = 0;
    v.sound = s;
    v.pos = 0;
    v.step = c.pitch * float(bank_.rate()) / float(rate_);
    const float a = (clampv(c.pan, -1.0f, 1.0f) + 1.0f) * 0.25f * 3.14159265f;
    v.gl = c.gain * std::cos(a) * 1.414f;
    v.gr = c.gain * std::sin(a) * 1.414f;
    v.delay = delay;
    v.age = ++voiceAge_;
    v.send = s >= kSndShatter0 || s == kSndPluck || s == kSndEmpty || s == kSndDropImpact ? 0.45f : 0.25f;
}

void Mixer::mix(float* out, int frames) {
    stampOut_.store(steadyNow(), std::memory_order_release);
    for (int done = 0; done < frames; done += kChunk) mixChunk(out + done * 2, minv(kChunk, frames - done));
    songOut_.store(song_, std::memory_order_release);
    musicLevelOut_.store(musicLevel_, std::memory_order_relaxed);
    mixCalls_.fetch_add(1, std::memory_order_relaxed);
}

void Mixer::reverb(const float* in, float* out, int frames) {
    // A feedback delay network (8 lines, a Hadamard mix, a damping low-pass each): about 1.6 s of tail, the vault's.
    const float fb = 0.83f, damp = 0.35f;
    for (int i = 0; i < frames; ++i) {
        float y[kLines];
        for (int k = 0; k < kLines; ++k) {
            const float v = line_[k][linePos_[k]];
            lineLp_[k] += (v - lineLp_[k]) * (1.0f - damp);
            y[k] = lineLp_[k];
        }
        // Fast Walsh-Hadamard over 8, normalised.
        for (int h = 1; h < kLines; h <<= 1)
            for (int a = 0; a < kLines; a += h * 2)
                for (int b = a; b < a + h; ++b) {
                    const float x0 = y[b], x1 = y[b + h];
                    y[b] = x0 + x1;
                    y[b + h] = x0 - x1;
                }
        const float n = 0.35355339f;
        const float inL = in[i * 2], inR = in[i * 2 + 1];
        float oL = 0, oR = 0;
        for (int k = 0; k < kLines; ++k) {
            const float in1 = (k & 1) ? inR : inL;
            line_[k][linePos_[k]] = y[k] * n * fb + in1 * 0.5f;
            if (++linePos_[k] >= lineLen_[k]) linePos_[k] = 0;
            if (k & 1) oR += y[k] * n;
            else oL += y[k] * n;
        }
        out[i * 2] = oL * 0.6f;
        out[i * 2 + 1] = oR * 0.6f;
    }
}

void Mixer::mixChunk(float* out, int frames) {
    // Commands from the game thread: now, or into the pending list for their song sample.
    u32 t = tail_.load(std::memory_order_relaxed);
    const u32 h = head_.load(std::memory_order_acquire);
    while (t != h) {
        const Command& c = ring_[t % kRing];
        bool placed = false;
        if (c.atSample >= 0 && c.type != kCmdAnchor && c.atSample > song_) {
            for (Pending& p : pending_)
                if (!p.used) {
                    p.c = c;
                    p.used = true;
                    placed = true;
                    break;
                }
        }
        if (!placed) {
            switch (c.type) {
                case kCmdPlay: start(c, 0); break;
                case kCmdSettings:
                    effectsOn_ = c.a > 0.5f;
                    musicVolume_ = c.b;
                    break;
                case kCmdAnchor: {
                    const u32 inc = u32(c.a) | (u32(c.b) << 16);
                    band_.anchor(inc, c.i);
                    // The anchor's sample may already be mixed (the heard clock lags the mix by the output's latency): skip
                    // the band's phase ahead to where the mix is.
                    if (c.atSample >= 0 && c.atSample < song_) {
                        float dummy[2 * 64], dummy2[2 * 64];
                        i64 skip = song_ - c.atSample;
                        band_.setEnabled(false);
                        while (skip > 0) {
                            const int n = int(minv<i64>(skip, 64));
                            std::memset(dummy, 0, sizeof dummy);
                            std::memset(dummy2, 0, sizeof dummy2);
                            band_.render(dummy, dummy2, n, true, bank_);
                            skip -= n;
                        }
                        band_.setEnabled(true);
                    }
                    break;
                }
                case kCmdTempo: band_.tempo(u32(c.a) | (u32(c.b) << 16), c.i); break;
                case kCmdSection: band_.section(c.i); break;
                case kCmdDanger: band_.danger(c.i); break;
                case kCmdPause:
                    paused_ = c.i != 0;
                    band_.setPaused(paused_);
                    break;
                case kCmdClick: band_.click(c.i != 0); break;
                case kCmdStab: band_.stab(c.i, int(c.a)); break;
                case kCmdLevel: band_.level(c.a); break;
                case kCmdOver: band_.over(); break;
                default: break;
            }
        }
        ++t;
    }
    tail_.store(t, std::memory_order_release);
    // Pending commands that fall inside this chunk (while the song runs).
    if (!paused_) {
        for (Pending& p : pending_) {
            if (!p.used || p.c.atSample >= song_ + frames) continue;
            const int delay = int(maxv<i64>(0, p.c.atSample - song_));
            const Command& c = p.c;
            switch (c.type) {
                case kCmdPlay: start(c, delay); break;
                case kCmdTempo: band_.tempo(u32(c.a) | (u32(c.b) << 16), c.i); break;
                case kCmdSection: band_.section(c.i); break;
                case kCmdStab: band_.stab(c.i, int(c.a)); break;
                case kCmdOver: band_.over(); break;
                default: break;
            }
            p.used = false;
        }
    }
    std::memset(fx_, 0, sizeof(float) * 2 * size_t(frames));
    std::memset(music_, 0, sizeof(float) * 2 * size_t(frames));
    std::memset(send_, 0, sizeof(float) * 2 * size_t(frames));
    // The band (its music and its reverb send).
    // The music's volume (SETTINGS, MUSIC; 0 off), eased over a tenth of a second so a slider drag never clicks.
    musicLevel_ += (musicVolume_ - musicLevel_) * minv(1.0f, float(frames) / (0.1f * float(rate_)));
    if (musicLevel_ > 1e-3f) {
        band_.render(music_, send_, frames, !paused_, bank_);
        for (int i = 0; i < frames * 2; ++i) send_[i] *= musicLevel_;  // the music's reverb follows its volume
    } else if (!paused_) {
        band_.setEnabled(false);
        band_.render(music_, send_, frames, true, bank_);
        band_.setEnabled(true);
        std::memset(music_, 0, sizeof(float) * 2 * size_t(frames));
        std::memset(send_, 0, sizeof(float) * 2 * size_t(frames));
    }
    // The one-shots.
    int inUse = 0;
    for (Voice& v : voices_) {
        if (v.sound < 0) continue;
        ++inUse;
        const Sound& s = bank_.get(v.sound);
        int i = 0;
        if (v.delay > 0) {
            const int d = minv(v.delay, frames);
            v.delay -= d;
            i = d;
        }
        for (; i < frames; ++i) {
            const int k = int(v.pos);
            if (k + 1 >= s.len) {
                v.sound = -1;
                break;
            }
            if (v.fadeStep > 0 && (v.fade -= v.fadeStep) <= 0) {
                v.sound = -1;
                break;
            }
            const float f = v.pos - float(k);
            const float x = (s.data[k] + (s.data[k + 1] - s.data[k]) * f) * v.fade;
            fx_[i * 2] += x * v.gl;
            fx_[i * 2 + 1] += x * v.gr;
            send_[i * 2] += x * v.gl * v.send;
            send_[i * 2 + 1] += x * v.gr * v.send;
            v.pos += v.step;
        }
    }
    voicesInUse_.store(inUse);
    reverb(send_, wet_, frames);
    const float mg = kMusicGain * musicLevel_;
    for (int i = 0; i < frames * 2; ++i) out[i] = music_[i] * mg + fx_[i] * kEffectsGain + wet_[i] * 0.35f;
    if (tone_.load()) {
        const double step = 440.0 * 6.283185307179586 / double(rate_);
        for (int i = 0; i < frames; ++i) {
            const float s = 0.12f * float(std::sin(tonePhase_));
            tonePhase_ += step;
            if (tonePhase_ > 6.283185307179586) tonePhase_ -= 6.283185307179586;
            out[i * 2] += s;
            out[i * 2 + 1] += s;
        }
    }
    // A soft limiter under -1 dBFS: instant attack, about 100 ms release.
    const float thr = 0.841f;
    const float release = 1.0f - std::exp(-1.0f / (0.1f * float(rate_)));
    for (int i = 0; i < frames; ++i) {
        const float peak = std::fmax(std::fabs(out[i * 2]), std::fabs(out[i * 2 + 1]));
        if (peak * limGain_ > thr) limGain_ = thr / peak;
        else limGain_ += (1.0f - limGain_) * release;
        out[i * 2] *= limGain_;
        out[i * 2 + 1] *= limGain_;
    }
    if (!paused_) song_ += frames;
}

}  // namespace lw::audio
