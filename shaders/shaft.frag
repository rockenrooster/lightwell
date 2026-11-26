// The light in the haze: brightest down the middle, falling off across, thinning toward the floor, streaked by slow noise.
// High (uMarch): 12 steps along the eye ray through the well's depth read the shadow map, so the stack throws shadows
// through the haze and a burst row lets the light through (TECH_SPEC 5.6).
in highp vec2 vLocal;
in highp vec3 vWorld;
uniform highp float uNear;  // 0 the far half, 1 the near half
uniform float uMarch;
uniform sampler2D uNoise;
uniform highp sampler2DShadow uShadow;
layout(location = 0) out vec4 oColor;
void main() {
    float u = float(vLocal.x), t = float(vLocal.y);
    float across = exp(-u * u * 2.6);
    highp float s = uCamPos.w;
    float n = texture(uNoise, vec2(u * 0.35 + 0.5, s * 0.004)).r * 0.6 + texture(uNoise, vec2(u * 0.9 - s * 0.003, t * 0.4 + 0.3)).g * 0.5;
    float lvl = uShaft.z * across * (1.0 - 0.55 * t) * (0.55 + n) * (1.0 + 0.25 * uBeat.w) * (1.0 + 2.0 * uWell.w);
    lvl *= smoothstep(0.0, 0.08, t);
    if (uMarch > 0.5) {
        highp vec3 dir = vWorld - uCamPos.xyz;
        highp float t0 = (0.75 - uCamPos.z) / dir.z, t1 = (-0.85 - uCamPos.z) / dir.z;
        float lit = 0.0;
        for (int i = 0; i < 12; ++i) {
            highp vec4 s = uShadowMat * vec4(uCamPos.xyz + dir * mix(t0, t1, (float(i) + 0.5) / 12.0), 1.0);
            lit += texture(uShadow, s.xyz);
        }
        lvl *= mix(0.2, 1.0, lit / 12.0);
    }
    vec3 c = mix(uAccent.rgb, vec3(1.0), 0.5) * lvl * (uNear > 0.5 ? 0.28 : 0.38);
    oColor = sceneOut(c, 0.0);
}
