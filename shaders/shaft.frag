// The light in the haze: brightest down the middle, falling off across, thinning toward the floor, streaked by slow noise.
in highp vec2 vLocal;
uniform highp float uNear;  // 0 the far half, 1 the near half
uniform sampler2D uNoise;
layout(location = 0) out vec4 oColor;
void main() {
    float u = float(vLocal.x), t = float(vLocal.y);
    float across = exp(-u * u * 2.6);
    highp float s = uCamPos.w;
    float n = texture(uNoise, vec2(u * 0.35 + 0.5, s * 0.004)).r * 0.6 + texture(uNoise, vec2(u * 0.9 - s * 0.003, t * 0.4 + 0.3)).g * 0.5;
    float lvl = uShaft.z * across * (1.0 - 0.55 * t) * (0.55 + n) * (1.0 + 0.25 * uBeat.w) * (1.0 + 2.0 * uWell.w);
    lvl *= smoothstep(0.0, 0.08, t);
    vec3 c = mix(uAccent.rgb, vec3(1.0), 0.5) * lvl * (uNear > 0.5 ? 0.28 : 0.38);
    oColor = sceneOut(c, 0.0);
}
