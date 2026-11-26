#include "gfx/world.h"

#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <cstring>

#include "core/log.h"
#include "core/rng.h"
#include "gfx/shader.h"

namespace lw {

namespace {

M4 lookAt(V3 eye, V3 target, V3 up) {
    const V3 f = normalize(target - eye);
    const V3 s = normalize(cross(f, up));
    const V3 u = cross(s, f);
    M4 m;
    m.at(0, 0) = s.x, m.at(0, 1) = s.y, m.at(0, 2) = s.z, m.at(0, 3) = -dot(s, eye);
    m.at(1, 0) = u.x, m.at(1, 1) = u.y, m.at(1, 2) = u.z, m.at(1, 3) = -dot(u, eye);
    m.at(2, 0) = -f.x, m.at(2, 1) = -f.y, m.at(2, 2) = -f.z, m.at(2, 3) = dot(f, eye);
    return m;
}

M4 perspective(float fovY, float aspect, float zn, float zf) {
    const float t = 1.0f / std::tan(fovY * 0.5f);
    M4 p;
    p.at(0, 0) = t / aspect;
    p.at(1, 1) = t;
    p.at(2, 2) = (zf + zn) / (zn - zf);
    p.at(2, 3) = 2.0f * zf * zn / (zn - zf);
    p.at(3, 2) = -1.0f;
    p.at(3, 3) = 0.0f;
    return p;
}

u16 toHalf(float f) {
    u32 x;
    std::memcpy(&x, &f, 4);
    const u32 sign = (x >> 16) & 0x8000u;
    int e = int((x >> 23) & 0xFF) - 127 + 15;
    u32 m = x & 0x7FFFFFu;
    if (e <= 0) return u16(sign);
    if (e >= 31) return u16(sign | 0x7BFFu);
    return u16(sign | (u32(e) << 10) | (m >> 13));
}

GLuint makeBuffer(GLenum target, GLsizeiptr size, const void* data, GLenum usage) {
    GLuint b = 0;
    glGenBuffers(1, &b);
    glBindBuffer(target, b);
    glBufferData(target, size, data, usage);
    return b;
}

void meshAttribs() {
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, x));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, nx));
}

void instAttribs(int first, int count, GLsizei stride) {
    for (int i = 0; i < count; ++i) {
        glEnableVertexAttribArray(GLuint(first + i));
        glVertexAttribPointer(GLuint(first + i), 4, GL_FLOAT, GL_FALSE, stride, (void*)(size_t(i) * 16));
        glVertexAttribDivisor(GLuint(first + i), 1);
    }
}

}  // namespace

void Camera::update() {
    view = lookAt(eye, target, V3(0, 1, 0));
    proj = perspective(fovY, float(w) / float(h), 5.0f, 400.0f);
    viewProj = proj * view;
}

bool Camera::project(V3 p, float& sx, float& sy, float* depth) const {
    const V4 c = mul(viewProj, V4(p, 1.0f));
    if (c.w <= 1e-4f) return false;
    sx = (c.x / c.w * 0.5f + 0.5f) * float(w);
    sy = (0.5f - c.y / c.w * 0.5f) * float(h);
    if (depth) *depth = c.w;
    return true;
}

V3 Camera::unproject(float sx, float sy, float z) const {
    // A ray from the eye through the pixel, met with the plane z.
    const float nx = sx / float(w) * 2.0f - 1.0f, ny = 1.0f - sy / float(h) * 2.0f;
    const float t = std::tan(fovY * 0.5f);
    const V3 f = normalize(target - eye);
    const V3 s = normalize(cross(f, V3(0, 1, 0)));
    const V3 u = cross(s, f);
    const V3 dir = normalize(f + s * (nx * t * float(w) / float(h)) + u * (ny * t));
    const float k = std::fabs(dir.z) > 1e-6f ? (z - eye.z) / dir.z : 0.0f;
    return eye + dir * k;
}

float Camera::pixelsPerUnit(float depth) const { return float(h) / (2.0f * depth * std::tan(fovY * 0.5f)); }

