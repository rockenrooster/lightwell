#include "game/feedback.h"

#include <cmath>

#include "audio/synth.h"
#include "core/clock.h"
#include "core/tuning.h"

namespace lw {

using namespace audio;

namespace {
int popcount(u32 m) {
    int n = 0;
    while (m) {
        m &= m - 1;
        ++n;
    }
    return n;
}
}  // namespace

void Feedback::play(int sound, float gain, float pan, float pitch, i64 atSample) {
    if (!sound_ || !mixer_) return;
    mixer_->play(sound, gain * tune.effectsLevel, pan, pitch, atSample);
}

void Feedback::haptic(int kind) {
    if (!haptics_ || pendingCount_ >= 16) return;
    const double now = nowSeconds();
    if (kind == kHapticLight && now - lastHaptic_ < 0.06) return;  // a light tick at most every 60 ms
    lastHaptic_ = now;
    pending_[pendingCount_++] = kind;
}

int Feedback::takeHaptics(int* out, int max) {
    const int n = minv(max, pendingCount_);
    for (int i = 0; i < n; ++i) out[i] = pending_[i];
    pendingCount_ = 0;
    return n;
}

namespace {
// The ratio of the bar's chord root over the reference note, folded into three quarters to one and a half: the sounds
// outside onTick (the interface's) sit in the music's key as the rest do.
float rootRatio(auto* mixer) {
    if (!mixer) return 1.0f;
    int chord[4], root;
    mixer->chord(chord, root);
    float r = midiHz(float(root + chord[0])) / kRefHz;
    while (r >= 1.5f) r *= 0.5f;
    while (r < 0.75f) r *= 2.0f;
    return r;
}
}  // namespace

void Feedback::uiTap() { play(kSndUiPress, 0.8f, 0, rootRatio(mixer_), -1); }
void Feedback::uiBack() { play(kSndUiBack, 0.8f, 0, rootRatio(mixer_), -1); }

void Feedback::onTick(const sim::World& w, i64 anchor) {
    if (!mixer_) return;
    // The bar's chord (TECH_SPEC 7.5): every sound the player makes is pitched to it.
    int chord[4], root;
    mixer_->chord(chord, root);
    auto ratio = [&](int tone, int octave) {
        const float midi = float(root + chord[tone & 3] + 12 * octave);
        return midiHz(midi) / kRefHz;
    };
    // A chord tone's ratio folded into three quarters to one and a half (the same note, an octave that suits the sample).
    auto fold = [](float r) {
        while (r >= 1.5f) r *= 0.5f;
        while (r < 0.75f) r *= 2.0f;
        return r;
    };
    auto sampleOf = [&](i32 atTick, i32 atSub) { return anchor + i64(atTick - 1) * 800 + i64(atSub); };
    static int plucks = 0;
    for (int e = 0; e < w.eventCount; ++e) {
        const sim::Event& ev = w.events[e];
        switch (ev.type) {
            // (A move's tick is the chord's fifth, a blocked one its root under that; every pitched sound here goes by the chord.)
            case sim::EvMoved: play(kSndTick, 0.5f, float(w.ax) / 4.0f - 1.0f, fold(ratio(0, 0)), -1); break;
            case sim::EvTurned: play(kSndPluck, 0.26f, float(w.ax) / 4.0f - 1.0f, ratio(plucks++, 0), -1); break;
            case sim::EvBlocked: play(kSndTick, 0.25f, 0, fold(ratio(0, 0)) * (2.0f / 3.0f), -1); break;
            case sim::EvLocked: {
                // A lock: a glass knock pitched to the chord's root, lower the lower it lands. A SLAM: impact only, no dings
                // or bongs (the owner, 2026-11-26).
                const int h = w.height();
                if (ev.a) {
                    // Heavier the farther it fell and the harder the flick: the thud louder; the hardest flicks (from 1.6
                    // times the standard's force, as the cracks of light) crack the glass, the crackle on top, louder by how
                    // hard, the thud at its full weight under it (it is the heavy half of the hit). A strong buzz from 8 rows or a crack.
                    const float force = clampv(slamForce, 0.6f, 2.5f);
                    const float power = clampv(0.4f + float(ev.b) / 12.0f, 0.4f, 1.0f) * minv(force, 1.5f);
                    const float top = clampv((force - 1.6f) / 0.9f, 0.0f, 1.0f);
                    static int cracks = 0;
                    if (top > 0) {
                        const int v = cracks++ % 3;
                        play(kSndSlam, 0.85f + 0.15f * top, 0, ratio(0, 0), -1);
                        play(kSndCrack0 + v, 0.9f + 0.4f * top, 0, 0.94f + 0.06f * float((cracks * 7) % 3), -1);
                    } else {
                        play(kSndSlam, minv(1.0f, 0.7f + 0.25f * power), 0, ratio(0, 0), -1);
                    }
                    haptic(ev.b >= 8 || top > 0 ? kHapticStrong : kHapticMedium);
                } else {
                    play(kSndKnock, 0.7f, 0, ratio(0, h > 9 ? 1 : 0), -1);
                    haptic(kHapticLight);
                }
                break;
            }
            case sim::EvLit: {
                // Sent ahead: the shatter and the chord's stab land on the burst's beat (TECH_SPEC 7.4); the hum rises to it.
                const int rows = popcount(ev.mask);
                const int size = clampv(rows, 1, 4) - 1;
                const i64 at = sampleOf(ev.atTick, ev.atSub);
                static int variant = 0;
                play(kSndShatter0 + size * 3 + (variant++ % 3), 0.7f + 0.1f * float(size), 0, fold(ratio(ev.a - 1, 0)), at);
                mixer_->stab(rows, ev.a, at);
                if (size >= 3) play(kSndCrash, rows >= 5 ? 0.85f : 0.7f, 0, fold(ratio(0, 0)), at);
                // The force under the glass: from two rows a thud on the same beat (the SLAM's, impact only), louder and lower
                // by the rows, a little more in a chain. One row stays a clean pop.
                if (rows >= 2) {
                    const float r = float(minv(rows, 5) - 2);
                    play(kSndSlam, minv(1.0f, 0.35f + 0.25f * r + 0.08f * float(maxv<int>(1, ev.a) - 1)), 0, 1.0f - 0.08f * r, at);
                }
                // (The hum on a tone of the chord, higher by the rows: it was 6% a row, between the notes.)
                play(kSndHum, 0.35f + 0.1f * float(rows), 0, fold(ratio(minv(rows, 4) - 1, 0)), -1);
                break;
            }
            case sim::EvBurst: haptic(ev.a >= 3 ? kHapticStrong : ev.a >= 2 ? kHapticMedium : kHapticLight); break;
            case sim::EvFell: {
                static int clinks = 0;
                if (clinks++ % 2 == 0) play(kSndClink, 0.35f, 0, ratio(clinks / 2, 1), -1);
                break;
            }
            case sim::EvGain: play(kSndGainClick, 0.4f, -0.6f, fold(ratio(ev.a, 0)), -1); break;  // (up the chord's tones by the step)
            case sim::EvArmed:
                play(kSndArmed, 0.6f, 0, ratio(0, 1), -1);
                haptic(kHapticLight);
                break;
            case sim::EvDropQueued: {
                const i64 at = sampleOf(ev.atTick, ev.atSub);
                play(kSndDropImpact, 1.0f, 0, fold(ratio(0, 0)), at);
                play(kSndCrash, 0.8f, 0, fold(ratio(0, 0)), at);
                mixer_->section(sim::DropTime, at);
                break;
            }
            case sim::EvDropFired: haptic(kHapticDrop); break;  // (its own: the top of the ladder is not a three-row burst's buzz)
            case sim::EvSection:
                if (ev.a != sim::DropTime) mixer_->section(ev.a, -1);
                break;
            case sim::EvLevelUp: play(kSndLevelUp, 0.6f, 0, ratio(0, 0), -1); break;
            case sim::EvTrack: mixer_->tempo(w.beatInc, w.track, sampleOf(ev.atTick, 800)); break;
            case sim::EvDanger: mixer_->danger(ev.a); break;
            case sim::EvEmpty: play(kSndEmpty, 0.8f, 0, ratio(0, 0), -1); break;
            case sim::EvOver:
                play(kSndTapeStop, 0.7f, 0, 1.0f, -1);
                mixer_->over(-1);
                haptic(kHapticStrong);
                break;
            default: break;
        }
    }
    // The song's density follows the height (GAME_DESIGN 11.3: the arpeggio above height 6).
    mixer_->level(float(w.height()) / 18.0f);
}

}  // namespace lw
