#include "gfx/lines.h"

#include <cstddef>

#include "gfx/shader.h"

namespace lw {

bool LineRenderer::init() {
    progCap_ = buildProgram("capsule.vert", "capsule.frag");
    progGlow_ = buildProgram("glow.vert", "glow.frag");
    if (!progCap_ || !progGlow_) return false;
    encCap_ = glGetUniformLocation(progCap_, "uEncode");
    encGlow_ = glGetUniformLocation(progGlow_, "uEncode");

    glGenVertexArrays(1, &vaoCap_);
    glGenBuffers(1, &vboCap_);
    glBindVertexArray(vaoCap_);
    glBindBuffer(GL_ARRAY_BUFFER, vboCap_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(CapsuleInst) * CapsuleList::kMax, nullptr, GL_STREAM_DRAW);
    for (int i = 0; i < 3; ++i) {
        glEnableVertexAttribArray(GLuint(i));
        glVertexAttribPointer(GLuint(i), 4, GL_FLOAT, GL_FALSE, sizeof(CapsuleInst), (void*)(size_t(i) * 16));
        glVertexAttribDivisor(GLuint(i), 1);
    }

    glGenVertexArrays(1, &vaoGlow_);
    glGenBuffers(1, &vboGlow_);
    glBindVertexArray(vaoGlow_);
    glBindBuffer(GL_ARRAY_BUFFER, vboGlow_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(GlowInst) * GlowList::kMax, nullptr, GL_STREAM_DRAW);
    for (int i = 0; i < 2; ++i) {
        glEnableVertexAttribArray(GLuint(i));
        glVertexAttribPointer(GLuint(i), 4, GL_FLOAT, GL_FALSE, sizeof(GlowInst), (void*)(size_t(i) * 16));
        glVertexAttribDivisor(GLuint(i), 1);
    }
    glBindVertexArray(0);
    return true;
}

void LineRenderer::destroy() {
    if (progCap_) glDeleteProgram(progCap_);
    if (progGlow_) glDeleteProgram(progGlow_);
    if (vboCap_) glDeleteBuffers(1, &vboCap_);
    if (vboGlow_) glDeleteBuffers(1, &vboGlow_);
    if (vaoCap_) glDeleteVertexArrays(1, &vaoCap_);
    if (vaoGlow_) glDeleteVertexArrays(1, &vaoGlow_);
    progCap_ = progGlow_ = vboCap_ = vboGlow_ = vaoCap_ = vaoGlow_ = 0;
}

void LineRenderer::drawCapsules(const CapsuleList& list, bool encode) {
    if (list.n == 0) return;
    glBindBuffer(GL_ARRAY_BUFFER, vboCap_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(CapsuleInst) * CapsuleList::kMax, nullptr, GL_STREAM_DRAW);  // orphan
    glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(sizeof(CapsuleInst) * size_t(list.n)), list.v);
    glUseProgram(progCap_);
    glUniform1f(encCap_, encode ? 1.0f : 0.0f);
    glBindVertexArray(vaoCap_);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, list.n);
    glBindVertexArray(0);
    ++drawCalls_;
}

void LineRenderer::drawGlows(const GlowList& list, bool encode) {
    if (list.n == 0) return;
    glBindBuffer(GL_ARRAY_BUFFER, vboGlow_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(GlowInst) * GlowList::kMax, nullptr, GL_STREAM_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(sizeof(GlowInst) * size_t(list.n)), list.v);
    glUseProgram(progGlow_);
    glUniform1f(encGlow_, encode ? 1.0f : 0.0f);
    glBindVertexArray(vaoGlow_);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, list.n);
    glBindVertexArray(0);
    ++drawCalls_;
}

}  // namespace lw