Camera fitCamera(int w, int h, float topPx, float bottomPx) {
    Camera c;
    c.w = maxv(1, w);
    c.h = maxv(1, h);
    const float contentLo = kFloorY, contentHi = kWellH + 1.15f;
    const float usable = maxv(float(c.h) * 0.3f, float(c.h) - topPx - bottomPx);
    const float ppu = minv(usable / (contentHi - contentLo), 0.98f * float(c.w) / 10.6f);
    const float D = float(c.h) / (ppu * 2.0f * std::tan(c.fovY * 0.5f));
    const float contentPx = (contentHi - contentLo) * ppu;
    const float centrePx = topPx + (float(c.h) - topPx - bottomPx - contentPx) * 0.5f + contentPx * 0.5f;
    const float yMid = (contentHi + contentLo) * 0.5f - (float(c.h) * 0.5f - centrePx) / ppu;
    const float pitch = 4.0f * kPi / 180.0f;
    c.target = V3(0, yMid, 0);
    c.eye = V3(0, yMid + D * std::sin(pitch), D * std::cos(pitch));
    c.update();
    return c;
}

bool WorldRenderer::init(int w, int h, const HdrFormat& fmt) {
    fmt_ = fmt;
    const char* cellS[] = {"uEnv", "uRefr", "uLightGrid", "uShadow", "uNoise"};
    const char* solidS[] = {"uEnv", "uLightGrid", "uShadow", "uNoise"};
    const char* envS[] = {"uEnv"};
    const char* srcS[] = {"uSrc"};
    const char* shaftS[] = {"uNoise", "uShadow"};
    pCell_ = buildProgram("cell.vert", "cell.frag", cellS, 5);
    pSolid_ = buildProgram("solid.vert", "solid.frag", solidS, 4);
    pShadow_ = buildProgram("shadow.vert", "shadow.frag");
    pDebris_ = buildProgram("debris.vert", "debris.frag", envS, 1);
    pHall_ = buildProgram("fullscreen.vert", "hall.frag");
    pBlur_ = buildProgram("fullscreen.vert", "blur.frag", srcS, 1);
    pBack_ = buildProgram("fullscreen.vert", "back.frag", srcS, 1);
    pShaft_ = buildProgram("shaft.vert", "shaft.frag", shaftS, 2);
    pEnv_ = buildProgram("fullscreen.vert", "envgen.frag");
    if (!pCell_ || !pSolid_ || !pShadow_ || !pDebris_ || !pHall_ || !pBlur_ || !pBack_ || !pShaft_ || !pEnv_) return false;
    hallParams_ = glGetUniformLocation(pHall_, "uHall");
    blurDir_ = glGetUniformLocation(pBlur_, "uDir");
    solidMat_ = glGetUniformLocation(pSolid_, "uMat");
    shaftNear_ = glGetUniformLocation(pShaft_, "uNear");
    shaftMarch_ = glGetUniformLocation(pShaft_, "uMarch");
    envFace_ = glGetUniformLocation(pEnv_, "uEnvFace");

    scratch_ = new MeshData;  // init only (half a megabyte)
    MeshData& m = *scratch_;

    // The cell: mesh, then four instance vec4s from location 2.
    m.clear();
    buildCellMesh(m, look_.bevel);
    cellIndices_ = m.ni;
    glGenVertexArrays(1, &vaoCell_);
    glBindVertexArray(vaoCell_);
    vboCellMesh_ = makeBuffer(GL_ARRAY_BUFFER, GLsizeiptr(sizeof(MeshVertex) * size_t(m.nv)), m.v, GL_STATIC_DRAW);
    meshAttribs();
    iboCell_ = makeBuffer(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(sizeof(u16) * size_t(m.ni)), m.idx, GL_STATIC_DRAW);
    vboCellInst_ = makeBuffer(GL_ARRAY_BUFFER, sizeof(CellInst) * WorldDraw::kMaxCells, nullptr, GL_STREAM_DRAW);
    instAttribs(2, 4, sizeof(CellInst));

    // Debris: eight chunk shapes, three instance vec4s.
    m.clear();
    buildDebrisMeshes(m, debrisPer_);
    glGenVertexArrays(1, &vaoDebris_);
    glBindVertexArray(vaoDebris_);
    vboDebrisMesh_ = makeBuffer(GL_ARRAY_BUFFER, GLsizeiptr(sizeof(MeshVertex) * size_t(m.nv)), m.v, GL_STATIC_DRAW);
    meshAttribs();
    iboDebris_ = makeBuffer(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(sizeof(u16) * size_t(m.ni)), m.idx, GL_STATIC_DRAW);
    vboDebrisInst_ = makeBuffer(GL_ARRAY_BUFFER, sizeof(DebrisInst) * (WorldDraw::kMaxDebris / 8), nullptr, GL_STREAM_DRAW);
    instAttribs(2, 3, sizeof(DebrisInst));

    // The vault's fixed geometry (GAME_DESIGN 8.2): the wall, the frame (rails half a cell wide, the plinth, the lintel),
    // the floor.
    m.clear();
    const float railIn = kWellHalfW + 0.12f, railOut = railIn + 0.5f, top = kWellH + 1.15f;
    m.box({-railOut - 1.2f, kFloorY, kWallZ - 0.3f}, {railOut + 1.2f, top + 0.6f, kWallZ}, true);
    solidRanges_[0][0] = 0;
    solidRanges_[0][1] = m.ni;
    const int f0 = m.ni;
    m.box({-railOut, kFloorY, kWallZ}, {-railIn, top, 0.62f}, true);
    m.box({railIn, kFloorY, kWallZ}, {railOut, top, 0.62f}, true);
    m.box({-railOut - 0.1f, kFloorY, kWallZ}, {railOut + 0.1f, 0.0f, 0.70f}, true);
    m.box({-railOut - 0.1f, kWellH + 0.67f, kWallZ}, {railOut + 0.1f, top, 0.68f}, true);
    solidRanges_[1][0] = f0;
    solidRanges_[1][1] = m.ni - f0;
    const int fl = m.ni;
    {
        const V3 n(0, 1, 0);
        const int a = m.vert({-40, kFloorY, -30}, n), b = m.vert({40, kFloorY, -30}, n), c = m.vert({40, kFloorY, 12}, n),
                  d = m.vert({-40, kFloorY, 12}, n);
        m.tri(a, d, c);
        m.tri(a, c, b);
    }
    solidRanges_[2][0] = fl;
    solidRanges_[2][1] = m.ni - fl;
    glGenVertexArrays(1, &vaoSolid_);
    glBindVertexArray(vaoSolid_);
    vboSolid_ = makeBuffer(GL_ARRAY_BUFFER, GLsizeiptr(sizeof(MeshVertex) * size_t(m.nv)), m.v, GL_STATIC_DRAW);
    meshAttribs();
    iboSolid_ = makeBuffer(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(sizeof(u16) * size_t(m.ni)), m.idx, GL_STATIC_DRAW);
    glBindVertexArray(0);
    delete scratch_;
    scratch_ = nullptr;
    glGenVertexArrays(1, &vaoEmpty_);

    // Textures: the light grid, the noise, the environment cube.
    glGenTextures(1, &gridTex_);
    glBindTexture(GL_TEXTURE_2D, gridTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, kGridW, kGridH, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    {
        static u8 px[64 * 64 * 4];
        Rng rng(5);
        // Value noise, smoothed once, so the veins and the shaft's streaks have shape.
        float raw[64 * 64 * 4];
        for (float& v : raw) v = rng.f01();
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x)
                for (int c = 0; c < 4; ++c) {
                    float s = 0;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) s += raw[(((y + dy) & 63) * 64 + ((x + dx) & 63)) * 4 + c];
                    px[(y * 64 + x) * 4 + c] = u8(clampv((s / 9.0f - 0.5f) * 2.2f + 0.5f, 0.0f, 1.0f) * 255.0f);
                }
        glGenTextures(1, &noiseTex_);
        glBindTexture(GL_TEXTURE_2D, noiseTex_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
    glGenTextures(1, &env_);
    glBindTexture(GL_TEXTURE_CUBE_MAP, env_);
    for (int f = 0; f < 6; ++f)
        glTexImage2D(GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f), 0, GL_RGBA8, 128, 128, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    if (!shadow_.createShadow(1024)) return false;
    shadow_.bind();
    glClearDepthf(1.0f);
    glClear(GL_DEPTH_BUFFER_BIT);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    resize(w, h);
    envDirty_ = true;
    checkGl("WorldRenderer::init");
    return true;
}

void WorldRenderer::destroy() {
    for (GLuint* p : {&pHall_, &pBlur_, &pBack_, &pSolid_, &pCell_, &pShadow_, &pDebris_, &pShaft_, &pEnv_})
        if (*p) glDeleteProgram(*p), *p = 0;
    for (GLuint* b : {&vboCellMesh_, &iboCell_, &vboCellInst_, &vboDebrisMesh_, &iboDebris_, &vboDebrisInst_, &vboSolid_, &iboSolid_})
        if (*b) glDeleteBuffers(1, b), *b = 0;
    for (GLuint* v : {&vaoCell_, &vaoDebris_, &vaoSolid_, &vaoEmpty_})
        if (*v) glDeleteVertexArrays(1, v), *v = 0;
    for (GLuint* t : {&gridTex_, &noiseTex_})
        if (*t) glDeleteTextures(1, t), *t = 0;
    if (env_) glDeleteTextures(1, &env_);
    env_ = 0;
    hall_[0].destroy();
    hall_[1].destroy();
    shadow_.destroy();
}

void WorldRenderer::resize(int w, int h) {
    w_ = w;
    h_ = h;
    hall_[0].createHdr(maxv(1, w / 4), maxv(1, h / 4), false, fmt_);
    hall_[1].createHdr(maxv(1, w / 4), maxv(1, h / 4), false, fmt_);
}

void WorldRenderer::setLook(const VaultLook& look) {
    look_ = look;
    envDirty_ = true;
}

void WorldRenderer::buildEnv(const VaultLook& look) {
    (void)look;  // the palette and the shaft come through the Frame block, which the caller has bound
    GLuint fbo = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, 128, 128);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glUseProgram(pEnv_);
    glBindVertexArray(vaoEmpty_);
    for (int f = 0; f < 6; ++f) {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f), env_, 0);
        glUniform4f(envFace_, float(f), 128.0f, look_.shaftLevel, float(look_.feature));
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &fbo);
    glBindTexture(GL_TEXTURE_CUBE_MAP, env_);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    glBindVertexArray(0);
}

