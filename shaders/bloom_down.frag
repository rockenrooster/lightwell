// One level of the bloom pyramid (RAVEFORM look.md section 3): half the resolution, a dual-filter blur (the centre four
// times and four diagonal taps at half a source texel). Level k's blur stands for look.json's sigma k.
in highp vec2 vUV;
uniform sampler2D uSrc;
uniform highp vec2 uTexel;  // one source texel in uv
uniform float uScale;       // the first level undoes the 8-bit fallback's 1/8
layout(location = 0) out vec4 oColor;
void main() {
    vec3 s = 4.0 * texture(uSrc, vUV).rgb;
    s += texture(uSrc, vUV + vec2(-uTexel.x, -uTexel.y)).rgb;
    s += texture(uSrc, vUV + vec2(uTexel.x, -uTexel.y)).rgb;
    s += texture(uSrc, vUV + vec2(-uTexel.x, uTexel.y)).rgb;
    s += texture(uSrc, vUV + vec2(uTexel.x, uTexel.y)).rgb;
    oColor = vec4(s * (0.125 * uScale), 1.0);
}
