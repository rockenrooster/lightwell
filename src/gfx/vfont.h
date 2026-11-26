#pragma once
// RAVEFORM's stroke font "RF Cut" (design/vector_font.txt through src/game/design_data.h), drawn as capsules (TECH_SPEC 1.3).
// Grid x 0..4, y 0..6 (cap height 6 units, y up from the baseline), advance 6 units.

#include "gfx/lines.h"

namespace lw {

struct TextStyle {
    float cap = 24.0f;      // pixels for the cap height
    V3 top{1, 1, 1};        // colour at the cap height (linear; times the intensity)
    V3 bottom{1, 1, 1};     // colour at the baseline
    float weight = 0.55f;   // stroke thickness in font units
    float skirt = 0.0f;     // soft halo in pixels
};

enum class TextAlign { Left, Center, Right };

class VectorFont {
public:
    bool init();
    // `y` is the baseline; returns the width drawn.
    float draw(CapsuleList& out, float x, float y, const TextStyle& s, const char* text, TextAlign align = TextAlign::Left) const;
    static float width(const char* text, float cap);
    int segments() const { return segCount_; }

private:
    struct Seg {
        i8 x0, y0, x1, y1;
    };
    struct Glyph {
        u16 first = 0, count = 0;
        bool defined = false;
    };
    const Glyph* lookup(char c) const;
    Glyph glyphs_[128];
    Seg segs_[1024];
    int segCount_ = 0;
};

}  // namespace lw