void WorldRenderer::uploadGrid(const WorldDraw& d) {
    static u16 half[kGridW * kGridH * 4];
    for (int i = 0; i < kGridW * kGridH * 4; ++i) half[i] = toHalf(d.grid[i]);
    glBindTexture(GL_TEXTURE_2D, gridTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kGridW, kGridH, GL_RGBA, GL_HALF_FLOAT, half);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
}

void WorldRenderer::prepare(const WorldDraw& d, const Camera& cam, LineRenderer& lines) {
    if (envDirty_) {
        buildEnv(look_);
        envDirty_ = false;
    }
    uploadGrid(d);
    // Pass 1: the shadow map (Medium and High). High marches the shaft through it (TECH_SPEC 5.6).
    march_ = d.tier >= 2 && d.cellCount > 0;
    if (d.tier >= 1 && d.cellCount > 0) {
        shadow_.bind();
        glClearDepthf(1.0f);
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(2.0f, 4.0f);
        glUseProgram(pShadow_);
        glBindBuffer(GL_ARRAY_BUFFER, vboCellInst_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(CellInst) * WorldDraw::kMaxCells, nullptr, GL_STREAM_DRAW);
        glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(sizeof(CellInst) * size_t(d.cellCount)), d.cells);
        glBindVertexArray(vaoCell_);
        glDrawElementsInstanced(GL_TRIANGLES, cellIndices_, GL_UNSIGNED_SHORT, nullptr, d.cellCount);
        ++drawCalls_;
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    // Pass 2: the hall at a quarter of the resolution, its far lights, then blurred twice.
    if (d.hallDirty) {
        (void)cam;
        hall_[0].bind();
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glUseProgram(pHall_);
        float floorV = 0.25f;
        {
            float sx, sy;
            if (cam.project(V3(0, kFloorY, 0.7f), sx, sy)) floorV = 1.0f - sy / float(cam.h);
        }
        glUniform4f(hallParams_, (cam.eye.x - cam.target.x) * 0.002f, floorV, kWellHalfW, 1.0f);
        glBindVertexArray(vaoEmpty_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        ++drawCalls_;
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        lines.drawGlows(d.hallGlows, false);
        glDisable(GL_BLEND);
        glUseProgram(pBlur_);
        glBindVertexArray(vaoEmpty_);
        glActiveTexture(GL_TEXTURE0);
        for (int pass = 0; pass < 2; ++pass) {
            hall_[1].bind();
            glBindTexture(GL_TEXTURE_2D, hall_[0].color);
            glUniform2f(blurDir_, 1.6f / float(hall_[0].w), 0.0f);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            hall_[0].bind();
            glBindTexture(GL_TEXTURE_2D, hall_[1].color);
            glUniform2f(blurDir_, 0.0f, 1.6f / float(hall_[0].h));
            glDrawArrays(GL_TRIANGLES, 0, 3);
            drawCalls_ += 2;
        }
    }
    glBindVertexArray(0);
}

void WorldRenderer::drawShaft(bool near) {
    glUseProgram(pShaft_);
    glUniform1f(shaftNear_, near ? 1.0f : 0.0f);
    glUniform1f(shaftMarch_, march_ ? 1.0f : 0.0f);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, shadow_.depth);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, noiseTex_);
    glBindVertexArray(vaoEmpty_);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    ++drawCalls_;
}

