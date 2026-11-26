#include "gfx/vfont.h"

#include <cstring>

#include "core/log.h"
#include "game/design_data.h"

namespace lw {

bool VectorFont::init() {
    segCount_ = 0;
    for (Glyph& g : glyphs_) g = Glyph{};
    const char* p = design::kVectorFont;
    while (*p) {
        const char* line = p;
        const char* end = std::strchr(p, '\n');
        if (!end) end = p + std::strlen(p);
        p = *end ? end + 1 : end;
        size_t len = size_t(end - line);
        if (len && line[len - 1] == '\r') --len;
        if (len < 2 || (line[0] == '/' && line[1] == '/') || line[1] != ' ') continue;
        const unsigned char ch = static_cast<unsigned char>(line[0]);
        if (ch >= 128) continue;
        Glyph& g = glyphs_[ch];
        g.first = u16(segCount_);
        g.defined = true;
        int px = 0, py = 0, points = 0;
        for (size_t i = 2; i <= len;) {
            const char c = i < len ? line[i] : '|';
            if (c == ' ') {
                ++i;
            } else if (c == '|') {
                if (points == 1 && segCount_ < 1024) segs_[segCount_++] = {i8(px), i8(py), i8(px), i8(py)};
                points = 0;
                ++i;
            } else if (c >= '0' && c <= '9' && i + 1 < len && line[i + 1] >= '0' && line[i + 1] <= '9') {
                const int x = c - '0', y = line[i + 1] - '0';
                if (points > 0 && segCount_ < 1024) segs_[segCount_++] = {i8(px), i8(py), i8(x), i8(y)};
                px = x;
                py = y;
                ++points;
                i += 2;
            } else {
                LW_ERR("vector font: unexpected '%c'", c);
                return false;
            }
        }
        g.count = u16(segCount_ - g.first);
    }
    glyphs_[' '].defined = true;
    LW_LOG("vector font: %d segments", segCount_);
    return segCount_ > 0;
}

const VectorFont::Glyph* VectorFont::lookup(char c) const {
    unsigned char u = static_cast<unsigned char>(c);
    if (u >= 'a' && u <= 'z') u = u - 32;
    if (u < 128 && glyphs_[u].defined) return &glyphs_[u];
    return glyphs_['?'].defined ? &glyphs_['?'] : nullptr;
}

float VectorFont::width(const char* text, float cap) {
    const int n = int(std::strlen(text));
    return n > 0 ? (float(n) * 6.0f - 2.0f) * cap / 6.0f : 0.0f;
}

float VectorFont::draw(CapsuleList& out, float x, float y, const TextStyle& s, const char* text, TextAlign align) const {
    const float unit = s.cap / 6.0f;
    const float w = width(text, s.cap);
    if (align == TextAlign::Center) x -= w * 0.5f;
    else if (align == TextAlign::Right) x -= w;
    const float hw = maxv(0.6f, s.weight * 0.5f * unit);
    for (const char* c = text; *c; ++c, x += 6.0f * unit) {
        const Glyph* g = lookup(*c);
        if (!g) continue;
        for (int k = 0; k < g->count; ++k) {
            const Seg& sg = segs_[g->first + k];
            const V3 c0 = lerp(s.bottom, s.top, float(sg.y0) / 6.0f);
            const V3 c1 = lerp(s.bottom, s.top, float(sg.y1) / 6.0f);
            out.line({x + float(sg.x0) * unit, y - float(sg.y0) * unit}, {x + float(sg.x1) * unit, y - float(sg.y1) * unit}, hw, c0, c1, 0,
                     s.skirt);
        }
    }
    return w;
}

}  // namespace lw
