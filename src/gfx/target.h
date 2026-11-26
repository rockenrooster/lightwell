#pragma once
// Render targets: a colour texture (8-bit or the device's HDR format) with an optional depth buffer, or a depth texture
// alone (the shadow map). TECH_SPEC 5.1, 5.2.

#include "gfx/gl.h"

namespace lw {

// The HDR colour format the context can render to (TECH_SPEC 5.1): R11F_G11F_B10F, else RGBA16F, else RGBA8 with the
// scene scaled by 1/8 (Frame.uHdr.x). Decided once after the context exists.
struct HdrFormat {
    GLenum internal = GL_RGBA8, format = GL_RGBA, type = GL_UNSIGNED_BYTE;
    float outScale = 1.0f;  // what scene shaders multiply their output by (1, or 1/8 on an 8-bit fallback)
    const char* name = "RGBA8";
};
HdrFormat detectHdrFormat();

struct Target {
    GLuint fbo = 0, color = 0, depth = 0;
    int w = 0, h = 0;
    bool depthTexture = false;

    // A colour target; `withDepth` adds a 24-bit depth renderbuffer.
    bool create(int width, int height, bool withDepth, bool linear, GLenum internal = GL_RGBA8, GLenum format = GL_RGBA,
                GLenum type = GL_UNSIGNED_BYTE);
    bool createHdr(int width, int height, bool withDepth, const HdrFormat& f) {
        return create(width, height, withDepth, true, f.internal, f.format, f.type);
    }
    // A depth texture alone, sampled with comparison (the shadow map).
    bool createShadow(int size);
    void destroy();
    void bind() const;  // binds and sets the viewport
};

// Reads the bound framebuffer (RGBA8) into a PNG. Desktop targets are bottom-up.
bool captureBound(const char* path, int w, int h);

}  // namespace lw