void WorldRenderer::drawOpaque(const WorldDraw& d, LineRenderer& lines) {
    // The blurred hall behind everything.
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glUseProgram(pBack_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hall_[0].color);
    glBindVertexArray(vaoEmpty_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    ++drawCalls_;
    // The shaft's far half in the haze.
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    drawShaft(false);
    glDisable(GL_BLEND);
    // The wall, the frame, the floor.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glUseProgram(pSolid_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, env_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, gridTex_);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, shadow_.depth);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, noiseTex_);
    glBindVertexArray(vaoSolid_);
    for (int k = 0; k < 3; ++k) {
        glUniform1f(solidMat_, float(k));
        glDrawElements(GL_TRIANGLES, solidRanges_[k][1], GL_UNSIGNED_SHORT, (void*)(size_t(solidRanges_[k][0]) * sizeof(u16)));
        ++drawCalls_;
    }
    glDisable(GL_CULL_FACE);
    // The lattice and the pools on the wall: light, so the glass refracts it.
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);
    lines.drawGlows(d.wallGlows, false);
    lines.drawCapsules(d.wallLines, false);
    glDisable(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(0);
}

void WorldRenderer::drawGlass(const WorldDraw& d, GLuint refrTex) {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    if (d.cellCount > 0) {
        glUseProgram(pCell_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, env_);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, refrTex);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, gridTex_);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, shadow_.depth);
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, noiseTex_);
        glBindBuffer(GL_ARRAY_BUFFER, vboCellInst_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(CellInst) * WorldDraw::kMaxCells, nullptr, GL_STREAM_DRAW);
        glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(sizeof(CellInst) * size_t(d.cellCount)), d.cells);
        glBindVertexArray(vaoCell_);
        glDrawElementsInstanced(GL_TRIANGLES, cellIndices_, GL_UNSIGNED_SHORT, nullptr, d.cellCount);
        ++drawCalls_;
    }
    glDisable(GL_CULL_FACE);
    glUseProgram(pDebris_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, env_);
    glBindVertexArray(vaoDebris_);
    for (int k = 0; k < 8; ++k) {
        if (d.debrisCount[k] <= 0) continue;
        glBindBuffer(GL_ARRAY_BUFFER, vboDebrisInst_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(DebrisInst) * (WorldDraw::kMaxDebris / 8), nullptr, GL_STREAM_DRAW);
        glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(sizeof(DebrisInst) * size_t(d.debrisCount[k])), d.debris[k]);
        glDrawElementsInstanced(GL_TRIANGLES, debrisPer_, GL_UNSIGNED_SHORT, (void*)(size_t(k * debrisPer_) * sizeof(u16)),
                                d.debrisCount[k]);
        ++drawCalls_;
    }
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(0);
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);
}

