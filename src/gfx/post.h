#pragma once
// The lens (TECH_SPEC 5.2 passes 5, 7, 8, 9; GAME_DESIGN 8.6): the HDR scene target, the half-resolution copy the glass
// refracts, RAVEFORM's bloom pyramid, the composite (floor mirror, vignette, tone map, grade, grain) and FXAA.

#include "gfx/target.h"

namespace lw {

struct CompositeParams {
    float exposure = 1.0f;
    float bloomStrength = 0.95f;
    float vignette = 0.18f;
    float aberrationPx = 0.0f;
    float grain = 1.5f;            // code values
    float floorLineV = -1.0f;      // the floor line in uv (bottom-up); below it the mirror
    float floorLevel = 0.0f;       // reflection level
    float floorFade = 0.15f;       // uv distance over which the reflection fades out
    float rippleTime = 0.0f;
    float rippleAmp = 1.0f;        // the floor's swell (UNDERTOW's water: more)
    int bloomLevels = 6;           // 4 Low, 5 Medium, 6 High (TECH_SPEC 5.9)
    bool fxaa = true;
    // Shock waves: centre (uv, bottom-up), radius and strength (shares of the frame's height); strength 0 = none. The first
    // is the strongest.
    float shock[4][4] = {};
};

class Post {
public:
    bool init(int w, int h, const HdrFormat& f);
    void destroy();
    // The scene and its copy at this size (a resize or a turned browser window).
    bool resize(int w, int h);
    const HdrFormat& format() const { return fmt_; }

    Target scene;  // full resolution, HDR, depth
    Target refr;   // half resolution: the opaque scene the glass refracts
    void copyForRefraction();
    // Bloom from the scene, the composite into `out` (FXAA through an 8-bit target when asked).
    void finish(GLuint out, int w, int h, const CompositeParams& p, int frameIndex);

private:
    void bloom(int levels);
    HdrFormat fmt_;
    int w_ = 0, h_ = 0;
    Target down_[6], up_[5], ldr_;
    GLuint pDown_ = 0, pUp_ = 0, pComp_ = 0, pFxaa_ = 0, vaoEmpty_ = 0;
    GLint dTexel_ = -1, dScale_ = -1, uTexel_ = -1, uW_ = -1;
    GLint cTone_ = -1, cTone2_ = -1, cVig_ = -1, cGrade_ = -1, cFloor_ = -1, cFrame_ = -1, fRcp_ = -1, cShock_[4] = {-1, -1, -1, -1};
    float weights_[6] = {};
};

}  // namespace lw
