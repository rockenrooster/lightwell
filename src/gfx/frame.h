#pragma once
// The std140 "Frame" uniform block (shaders/prelude.glsl), field for field.

#include "core/mathx.h"

namespace lw {

struct FrameUniforms {
    float viewProj[16];
    float shadowMat[16];
    V4 camPos, time, screen, beat, hdr, light, gridRect;
    V4 bg0, bg1, grid, gridHot, accent;
    V4 glass, glass2, shaft, well, misc;
};
static_assert(sizeof(FrameUniforms) == 128 + 16 * 17, "std140 layout");

}  // namespace lw
