#pragma once
// The renderer (TECH_SPEC 5): the Frame block, the scene into the HDR target (the vault, the glass, the light), the lens
// (gfx/post), then the HUD's stroke text and the UI's panels over the tone-mapped image. It owns every GL object.

#include "gfx/frame.h"
#include "gfx/lines.h"
#include "gfx/post.h"
#include "gfx/text.h"
#include "gfx/vfont.h"
#include "gfx/world.h"

namespace lw {

struct FrameDraw {
    FrameUniforms fu;
    bool world = false;              // the vault and the well (false: the clear colour alone)
    V3 clear{0, 0, 0};               // the scene's clear colour (linear)
    const WorldDraw* wd = nullptr;   // the well's contents (gfx/world.h)
    const Camera* cam = nullptr;
    const CapsuleList* lines = nullptr;   // scene lines and soft lights, added after the glass
    const GlowList* glows = nullptr;
    const CapsuleList* hudLines = nullptr;  // over the composite (display-linear, encoded in the shader)
    const GlowList* hudGlows = nullptr;
    const UiBatch* ui = nullptr;     // panels under the HUD's light
    const UiBatch* uiTop = nullptr;  // panels and text over it
    float uiOpacity = 1.0f;
    CompositeParams comp;
    int frameIndex = 0;
};

class Renderer {
public:
    bool init(int w, int h);
    void destroy();
    void draw(const FrameDraw& d, GLuint fbo, int w, int h);
    int lastDrawCalls() const { return drawCalls_; }
    const char* hdrName() const { return post_.format().name; }
    float hdrOutScale() const { return post_.format().outScale; }
    VectorFont& font() { return font_; }
    WorldRenderer& world() { return world_; }

private:
    void drawUi(const UiBatch& b, float opacity);
    int w_ = 0, h_ = 0;
    GLuint ubo_ = 0;
    Post post_;
    LineRenderer lines_;
    VectorFont font_;
    WorldRenderer world_;
    GLuint pText_ = 0, vaoText_ = 0, vboText_ = 0, iboQuads_ = 0, atlas_ = 0;
    GLint uTextSpread_ = -1, uTextOpacity_ = -1;
    int drawCalls_ = 0;
};

}  // namespace lw
