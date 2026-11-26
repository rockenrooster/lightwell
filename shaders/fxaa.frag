// FXAA (Lottes's console variant): luma in alpha from the composite; edges blurred along their direction (TECH_SPEC 5.2).
in highp vec2 vUV;
uniform sampler2D uSrc;
uniform highp vec2 uRcp;  // 1 / target size
layout(location = 0) out vec4 oColor;
void main() {
    highp vec2 uv = vUV;
    vec4 m = texture(uSrc, uv);
    float nw = texture(uSrc, uv + vec2(-0.5, -0.5) * uRcp).a;
    float ne = texture(uSrc, uv + vec2(0.5, -0.5) * uRcp).a + 1.0 / 384.0;
    float sw = texture(uSrc, uv + vec2(-0.5, 0.5) * uRcp).a;
    float se = texture(uSrc, uv + vec2(0.5, 0.5) * uRcp).a;
    float lumaMax = max(max(nw, sw), max(ne, se));
    float lumaMin = min(min(nw, sw), min(ne, se));
    float lumaMaxM = max(lumaMax, m.a), lumaMinM = min(lumaMin, m.a);
    if (lumaMaxM - lumaMinM < max(0.05, lumaMax * 0.125)) {
        oColor = vec4(m.rgb, 1.0);
        return;
    }
    vec2 dir = vec2((sw - ne) + (se - nw), (sw - ne) - (se - nw));
    vec2 dir1 = normalize(dir + 1e-6);
    vec3 n1 = texture(uSrc, uv - dir1 * uRcp * 0.5).rgb;
    vec3 p1 = texture(uSrc, uv + dir1 * uRcp * 0.5).rgb;
    float dmin = min(abs(dir1.x), abs(dir1.y)) * 8.0;
    vec2 dir2 = clamp(dir1 / max(dmin, 1e-4), -2.0, 2.0);
    vec3 n2 = texture(uSrc, uv - dir2 * uRcp * 2.0).rgb;
    vec3 p2 = texture(uSrc, uv + dir2 * uRcp * 2.0).rgb;
    vec3 a = n1 + p1;
    vec3 b = (n2 + p2) * 0.25 + a * 0.25;
    float lb = dot(b, vec3(0.299, 0.587, 0.114));
    oColor = vec4((lb < lumaMin || lb > lumaMax) ? a * 0.5 : b, 1.0);
}
