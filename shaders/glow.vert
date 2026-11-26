// RAVEFORM's soft light (its look.md section 3): a Gaussian disc, sigma = radius / 2.45, cut off at 1.25 radii.
layout(location = 0) in vec4 aGlow;   // centre x, y (px), radius px
layout(location = 1) in vec4 aColor;  // linear HDR colour
flat out vec3 vColor;
out highp vec2 vPos;
flat out highp vec3 vGlow;            // centre, 1 / (2 sigma^2)
void main() {
    vec2 c = aGlow.xy;
    float r = max(aGlow.z, 0.5);
    float sigma = r / 2.45;
    vec2 corner = vec2((gl_VertexID & 1) != 0 ? 1.0 : -1.0, (gl_VertexID & 2) != 0 ? 1.0 : -1.0);
    vec2 pos = c + corner * (r * 1.25 + 1.0);
    vPos = pos;
    vGlow = vec3(c, 1.0 / max(2.0 * sigma * sigma, 1e-6));
    vColor = aColor.rgb;
    gl_Position = vec4(pos.x * uScreen.z * 2.0 - 1.0, 1.0 - pos.y * uScreen.w * 2.0, 0.0, 1.0);
}
