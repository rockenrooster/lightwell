// A chunk: the environment's reflection, its broken faces still burning in its colour, fading out.
in highp vec3 vWorld;
in vec3 vNrm;
flat in vec4 vCol;
uniform samplerCube uEnv;
layout(location = 0) out vec4 oColor;
void main() {
    highp vec3 V = normalize(uCamPos.xyz - vWorld);
    vec3 N = normalize(vNrm);
    float NdV = abs(dot(N, vec3(V)));
    float F = 0.04 + 0.96 * pow(1.0 - NdV, 5.0);
    vec3 e = textureLod(uEnv, reflect(-vec3(V), N), 1.0).rgb;
    vec3 refl = e * e * 4.0;
    vec3 hot = mix(vCol.rgb, vec3(1.0), 0.35) * vCol.a * (0.6 + 0.8 * NdV);
    vec3 H = normalize(uLight.xyz + vec3(V));
    float spec = pow(max(dot(N, H), 0.0), 90.0) * uLight.w;
    oColor = sceneOut(refl * F * 1.4 + hot + vCol.rgb * 0.08 + vec3(spec), 1.0);
}
