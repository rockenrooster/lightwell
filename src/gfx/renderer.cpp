#include "gfx/renderer.h"

#include <cstddef>
#include <initializer_list>
#include <cstring>

#include "core/log.h"
#include "gfx/shader.h"

namespace lw {

bool Renderer::init(int w, int h) {
    w_ = w;
    h_ = h;
    const HdrFormat fmt = detectHdrFormat();
    LW_LOG("renderer: HDR target %s", fmt.name);
    // The Frame block first: WebGL refuses any draw while a program's uniform block has no buffer.
    glGenBuffers(1, &ubo_);
    glBindBuffer(GL_UNIFORM_BUFFER, ubo_);
    {
        FrameUniforms zero;
        std::memset(&zero, 0, sizeof zero);
        glBufferData(GL_UNIFORM_BUFFER, sizeof(FrameUniforms), &zero, GL_DYNAMIC_DRAW);
    }
    glBindBufferBase(GL_UNIFORM_BUFFER, kFrameBinding, ubo_);
    if (!post_.init(w, h, fmt) || !lines_.init() || !font_.init() || !world_.init(w, h, fmt)) return false;

    // The UI's panels and small text (GLOWTIDE's signed-distance batch).
    const char* atlasSampler[] = {"uAtlas"};
    pText_ = buildProgram("text.vert", "text.frag", atlasSampler, 1);
    if (!pText_) return false;
    uTextSpread_ = glGetUniformLocation(pText_, "uSpread");
    uTextOpacity_ = glGetUniformLocation(pText_, "uOpacity");
    static u16 quadIdx[UiBatch::kMaxQuads * 6];
    for (int q = 0; q < UiBatch::kMaxQuads; ++q) {
        const u16 b = u16(q * 4);
        const u16 idx[6] = {b, u16(b + 1), u16(b + 2), u16(b + 2), u16(b + 1), u16(b + 3)};
        std::memcpy(quadIdx + q * 6, idx, sizeof idx);
    }
    glGenVertexArrays(1, &vaoText_);
    glBindVertexArray(vaoText_);
    glGenBuffers(1, &iboQuads_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, iboQuads_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof quadIdx, quadIdx, GL_STATIC_DRAW);
    glGenBuffers(1, &vboText_);
    glBindBuffer(GL_ARRAY_BUFFER, vboText_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(UiVertex) * UiBatch::kMaxQuads * 4, nullptr, GL_STREAM_DRAW);
    struct A {
        int n;
        GLenum type;
        GLboolean norm;
        size_t off;
    } const attrs[6] = {{2, GL_FLOAT, GL_FALSE, offsetof(UiVertex, x)},          {2, GL_FLOAT, GL_FALSE, offsetof(UiVertex, u)},
                        {4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(UiVertex, fill)}, {4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(UiVertex, stroke)},
                        {4, GL_FLOAT, GL_FALSE, offsetof(UiVertex, p0)},         {4, GL_FLOAT, GL_FALSE, offsetof(UiVertex, p1)}};
    for (int i = 0; i < 6; ++i) {
        glEnableVertexAttribArray(GLuint(i));
        glVertexAttribPointer(GLuint(i), attrs[i].n, attrs[i].type, attrs[i].norm, sizeof(UiVertex), (void*)attrs[i].off);
    }
    glBindVertexArray(0);
    int aw = 0, ah = 0;
    const unsigned char* pixels = fontAtlas(aw, ah);
    glGenTextures(1, &atlas_);
    glBindTexture(GL_TEXTURE_2D, atlas_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, aw, ah, 0, GL_RED, GL_UNSIGNED_BYTE, pixels);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    checkGl("Renderer::init");
    return true;
}

void Renderer::destroy() {
    world_.destroy();
    post_.destroy();
    lines_.destroy();
    if (pText_) glDeleteProgram(pText_);
    for (GLuint* b : {&ubo_, &vboText_, &iboQuads_})
        if (*b) glDeleteBuffers(1, b), *b = 0;
    if (vaoText_) glDeleteVertexArrays(1, &vaoText_);
    if (atlas_) glDeleteTextures(1, &atlas_);
    pText_ = vaoText_ = atlas_ = 0;
}

void Renderer::drawUi(const UiBatch& b, float opacity) {
    if (b.quads() == 0) return;
    glBindBuffer(GL_ARRAY_BUFFER, vboText_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(UiVertex) * UiBatch::kMaxQuads * 4, nullptr, GL_STREAM_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(sizeof(UiVertex) * size_t(b.quads()) * 4), b.vertices());
    glUseProgram(pText_);
    glUniform1f(uTextSpread_, fontSpread());
    glUniform1f(uTextOpacity_, opacity);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlas_);
    glBindVertexArray(vaoText_);
    glDrawElements(GL_TRIANGLES, b.quads() * 6, GL_UNSIGNED_SHORT, nullptr);
    glBindVertexArray(0);
    ++drawCalls_;
}

void Renderer::draw(const FrameDraw& d, GLuint fbo, int w, int h) {
    lines_.resetCounters();
    world_.resetCounters();
    drawCalls_ = 0;
    if (w != w_ || h != h_) {
        w_ = w;
        h_ = h;
        post_.resize(w, h);
        world_.resize(w, h);
    }
    FrameUniforms fu = d.fu;
    fu.screen = V4(float(w), float(h), 1.0f / float(w), 1.0f / float(h));
    fu.hdr.x = post_.format().outScale;
    glBindBuffer(GL_UNIFORM_BUFFER, ubo_);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(FrameUniforms), &fu, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, kFrameBinding, ubo_);

    if (d.world && d.wd) world_.prepare(*d.wd, *d.cam, lines_);

    // The scene, HDR.
    post_.scene.bind();
    glDepthMask(GL_TRUE);
    const float s = post_.format().outScale;
    glClearColor(d.clear.x * s, d.clear.y * s, d.clear.z * s, 1.0f);
    glClearDepthf(1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (d.world && d.wd) {
        world_.drawOpaque(*d.wd, lines_);
        post_.copyForRefraction();
        world_.drawGlass(*d.wd, post_.refr.color);
        world_.drawShaftNear();
    }
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    if (d.glows) lines_.drawGlows(*d.glows, false);
    if (d.lines) lines_.drawCapsules(*d.lines, false);
    glDisable(GL_BLEND);

    // The lens, into the output.
    post_.finish(fbo, w, h, d.comp, d.frameIndex);

    // The HUD's light and the UI's panels over the tone-mapped image.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w, h);
    glEnable(GL_BLEND);
    if (d.ui) {
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        drawUi(*d.ui, d.uiOpacity);
    }
    glBlendFunc(GL_ONE, GL_ONE);
    if (d.hudGlows) lines_.drawGlows(*d.hudGlows, true);
    if (d.hudLines) lines_.drawCapsules(*d.hudLines, true);
    if (d.uiTop) {
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        drawUi(*d.uiTop, d.uiOpacity);
    }
    glDisable(GL_BLEND);
    drawCalls_ += lines_.drawCalls() + world_.drawCalls() + 12;
    checkGl("Renderer::draw");
}

}  // namespace lw
