#pragma once
// Feedback (GAME_DESIGN 9, 11): the rules' events become sounds for the mixer, sent ahead to land on their beat, and haptic
// pulses, with rate limits. No graphics: the headless tool renders audio through it too.

#include "audio/mixer.h"
#include "sim/world.h"

namespace lw {

enum HapticKind { kHapticLight = 0, kHapticMedium = 1, kHapticStrong = 2, kHapticWin = 3, kHapticLose = 4, kHapticDouble = 5, kHapticDrop = 6 };

class Feedback {
public:
    void init(audio::Mixer* mixer) { mixer_ = mixer; }
    void setEnabled(bool sound, bool haptics) {
        sound_ = sound;
        haptics_ = haptics;
    }
    // After each tick of the rules. `anchor` is the song sample of tick 0 (the band's), so a scheduled event's sample is
    // anchor + atTick x 800 + atSub.
    void onTick(const sim::World& w, i64 anchor);
    float slamForce = 1;  // how hard a SLAM this tick hits (the flick's speed: 0.6 .. 2.5; the view's)
    void uiTap();
    void uiBack();
    int takeHaptics(int* out, int max);

private:
    void play(int sound, float gain, float pan, float pitch, i64 atSample);
    void haptic(int kind);
    audio::Mixer* mixer_ = nullptr;
    bool sound_ = true, haptics_ = true;
    int pending_[16] = {};
    int pendingCount_ = 0;
    double lastHaptic_ = -1;
};

}  // namespace lw
