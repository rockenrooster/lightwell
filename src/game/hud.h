#pragma once
// Screen layout in dp inside the safe area, rectangles, the UI's colours (GAME_DESIGN 8.5, 10), and the HUD.

#include <cmath>

#include "core/mathx.h"
#include "game/input.h"
#include "gfx/text.h"

namespace lw {

struct Layout {
    int w = 1, h = 1;
    float dp = 1;
    SafeArea safe;
    float px(float dpv) const { return dpv * dp; }
    float top() const { return safe.top; }
    float bottom() const { return float(h) - safe.bottom; }
};

struct Rect {
    float x, y, w, h;  // pixels, top-left
    bool contains(float px, float py) const { return px >= x && px <= x + w && py >= y && py <= y + h; }
    float cx() const { return x + w * 0.5f; }
    float cy() const { return y + h * 0.5f; }
};

// The UI's glass: a near-black violet panel, white text, the accent of Track 1 for primary controls (the stroke-font HUD
// takes the Track's own accent).
constexpr u32 kInk = 0x0C0818;
constexpr u32 kWhite = 0xFFFFFF;
constexpr u32 kAccent = 0xE89DF9;   // ultraviolet's accent
constexpr u32 kAccentDeep = 0x5A1E78;
constexpr u32 kGoldHex = 0xFDCA38;  // RAVEFORM's gold: the update pill, the DROP when armed
constexpr u32 kDangerHex = 0xFD3F5C;
constexpr u32 kMuted = 0xA49CC8;

inline V3 hexColor(u32 rgb) {
    return {float((rgb >> 16) & 0xFF) / 255.0f, float((rgb >> 8) & 0xFF) / 255.0f, float(rgb & 0xFF) / 255.0f};
}
inline float relLuminance(V3 c) {
    auto lin = [](float v) { return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
    return 0.2126f * lin(c.x) + 0.7152f * lin(c.y) + 0.0722f * lin(c.z);
}
inline float contrast(V3 a, V3 b) {
    const float la = relLuminance(a), lb = relLuminance(b);
    return (maxv(la, lb) + 0.05f) / (minv(la, lb) + 0.05f);
}

// The pause ring's touch rectangle (48 dp), top right inside the safe area.
inline Rect hudPauseRect(const Layout& L) {
    const float s = L.px(48);
    return {float(L.w) - L.safe.right - L.px(8) - s, L.top() + L.px(6), s, s};
}

void formatThousands(long long v, char* buf, int n);

}  // namespace lw
