// The hall behind the well (GAME_DESIGN 8.2), drawn at a quarter of the resolution and blurred: the far wall glowing bg1
// into bg0, two rows of pillars dark against it, the ceiling and floor falling to black. Never seen sharp. The far lights are
// soft discs added after this (the hall's glow list).
in highp vec2 vUV;
uniform vec4 uHall;  // x sway (uv), y the floor line (uv, bottom-up), z the well's half width (uv), w the hall's level
layout(location = 0) out vec4 oColor;
void main() {
    highp vec2 uv = vUV;
    float aspect = uScreen.x * uScreen.w;
    float x = float(uv.x - 0.5) * aspect;
    float y = float(uv.y);
    float horizon = uHall.y + 0.07;
    float dy = (y - horizon) / 0.55;
    float glow = exp(-x * x * 1.6) * exp(-dy * dy * 1.4);
    vec3 c = uBg0.rgb * 0.45 + uBg1.rgb * glow * 1.35 + uAccent.rgb * 0.008 * glow;
    // Pillars, two depths, receding: dark bands with a lit edge toward the well.
    for (int k = 0; k < 2; ++k) {
        float fk = float(k);
        float px = (0.62 + 0.34 * fk) * (1.0 + 0.0) + uHall.x * (1.0 - 0.5 * fk);
        float wpx = 0.10 - 0.035 * fk;
        for (int s = 0; s < 2; ++s) {
            float side = s == 0 ? -1.0 : 1.0;
            float d = abs(x - side * px * aspect * 0.9) / wpx;
            float band = 1.0 - smoothstep(0.7, 1.0, d);
            c *= 1.0 - 0.8 * band;
            float edge = exp(-pow((x - side * (px * aspect * 0.9 - wpx * 0.85)) / (wpx * 0.25), 2.0));
            c += uBg1.rgb * 0.7 * edge * band * (1.0 - fk * 0.4);
        }
    }
    // The ceiling's dark and the floor's: the hall is seen by what the well lights.
    c *= smoothstep(1.08, 0.55, y) * 0.85 + 0.15;
    c *= mix(0.35, 1.0, smoothstep(uHall.y - 0.05, uHall.y + 0.04, y));
    oColor = sceneOut(c * uHall.w, 1.0);
}
