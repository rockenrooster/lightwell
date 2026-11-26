// The Gaussian, faded out over the last fifth of its cut-off so no square edge shows however bright it is.
flat in vec3 vColor;
in highp vec2 vPos;
flat in highp vec3 vGlow;
uniform float uEncode;
layout(location = 0) out vec4 oColor;
void main() {
    highp vec2 d = vPos - vGlow.xy;
    highp float r2 = dot(d, d) * vGlow.z;
    float lim = 1.25 * 2.45;
    float rs = sqrt(2.0 * float(r2));
    float g = exp(-float(r2)) * (1.0 - smoothstep(0.8 * lim, lim, rs));
    if (uEncode > 0.5) oColor = vec4(sqrt(max(vColor, vec3(0.0))) * g, g);
    else oColor = sceneOut(vColor * g, g);
}
