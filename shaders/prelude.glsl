// Per-frame values shared by every program (TECH_SPEC 5; src/gfx/frame.h mirrors it field for field). Members are highp so
// both stages agree on precision.
layout(std140) uniform Frame {
    highp mat4 uViewProj;
    highp mat4 uShadowMat;   // world -> shadow map (xy uv, z depth), already in [0, 1]
    highp vec4 uCamPos;      // xyz eye, w seconds (wrapped to 1000)
    highp vec4 uTime;        // x seconds, y tick interpolation alpha, z beat phase 0..1, w bar phase 0..1
    highp vec4 uScreen;      // w, h, 1/w, 1/h of the target drawn into
    highp vec4 uBeat;        // envelopes: x kick, y snare, z hat, w bass
    highp vec4 uHdr;         // x scene output scale (1, or 1/8 on an 8-bit target), y reference px, z tier, w reduce flashing
    highp vec4 uLight;       // xyz toward the key light (the oculus), w its intensity
    highp vec4 uGridRect;    // the light grid's world rectangle: x0, y0, 1/width, 1/height
    highp vec4 uBg0;         // palette (GAME_DESIGN 7): rgb; w hall level
    highp vec4 uBg1;
    highp vec4 uGrid;
    highp vec4 uGridHot;
    highp vec4 uAccent;
    highp vec4 uGlass;       // x roughness, y absorption, z metal (mirror glass), w dispersion
    highp vec4 uGlass2;      // x bevel, y core level scale, z core half size, w frost
    highp vec4 uShaft;       // x top half width, y bottom half width, z level, w lens shift
    highp vec4 uWell;        // x half width, y height, z danger 0..1, w the Drop's flood 0..1
    highp vec4 uMisc;        // x the Build 0..1, y the hall's dim, z the floor's ripple time, w the vault's feature
};

#ifdef LW_FRAG
// The scene's output: HDR linear light, scaled for an 8-bit fallback target.
vec4 sceneOut(vec3 c, float a) { return vec4(c * uHdr.x, a); }
#endif
