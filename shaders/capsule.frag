// Capsule coverage (RAVEFORM look.md section 9): clamp(half width + 0.5 - distance, 0, 1); a flat end has no cap and
// multiplies by clamp(distance past the cut + 0.5, 0, 1), so two flat ends that meet add up to one line. A skirt adds a soft
// Gaussian glow outside the edge (the HUD's halo). Premultiplied output, added by the caller.
flat in vec3 vC0;
flat in vec3 vC1;
in highp vec2 vLocal;
flat in highp vec4 vShape;
uniform float uEncode;  // 1: display-linear colours over an encoded image (the HUD)
layout(location = 0) out vec4 oColor;
float encode1(float x) {
    x = max(x, 0.0);
    return x <= 0.0031308 ? 12.92 * x : 1.055 * pow(x, 1.0 / 2.4) - 0.055;
}
void main() {
    highp float len = vShape.x;
    highp float r = vShape.y;
    float ends = vShape.z;
    bool flatStart = mod(floor(ends + 0.001), 2.0) > 0.5;
    bool flatEnd = mod(floor(ends / 2.0 + 0.001), 2.0) > 0.5;
    highp float along = vLocal.x;
    highp float beyond = 0.0;
    float cut = 1.0;
    if (flatStart) cut *= clamp(along + 0.5, 0.0, 1.0);
    else beyond = max(beyond, -along);
    if (flatEnd) cut *= clamp(len - along + 0.5, 0.0, 1.0);
    else beyond = max(beyond, along - len);
    highp float dist = length(vec2(beyond, vLocal.y));
    float cover = clamp(r + 0.5 - float(dist), 0.0, 1.0) * cut;
    if (vShape.w > 0.0) {
        float o = max(float(dist - r), 0.0) / vShape.w;
        cover = max(cover, 0.45 * exp(-2.0 * o * o) * cut);
    }
    float t = len > 1e-4 ? clamp(float(along / len), 0.0, 1.0) : 0.0;
    vec3 c = mix(vC0, vC1, t);
    if (uEncode > 0.5) {
        c = vec3(encode1(c.r), encode1(c.g), encode1(c.b));
        oColor = vec4(c * cover, cover);
    } else {
        oColor = sceneOut(c * cover, cover);
    }
}
