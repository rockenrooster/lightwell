// Composite (RAVEFORM look.md section 7, GAME_DESIGN 8.6): scene + bloom, the black mirror floor (a screen-space
// reflection of what stands over the floor line), chromatic aberration, vignette, exposure, the hue-preserving tone map with
// white bleed, the grade, grain, sRGB encode. Alpha carries luma for FXAA.
in highp vec2 vUV;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform vec4 uTone;     // exposure, 1 / white point^2, bleed amount, bleed start
uniform vec4 uTone2;    // 1 / (bleed end - bleed start), bloom strength, grain (code values), 1 / hdr out scale
uniform vec4 uVig;      // amount, inner, outer, aberration (px)
uniform vec4 uGrade;    // saturation, vibrance, contrast, on
uniform highp vec4 uFloor;  // the floor line's uv y (bottom-up), reflection level, ripple time, fade length (uv)
uniform highp vec4 uFrame;  // 1/w, 1/h, frame index, the floor's swell
// Shock waves (a SLAM, a burst, the Drop): rings that bend the image, centre (px, bottom-up), radius px, strength px.
uniform highp vec4 uShock0;
uniform highp vec4 uShock1;
uniform highp vec4 uShock2;
uniform highp vec4 uShock3;
layout(location = 0) out vec4 oColor;

highp vec2 shockAt(highp vec2 p, highp vec4 s) {
    if (s.w == 0.0) return vec2(0.0);
    highp vec2 d = p - s.xy;
    highp float r = length(d);
    highp float x = (r - s.z) / (12.0 + 0.22 * s.z);
    return d / max(r, 1.0) * (s.w * x * exp(-x * x * 2.0));
}

float encode1(float x) {
    x = clamp(x, 0.0, 1.0);
    return x <= 0.0031308 ? 12.92 * x : 1.055 * pow(x, 1.0 / 2.4) - 0.055;
}

vec3 sceneAt(highp vec2 uv) { return texture(uScene, uv).rgb * uTone2.w; }

void main() {
    highp vec2 uv = vUV;
    // The shock waves push the image out at their fronts, splitting its colours there.
    highp vec2 px = uv / uFrame.xy;
    highp vec2 sh = (shockAt(px, uShock0) + shockAt(px, uShock1) + shockAt(px, uShock2) + shockAt(px, uShock3)) * uFrame.xy;
    uv -= sh;
    vec3 c;
    if (uVig.w > 0.0 || uShock0.w != 0.0) {
        highp vec2 fromC = uv - 0.5;
        highp vec2 split = fromC * dot(fromC, fromC) * 4.0 * uVig.w * uFrame.xy + sh * 0.35;
        c = vec3(sceneAt(uv + split).r, sceneAt(uv).g, sceneAt(uv - split).b);
    } else {
        c = sceneAt(uv);
    }
    c *= 1.0 + min(float(length(sh / uFrame.xy)) * 0.004, 0.15);
    vec3 bloom = texture(uBloom, uv).rgb;
    c += uTone2.y * bloom;

    // The floor: below its line the image of the well above it, rippled, blurring and fading with distance.
    highp float d = uFloor.x - uv.y;
    if (d > 0.0 && uFloor.y > 0.0) {
        float f = clamp(float(d / uFloor.w), 0.0, 1.0);
        highp vec2 m = vec2(uv.x + 0.0025 * uFrame.w * sin(float(d) * 260.0 / uFrame.w - uFloor.z * 1.7) * (0.3 + f), uFloor.x + d);
        vec3 sharp = sceneAt(m);
        vec3 soft = texture(uBloom, m).rgb;
        vec3 refl = mix(sharp, soft * 1.4, smoothstep(0.0, 0.55, f)) + uTone2.y * soft;
        c += refl * uFloor.y * (1.0 - f) * (1.0 - f);
    }

    if (uVig.x > 0.0) {
        vec2 q = vec2(uv - 0.5);
        float r = sqrt(2.0 * dot(q, q));
        c *= 1.0 - uVig.x * smoothstep(uVig.y, uVig.z, r);
    }

    c = max(c * uTone.x, vec3(0.0));
    float m = max(c.r, max(c.g, c.b));
    float tm = min(m * (1.0 + m * uTone.y) / (1.0 + m), 1.0);
    vec3 base = c * (tm / max(m, 1e-6));
    float b = clamp((m - uTone.w) * uTone2.x, 0.0, 1.0);
    vec3 o = mix(base, vec3(tm), b * b * (3.0 - 2.0 * b) * uTone.z);

    if (uGrade.w > 0.5) {
        const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
        float Y = dot(o, luma);
        float mx = max(o.r, max(o.g, o.b)), mn = min(o.r, min(o.g, o.b));
        float sat = mx > 1e-4 ? (mx - mn) / mx : 0.0;
        vec3 g = max(vec3(Y) + (o - vec3(Y)) * (uGrade.x + uGrade.y * (1.0 - sat)), vec3(0.0));
        float Yg = dot(g, luma);
        float p = sqrt(max(Yg, 0.0));
        float q = clamp(p + uGrade.z * p * (1.0 - p) * (2.0 * p - 1.0), 0.0, 1.0);
        g *= Yg > 1e-5 ? (q * q) / Yg : 1.0;
        float gm = max(g.r, max(g.g, g.b));
        o = gm > 1.0 ? g / gm : g;
    }

    vec3 e = vec3(encode1(o.r), encode1(o.g), encode1(o.b));
    highp vec2 f = gl_FragCoord.xy + 5.588238 * mod(uFrame.z, 64.0);
    highp float ign = fract(52.9829189 * fract(dot(f, vec2(0.06711056, 0.00583715))));
    e = clamp(e + (float(ign) - 0.5) * uTone2.z / 255.0, 0.0, 1.0);
    oColor = vec4(e, dot(e, vec3(0.299, 0.587, 0.114)));
}
