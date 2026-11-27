#include "gfx/post.h"

#include "core/log.h"
#include <initializer_list>
#include "game/design_data.h"
#include "gfx/shader.h"

namespace lw {

bool Post::init(int w, int h, const HdrFormat& f) {
    fmt_ = f;
    const char* downS[] = {"uSrc"};
    const char* upS[] = {"uCoarse", "uLevel"};
    const char* compS[] = {"uScene", "uBloom"};
    const char* fxaaS[] = {"uSrc"};
    pDown_ = buildProgram("fullscreen.vert", "bloom_down.frag", downS, 1);
    pUp_ = buildProgram("fullscreen.vert", "bloom_up.frag", upS, 2);
    pComp_ = buildProgram("fullscreen.vert", "composite.frag", compS, 2);
    pFxaa_ = buildProgram("fullscreen.vert", "fxaa.frag", fxaaS, 1);
    if (!pDown_ || !pUp_ || !pComp_ || !pFxaa_) return false;
    dTexel_ = glGetUniformLocation(pDown_, "uTexel");
    dScale_ = glGetUniformLocation(pDown_, "uScale");
    uTexel_ = glGetUniformLocation(pUp_, "uTexel");
    uW_ = glGetUniformLocation(pUp_, "uW");
    cTone_ = glGetUniformLocation(pComp_, "uTone");
    cTone2_ = glGetUniformLocation(pComp_, "uTone2");
    cVig_ = glGetUniformLocation(pComp_, "uVig");
    cGrade_ = glGetUniformLocation(pComp_, "uGrade");
    cFloor_ = glGetUniformLocation(pComp_, "uFloor");
    cFrame_ = glGetUniformLocation(pComp_, "uFrame");
    for (int i = 0; i < 4; ++i) {
        const char name[] = {'u', 'S', 'h', 'o', 'c', 'k', char('0' + i), 0};
        cShock_[i] = glGetUniformLocation(pComp_, name);
    }
    fRcp_ =glGetUniformLocation(pFxaa_, "uRcp");
    glGenVertexArrays(1, &vaoEmpty_);
    return resize(w, h);
}

bool Post::resize(int w, int h) {
    w_ = w;
    h_ = h;
    bool ok = scene.createHdr(w, h, true, fmt_);
    ok = ok && refr.createHdr(maxv(1, w / 2), maxv(1, h / 2), false, fmt_);
    int lw = w, lh = h;
    for (int i = 0; i < 6; ++i) {
        lw = maxv(1, lw / 2);
        lh = maxv(1, lh / 2);
        ok = ok && down_[i].createHdr(lw, lh, false, fmt_);
        if (i < 5) ok = ok && up_[i].createHdr(lw, lh, false, fmt_);
    }
    ok = ok && ldr_.create(w, h, false, true);
    if (!ok) LW_ERR("post: targets at %dx%d failed", w, h);
    return ok;
}

void Post::destroy() {
    scene.destroy();
    refr.destroy();
    for (Target& t : down_) t.destroy();
    for (Target& t : up_) t.destroy();
    ldr_.destroy();
    for (GLuint* p : {&pDown_, &pUp_, &pComp_, &pFxaa_})
        if (*p) glDeleteProgram(*p), *p = 0;
    if (vaoEmpty_) glDeleteVertexArrays(1, &vaoEmpty_);
    vaoEmpty_ = 0;
}

void Post::copyForRefraction() {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, scene.fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, refr.fbo);
    glBlitFramebuffer(0, 0, scene.w, scene.h, 0, 0, refr.w, refr.h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, scene.fbo);
    glViewport(0, 0, scene.w, scene.h);
}

void Post::bloom(int levels) {
    levels = clampv(levels, 2, 6);
    // look.json's weights over the levels kept, renormalised (RAVEFORM look.md 3: low tiers drop the coarsest).
    float sum = 0;
    for (int i = 0; i < levels; ++i) sum += design::kBloomWeights[i];
    for (int i = 0; i < 6; ++i) weights_[i] = i < levels ? design::kBloomWeights[i] / sum : 0.0f;
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(vaoEmpty_);
    glUseProgram(pDown_);
    glActiveTexture(GL_TEXTURE0);
    const Target* src = &scene;
    for (int i = 0; i < levels; ++i) {
        down_[i].bind();
        glBindTexture(GL_TEXTURE_2D, src->color);
        glUniform2f(dTexel_, 1.0f / float(src->w), 1.0f / float(src->h));
        glUniform1f(dScale_, i == 0 ? 1.0f / fmt_.outScale : 1.0f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        src = &down_[i];
    }
    glUseProgram(pUp_);
    const Target* coarse = &down_[levels - 1];
    float coarseW = weights_[levels - 1];
    for (int i = levels - 2; i >= 0; --i) {
        up_[i].bind();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, coarse->color);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, down_[i].color);
        glUniform2f(uTexel_, 1.0f / float(coarse->w), 1.0f / float(coarse->h));
        glUniform2f(uW_, coarseW, weights_[i]);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        coarse = &up_[i];
        coarseW = 1.0f;
    }
    glActiveTexture(GL_TEXTURE0);
}

void Post::finish(GLuint out, int w, int h, const CompositeParams& p, int frameIndex) {
    bloom(p.bloomLevels);
    const bool fxaa = p.fxaa;
    if (fxaa) ldr_.bind();
    else {
        glBindFramebuffer(GL_FRAMEBUFFER, out);
        glViewport(0, 0, w, h);
    }
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(vaoEmpty_);
    glUseProgram(pComp_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, scene.color);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, up_[0].color);
    const float bleedSpan = design::kBleedEnd - design::kBleedStart;
    glUniform4f(cTone_, p.exposure, 1.0f / (design::kWhitePoint * design::kWhitePoint), design::kBleedAmount, design::kBleedStart);
    glUniform4f(cTone2_, 1.0f / bleedSpan, p.bloomStrength, p.grain, 1.0f / fmt_.outScale);
    glUniform4f(cVig_, p.vignette, design::kVignetteInner, design::kVignetteOuter, p.aberrationPx);
    glUniform4f(cGrade_, design::kGradeSaturation, design::kGradeVibrance, design::kGradeContrast, 1.0f);
    glUniform4f(cFloor_, p.floorLineV, p.floorLevel, p.rippleTime, maxv(0.01f, p.floorFade));
    glUniform4f(cFrame_, 1.0f / float(w), 1.0f / float(h), float(frameIndex), p.rippleAmp);
    for (int i = 0; i < 4; ++i)
        glUniform4f(cShock_[i], p.shock[i][0] * float(w), p.shock[i][1] * float(h), p.shock[i][2] * float(h), p.shock[i][3] * float(h));
    glDrawArrays(GL_TRIANGLES, 0, 3);
    if (fxaa) {
        glBindFramebuffer(GL_FRAMEBUFFER, out);
        glViewport(0, 0, w, h);
        glUseProgram(pFxaa_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, ldr_.color);
        glUniform2f(fRcp_, 1.0f / float(w), 1.0f / float(h));
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(0);
}

}  // namespace lw
