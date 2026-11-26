// The hall behind the well (GAME_DESIGN 8.2), drawn at a quarter of the resolution and blurred: the far wall glowing bg1
// into bg0, two rows of pillars dark against it, the ceiling and floor falling to black, and the Track's feature (GAME_DESIGN
// 7): 2 strip lights, 3 curtains of light, 5 the wide bright hall, 6 a sun disc low behind, 9 long shafts. Never seen sharp.
// The far lights are soft discs added after this (the hall's glow list).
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
    int feature = int(uMisc.w + 0.5);
    highp float t = uTime.x;
    vec3 c = uBg0.rgb * 0.45 + uBg1.rgb * glow * 1.35 + uAccent.rgb * 0.008 * glow;
    if (feature == 5) c += uBg1.rgb * 2.5 * exp(-x * x * 0.8) + vec3(0.02);  // NOON: a pale, open hall
    if (feature == 6) {  // AFTERIMAGE: a sun disc low behind the well, banded
        highp vec2 p = vec2(x, (y - horizon - 0.08) * 1.0);
        float r = length(p);
        float disc = 1.0 - smoothstep(0.30, 0.32, r);
        float bands = step(0.0, sin((y - horizon) * 90.0)) * smoothstep(0.0, -0.25, y - horizon - 0.08) + step(0.0, y - horizon - 0.02);
        c += mix(uAccent.rgb, vec3(1.0, 0.45, 0.35), 0.5) * disc * clamp(bands, 0.0, 1.0) * 0.55 + uAccent.rgb * exp(-r * r * 6.0) * 0.08;
    }
    if (feature == 3) {  // BOREALIS: curtains of light drifting high behind
        float wave = sin(x * 5.0 + t * 0.35) * 0.06 + sin(x * 11.0 - t * 0.21) * 0.025;
        float band = exp(-pow((y - 0.72 - wave) / 0.07, 2.0));
        float folds = 0.6 + 0.4 * sin(x * 37.0 + t * 0.6 + sin(x * 9.0) * 2.0);
        c += mix(uAccent.rgb, uGridHot.rgb, 0.5 + 0.5 * sin(x * 3.0 + t * 0.1)) * band * folds * 0.35;
    }
    if (feature == 2) {  // HALOGEN: strip lights down the hall
        for (int s = 0; s < 4; ++s) {
            float sx = (float(s) - 1.5) * 0.55 * aspect;
            float strip = exp(-pow((x - sx) / 0.012, 2.0)) * smoothstep(horizon - 0.1, horizon + 0.05, y) * smoothstep(1.0, 0.8, y);
            c += vec3(1.0, 0.85, 0.6) * strip * 0.6;
        }
    }
    if (feature == 9) {  // LIGHTS OUT: long shafts slanting down through the hall
        for (int s = 0; s < 3; ++s) {
            float fs = float(s);
            float slant = x - (y - 1.0) * (0.35 + 0.1 * fs) - (fs - 1.0) * 0.45 * aspect;
            c += mix(uAccent.rgb, vec3(1.0), 0.5) * exp(-slant * slant / 0.004) * 0.18 * smoothstep(horizon - 0.1, 1.0, y);
        }
    }
    // Pillars, two depths, receding: dark bands with a lit edge toward the well.
    for (int k = 0; k < 2; ++k) {
        float fk = float(k);
        float px = 0.62 + 0.34 * fk + uHall.x * (1.0 - 0.5 * fk);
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
    oColor = sceneOut(c * uHall.w * uMisc.y, 1.0);
}
