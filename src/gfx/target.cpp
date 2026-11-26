#include "gfx/target.h"

#include <cstdlib>
#include <cstring>

#include "core/log.h"
#include "core/png.h"

#ifndef GL_R11F_G11F_B10F
#define GL_R11F_G11F_B10F 0x8C3A
#endif
#ifndef GL_UNSIGNED_INT_10F_11F_11F_REV
#define GL_UNSIGNED_INT_10F_11F_11F_REV 0x8C3B
#endif
#ifndef GL_COMPARE_REF_TO_TEXTURE
#define GL_COMPARE_REF_TO_TEXTURE 0x884E
#endif

namespace lw {

namespace {

bool hasExtension(const char* name) {
    GLint n = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &n);
    for (GLint i = 0; i < n; ++i) {
        const char* e = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, GLuint(i)));
        if (e && !std::strcmp(e, name)) return true;
    }
    return false;
}

// A tiny target of this format: does the driver call it complete?
bool renderable(GLenum internal, GLenum format, GLenum type) {
    GLuint tex = 0, fbo = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GLint(internal), 4, 4, 0, format, type, nullptr);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && glGetError() == GL_NO_ERROR;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &tex);
    while (glGetError() != GL_NO_ERROR) {
    }
    return ok;
}

}  // namespace

HdrFormat detectHdrFormat() {
    HdrFormat f;
    const bool floatExt = hasExtension("GL_EXT_color_buffer_float") || hasExtension("EXT_color_buffer_float");
    const bool halfExt = floatExt || hasExtension("GL_EXT_color_buffer_half_float") || hasExtension("EXT_color_buffer_half_float");
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    const bool desktop = true;  // a desktop GL or ES-on-desktop context renders float targets
#else
    const bool desktop = false;
#endif
    if ((floatExt || desktop) && renderable(GL_R11F_G11F_B10F, GL_RGB, GL_UNSIGNED_INT_10F_11F_11F_REV)) {
        f.internal = GL_R11F_G11F_B10F;
        f.format = GL_RGB;
        f.type = GL_UNSIGNED_INT_10F_11F_11F_REV;
        f.name = "R11F_G11F_B10F";
    } else if ((halfExt || desktop) && renderable(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT)) {
        f.internal = GL_RGBA16F;
        f.format = GL_RGBA;
        f.type = GL_HALF_FLOAT;
        f.name = "RGBA16F";
    } else {
        f.outScale = 0.125f;
        f.name = "RGBA8 (8-bit fallback: the light clips)";
    }
    return f;
}

bool Target::create(int width, int height, bool withDepth, bool linear, GLenum internal, GLenum format, GLenum type) {
    destroy();
    w = width;
    h = height;
    glGenTextures(1, &color);
    glBindTexture(GL_TEXTURE_2D, color);
    glTexImage2D(GL_TEXTURE_2D, 0, GLint(internal), w, h, 0, format, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    if (withDepth) {
        glGenRenderbuffers(1, &depth);
        glBindRenderbuffer(GL_RENDERBUFFER, depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    }
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        LW_ERR("target %dx%d incomplete (0x%x)", w, h, status);
        return false;
    }
    return true;
}

bool Target::createShadow(int size) {
    destroy();
    w = h = size;
    depthTexture = true;
    glGenTextures(1, &depth);
    glBindTexture(GL_TEXTURE_2D, depth);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT16, w, h, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        LW_ERR("shadow target %d incomplete (0x%x)", size, status);
        return false;
    }
    return true;
}

void Target::destroy() {
    if (fbo) glDeleteFramebuffers(1, &fbo);
    if (color) glDeleteTextures(1, &color);
    if (depth) {
        if (depthTexture) glDeleteTextures(1, &depth);
        else glDeleteRenderbuffers(1, &depth);
    }
    fbo = color = depth = 0;
    depthTexture = false;
}

void Target::bind() const {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w, h);
}

bool captureBound(const char* path, int w, int h) {
    u8* px = static_cast<u8*>(std::malloc(size_t(w) * size_t(h) * 4));
    if (!px) return false;
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    const bool ok = writePng(path, px, u32(w), u32(h), true);
    std::free(px);
    if (ok) LW_LOG("capture: wrote %s (%dx%d)", path, w, h);
    return ok;
}

}  // namespace lw
