#include "tools/audio_render.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "audio/band.h"
#include "audio/mixer.h"
#include "sim/world.h"

using namespace lw;
using namespace lw::audio;

bool writeWav16(const char* path, const float* stereo, int frames, int rate) {
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    const u32 dataBytes = u32(frames) * 4;
    auto u32le = [&](u32 v) { std::fwrite(&v, 4, 1, f); };
    auto u16le = [&](u16 v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f);
    u32le(36 + dataBytes);
    std::fwrite("WAVEfmt ", 1, 8, f);
    u32le(16);
    u16le(1);
    u16le(2);
    u32le(u32(rate));
    u32le(u32(rate) * 4);
    u16le(4);
    u16le(16);
    std::fwrite("data", 1, 4, f);
    u32le(dataBytes);
    for (int i = 0; i < frames * 2; ++i) {
        const float x = stereo[i] < -1.0f ? -1.0f : stereo[i] > 1.0f ? 1.0f : stereo[i];
        const i16 s = i16(std::lround(x * 32767.0f));
        std::fwrite(&s, 2, 1, f);
    }
    std::fclose(f);
    return true;
}

int renderAudio(const char* name, const char* out, float seconds, int track, const char* take) {
    if (!out) {
        std::fprintf(stderr, "--out x.wav\n");
        return 2;
    }
    const int rate = 48000;
    // RAVEFORM's three sounds: club (the reference), arcade (bright), velvet (soft).
    setTake(!std::strcmp(take, "arcade") || !std::strcmp(take, "bright") ? 1 : !std::strcmp(take, "velvet") ? 2 : 0);
    static Mixer m;
    m.init(rate);
    const int bpm = sim::trackBpm(track);
    const u32 inc = u32(((u64(bpm) << 32) + 1800) / 3600);
    const double bar = 4.0 * 60.0 / double(bpm);  // seconds
    auto at = [&](double s) { return i64(s * double(rate)); };
    double length = 0;
    const bool sfx = !std::strcmp(name, "sfx"), slams = !std::strcmp(name, "slams");
    if (sfx) {
        // Every one-shot, each after the last has ended (a quarter second apart), so none rings under the next.
        double t = 0.5;
        for (int id = 0; id < kSndCount; ++id) {
            m.play(id, 0.9f, 0, 1, at(t));
            std::printf("%5.2f s  %s\n", t, soundName(id));
            t += double(m.bank().get(id).len) / double(rate) + 0.25;
        }
        length = t + 0.5;
    } else if (slams) {
        // The SLAMs as the game mixes them (feedback.cpp), no music: a default one (the thud), three of the hardest (the thud
        // at 1.0 under each crack at 1.3), then each crack alone at 1.3.
        m.setEnabled(true, 0.0f);
        m.play(kSndSlam, 0.95f, 0, 1, at(0.5));
        std::printf(" 0.50 s  slam\n");
        for (int k = 0; k < 3; ++k) {
            m.play(kSndSlam, 1.0f, 0, 1, at(2.0 + 1.5 * k));
            m.play(kSndCrack0 + k, 1.3f, 0, 1, at(2.0 + 1.5 * k));
            std::printf("%5.2f s  slam + %s\n", 2.0 + 1.5 * k, soundName(kSndCrack0 + k));
        }
        for (int k = 0; k < 3; ++k) {
            m.play(kSndCrack0 + k, 1.3f, 0, 1, at(6.5 + 1.5 * k));
            std::printf("%5.2f s  %s\n", 6.5 + 1.5 * k, soundName(kSndCrack0 + k));
        }
        length = 11.0;
    } else {
        m.anchor(0, inc, track);
        if (!std::strcmp(name, "click")) {
            m.setEnabled(true, false);
            m.click(true);
            length = 8 * bar;
        } else if (!std::strcmp(name, "track")) {
            // Groove 8 bars (the arpeggio joins at bar 4), Build 8, Drop 8, Break 4.
            m.section(sim::Groove, 0);
            m.section(sim::Build, at(8 * bar));
            m.section(sim::DropTime, at(16 * bar));
            m.play(kSndDropImpact, 1.0f, 0, 1, at(16 * bar));
            m.play(kSndCrash, 0.8f, 0, 1, at(16 * bar));
            m.section(sim::Break, at(24 * bar));
            length = 28 * bar + 2.0;
        } else if (!std::strcmp(name, "chain")) {
            m.section(sim::Groove, 0);
            const double beat = bar / 4.0;
            const double t0 = 4 * bar;
            m.play(kSndShatter0 + 9, 1.0f, 0, 1, at(t0));
            m.play(kSndSlam, 0.85f, 0, 0.84f, at(t0));  // (the thud under a four-row burst, as feedback.cpp)
            m.play(kSndCrash, 0.7f, 0, 1, at(t0));
            m.stab(4, 1, at(t0));
            for (int k = 1; k <= 2; ++k) {
                m.play(kSndShatter0 + 3 * k, 0.9f, 0, k == 1 ? 1.189f : 1.498f, at(t0 + beat * 0.5 * k));  // (a third, a fifth up)
                m.stab(1, k + 1, at(t0 + beat * 0.5 * k));
            }
            length = 8 * bar;
        } else if (!std::strcmp(name, "danger")) {
            m.section(sim::Groove, 0);
            length = 8 * bar;
        } else if (!std::strcmp(name, "over")) {
            m.section(sim::Groove, 0);
            m.over(at(4 * bar));
            m.play(kSndTapeStop, 0.7f, 0, 1, at(4 * bar));
            length = 6 * bar + 1.5;
        } else {
            std::fprintf(stderr, "unknown render %s\n", name);
            return 2;
        }
    }
    if (seconds > 0) length = seconds;
    const int frames = int(length * double(rate));
    float* buf = static_cast<float*>(std::calloc(size_t(frames) * 2, sizeof(float)));
    if (!buf) return 1;
    const int block = 512;
    for (int i = 0; i < frames; i += block) {
        if (!std::strcmp(name, "danger")) m.danger(double(i) / rate > 4 * bar ? 2 : 1);
        if (!std::strcmp(name, "track")) m.level(double(i) / rate > 4 * bar ? 0.5f : 0.1f);
        m.mix(buf + i * 2, minv(block, frames - i));
    }
    const bool ok = writeWav16(out, buf, frames, rate);
    std::free(buf);
    std::printf("wrote %s (%.1f s, Track %d, take %s)\n", out, length, track, take);
    return ok ? 0 : 1;
}
