#pragma once
// The one-shots (GAME_DESIGN 11.1): glass. Knocks, clinks, plucks and shatters are one family of synthesized sounds, a few
// inharmonic partials that ring and die under a short noise burst; baked once at start-up into mono buffers (TECH_SPEC 7.4).
// A sound is baked at a reference pitch (D4 for the pitched ones) and played at a ratio picked from the bar's chord.

#include "core/types.h"

namespace lw::audio {

enum SoundId {
    kSndTick, kSndPluck, kSndKnock, kSndSlam, kSndHum, kSndClink, kSndGainClick, kSndArmed, kSndDropImpact, kSndCrash,
    kSndLevelUp, kSndNewBest, kSndEmpty, kSndUiPress, kSndUiBack, kSndClick, kSndClickBar, kSndHeart, kSndTapeStop,
    kSndShatter0,  // four sizes, three variants each: kSndShatter0 + size * 3 + variant
    kSndCrack0 = kSndShatter0 + 12,  // glass cracking under the hardest SLAMs: three variants
    kSndCount = kSndCrack0 + 3
};
const char* soundName(int id);

constexpr float kRefHz = 293.66f;  // D4: the pitched sounds' reference

struct Sound {
    const float* data = nullptr;
    int len = 0;
};

class Bank {
public:
    ~Bank();
    void build(int sampleRate);
    const Sound& get(int id) const { return s_[id]; }
    int rate() const { return rate_; }

private:
    int rate_ = 48000;
    float* store_ = nullptr;
    Sound s_[kSndCount];
};

float midiHz(float midi);

}  // namespace lw::audio
