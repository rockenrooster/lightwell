// The wall (dark stone lit by the cores through the light grid, darker behind the stack), the frame (dark anodised metal
// reflecting the vault) and the floor (black, lit at the well's foot; the composite adds its mirror). GAME_DESIGN 8.2.
in highp vec3 vWorld;
in vec3 vNrm;
in highp vec4 vShadow;
uniform samplerCube uEnv;
uniform sampler2D uLightGrid;
uniform sampler2DShadow uShadow;
uniform sampler2D uNoise;
uniform float uMat;  // 0 wall, 1 frame, 2 floor
layout(location = 0) out vec4 oColor;
void main() {
    highp vec3 V = normalize(uCamPos.xyz - vWorld);
    vec3 N = normalize(vNrm);
    highp vec2 guv = (vWorld.xy - uGridRect.xy) * uGridRect.zw;
    vec4 g = texture(uLightGrid, guv);
    vec3 c;
    if (uMat < 0.5) {
        vec2 n2 = texture(uNoise, vec2(vWorld.xy) * vec2(0.071, 0.053)).rg;
        float stone = 0.75 + 0.5 * n2.x * n2.y;
        float rise = smoothstep(-1.0, 20.0, float(vWorld.y));
        vec3 base = uBg1.rgb * (0.18 + 0.32 * rise) + uBg0.rgb * 0.25;
        c = base * stone + g.rgb * 0.16 * stone;
        c *= 1.0 - 0.45 * g.a;  // the stack's contact shadow
        c += vec3(0.98, 0.05, 0.11) * 0.03 * uWell.z * smoothstep(12.0, 18.0, float(vWorld.y));  // danger
    } else if (uMat < 1.5) {
        float NdV = clamp(dot(N, vec3(V)), 0.0, 1.0);
        float F = 0.08 + 0.92 * pow(1.0 - NdV, 5.0);
        vec3 e = textureLod(uEnv, reflect(-vec3(V), N), 2.6).rgb;
        vec3 H = normalize(uLight.xyz + vec3(V));
        float spec = pow(max(dot(N, H), 0.0), 48.0) * uLight.w * 0.35;
        c = vec3(0.006, 0.0055, 0.008) + e * e * 4.0 * (0.10 + 0.5 * F) + g.rgb * 0.04 + vec3(spec) + uAccent.rgb * 0.002;
    } else {
        float near = exp(-max(float(-vWorld.z) - 0.5, 0.0) * 0.35);
        c = uBg0.rgb * 0.25 + g.rgb * 0.035 * near;
    }
    oColor = sceneOut(c, 1.0);
}