void WorldRenderer::drawShaftNear() {
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDisable(GL_DEPTH_TEST);
    drawShaft(true);
    glBindVertexArray(0);
}

void shadowMatrix(float out[16]) {
    // An orthographic view from the oculus, tipped forward (TECH_SPEC 5.2 pass 1), over the well's volume.
    const V3 toLight = normalize(V3(0.12f, 1.0f, 0.45f));
    const V3 centre(0, kWellH * 0.5f, 0);
    const M4 view = lookAt(centre + toLight * 30.0f, centre, V3(0, 0, -1));
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (int i = 0; i < 8; ++i) {
        const V3 p((i & 1) ? kWellHalfW + 1.0f : -kWellHalfW - 1.0f, (i & 2) ? kWellH + 2.0f : -1.0f, (i & 4) ? 1.5f : -1.5f);
        const V4 q = mul(view, V4(p, 1.0f));
        const float c[3] = {q.x, q.y, q.z};
        for (int k = 0; k < 3; ++k) lo[k] = minv(lo[k], c[k]), hi[k] = maxv(hi[k], c[k]);
    }
    // To [0, 1] on each axis (z: the nearest point, the largest view z, maps to 0).
    M4 m;
    m.at(0, 0) = 1.0f / (hi[0] - lo[0]);
    m.at(0, 3) = -lo[0] / (hi[0] - lo[0]);
    m.at(1, 1) = 1.0f / (hi[1] - lo[1]);
    m.at(1, 3) = -lo[1] / (hi[1] - lo[1]);
    m.at(2, 2) = -1.0f / (hi[2] - lo[2]);
    m.at(2, 3) = hi[2] / (hi[2] - lo[2]);
    const M4 s = m * view;
    std::memcpy(out, s.m, sizeof s.m);
}

V3 keyLightDir() { return normalize(V3(0.12f, 1.0f, 0.45f)); }

}  // namespace lw
