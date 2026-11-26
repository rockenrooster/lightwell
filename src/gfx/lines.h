#pragma once
// RAVEFORM's two light primitives (its look.md section 9), ported to OpenGL ES 3.0: the capsule (a segment with a half width,
// a colour per end, round or flat ends, and here an optional soft skirt) and the soft light (a Gaussian disc). Both are
// screen-space pixels with a top-left origin, linear HDR colours, premultiplied output. The scene adds them into the HDR
// target; the HUD adds them over the tone-mapped image with the sRGB encode on (TECH_SPEC 5.6, 5.8).

#include "core/mathx.h"
#include "gfx/gl.h"

namespace lw {

struct CapsuleInst {
    float x0, y0, x1, y1;
    float r0, g0, b0, halfWidth;
    float r1, g1, b1, flags;  // 1 flat start, 2 flat end, 4 disc; + 8 x skirt px (a soft glow outside the edge)
};
static_assert(sizeof(CapsuleInst) == 48, "capsule instance");

struct GlowInst {
    float x, y, radius, pad;
    float r, g, b, a;
};
static_assert(sizeof(GlowInst) == 32, "glow instance");

enum : int { kCapFlatStart = 1, kCapFlatEnd = 2, kCapDisc = 4 };

template <typename T, int N>
struct InstList {
    T v[N];
    int n = 0;
    static constexpr int kMax = N;
    void clear() { n = 0; }
    T* add() { return n < N ? &v[n++] : nullptr; }
};

struct CapsuleList : InstList<CapsuleInst, 6144> {
    void line(V2 a, V2 b, float halfWidth, V3 c0, V3 c1, int ends = 0, float skirt = 0.0f) {
        CapsuleInst* c = add();
        if (!c) return;
        *c = {a.x, a.y, b.x, b.y, c0.x, c0.y, c0.z, halfWidth, c1.x, c1.y, c1.z, float(ends) + 8.0f * float(int(skirt + 0.5f))};
    }
    void line(V2 a, V2 b, float halfWidth, V3 col) { line(a, b, halfWidth, col, col); }
    void disc(V2 p, float radius, V3 col, float skirt = 0.0f) { line(p, p, radius, col, col, kCapDisc, skirt); }
};

struct GlowList : InstList<GlowInst, 2048> {
    void glow(V2 p, float radius, V3 col) {
        GlowInst* g = add();
        if (g) *g = {p.x, p.y, radius, 0, col.x, col.y, col.z, 1};
    }
};

class LineRenderer {
public:
    bool init();
    void destroy();
    // `encode`: the colours are display-linear and the target holds encoded sRGB (the HUD over the composite).
    // Blending is the caller's (additive for light).
    void drawCapsules(const CapsuleList& list, bool encode);
    void drawGlows(const GlowList& list, bool encode);
    int drawCalls() const { return drawCalls_; }
    void resetCounters() { drawCalls_ = 0; }

private:
    GLuint progCap_ = 0, progGlow_ = 0;
    GLuint vaoCap_ = 0, vboCap_ = 0, vaoGlow_ = 0, vboGlow_ = 0;
    GLint encCap_ = -1, encGlow_ = -1;
    int drawCalls_ = 0;
};

}  // namespace lw
