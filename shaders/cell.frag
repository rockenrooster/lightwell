// The glass (TECH_SPEC 5.3, GAME_DESIGN 8.3): reflection of the vault's environment cube with Fresnel, the opaque scene
// behind bent through the bevels and tinted by the glass, the burning core seen through the glass with parallax (an analytic
// ray-box test in the cell's own space), its halo, light from the neighbours (the light grid), the key light's highlight
// under the shadow map, occlusion by taken neighbours, the lit row's white veins, the rim flash of a lock.
in highp vec3 vWorld;
in highp vec3 vLocal;
in vec3 vNrm;
flat in vec4 vCol;
flat in vec4 vGrad;
flat in vec4 vMisc;
flat in vec4 vXf;  // the turn's cos and sin, white heat
in highp vec4 vShadow;
uniform samplerCube uEnv;
uniform sampler2D uRefr;
uniform sampler2D uLightGrid;
uniform sampler2DShadow uShadow;
uniform sampler2D uNoise;
layout(location = 0) out vec4 oColor;

vec3 envAt(vec3 dir, float lod) {
    vec3 e = textureLod(uEnv, dir, lod).rgb;
    return e * e * 4.0;
}

float shadowAt(highp vec4 s) {
    if (uHdr.z < 0.5) return 1.0;
    highp vec3 sc = s.xyz / s.w;
    if (sc.x <= 0.0 || sc.x >= 1.0 || sc.y <= 0.0 || sc.y >= 1.0) return 1.0;
    float v = texture(uShadow, sc);
    if (uHdr.z > 1.5) {
        highp float o = 1.0 / 1024.0;
        v += texture(uShadow, sc + vec3(o, 0.0, 0.0)) + texture(uShadow, sc - vec3(o, 0.0, 0.0)) +
             texture(uShadow, sc + vec3(0.0, o, 0.0)) + texture(uShadow, sc - vec3(0.0, o, 0.0));
        v *= 0.2;
    }
    return v;
}

void main() {
    highp vec3 V = normalize(uCamPos.xyz - vWorld);
    vec3 N = normalize(vNrm);
    float NdV = clamp(dot(N, vec3(V)), 0.0, 1.0);
    float fres = pow(1.0 - NdV, 5.0);
    float along = vGrad.w < 0.5 ? float(vLocal.x) : float(vLocal.y);
    vec3 col = max(vCol.rgb + vGrad.rgb * along, vec3(0.0));
    float core = vCol.a;
    float lit = vMisc.w;
    int fused = int(vMisc.x + 0.5);
    int nb = int(vMisc.y + 0.5);

    // The environment's reflection and the key light.
    vec3 R = reflect(-vec3(V), N);
    vec3 refl = envAt(R, uGlass.x * 7.0);
    float sh = shadowAt(vShadow);
    vec3 H = normalize(uLight.xyz + vec3(V));
    float spec = pow(max(dot(N, H), 0.0), 160.0) * uLight.w * sh;

    // What stands behind, bent: the bevels throw it about, the thick middle magnifies it a little.
    highp vec2 suv = gl_FragCoord.xy * uScreen.zw;
    highp vec2 offPx = (N.xy * 26.0 - vec2(vLocal.xy) * 16.0) * uHdr.y;
    highp vec2 off = offPx * uScreen.zw;
    vec3 behind;
    if (uGlass.w > 0.0 && uHdr.z > 1.5) {
        behind = vec3(texture(uRefr, suv + off * (1.0 - uGlass.w)).r, texture(uRefr, suv + off).g,
                      texture(uRefr, suv + off * (1.0 + uGlass.w)).b);
    } else {
        behind = texture(uRefr, suv + off).rgb;
    }
    if (uGlass2.w > 0.0) {  // frost: a few jittered taps
        vec2 j = (texture(uNoise, gl_FragCoord.xy / 64.0).rg - 0.5) * 18.0 * uGlass2.w * uHdr.y * uScreen.zw;
        behind = 0.5 * behind + 0.25 * texture(uRefr, suv + off + j).rgb + 0.25 * texture(uRefr, suv + off - j).rgb;
    }
    behind /= uHdr.x;
    vec3 trans = behind * mix(vec3(0.75), col * 0.9 + 0.05, uGlass.y);

    // The core, seen through the glass: the refracted ray through the core's box (stretched to the fused sides, so a piece's
    // core is one bar), its thickness the light; a halo by how near the ray passes.
    highp vec3 rd = refract(-V, N, 0.6667);
    if (dot(rd, rd) < 1e-4) rd = -V;
    rd.xy = vec2(vXf.x * rd.x + vXf.y * rd.y, vXf.x * rd.y - vXf.y * rd.x);  // into the cell's own (turned) space
    highp vec3 ro = vLocal;
    float cs = uGlass2.z;
    highp vec3 cmin = vec3((fused & 2) != 0 ? -0.5 : -cs, (fused & 8) != 0 ? -0.5 : -cs, -cs);
    highp vec3 cmax = vec3((fused & 1) != 0 ? 0.5 : cs, (fused & 4) != 0 ? 0.5 : cs, cs);
    highp vec3 inv = 1.0 / (rd + sign(rd) * 1e-5 + vec3(1e-6));
    highp vec3 t0 = (cmin - ro) * inv, t1 = (cmax - ro) * inv;
    highp vec3 tmin = min(t0, t1), tmax = max(t0, t1);
    highp float tn = max(max(tmin.x, tmin.y), tmin.z);
    highp float tf = min(min(tmax.x, tmax.y), tmax.z);
    float thick = float(max(tf - max(tn, 0.0), 0.0));
    float a = 1.0 - exp(-thick * 10.0);
    highp vec3 cc = (cmin + cmax) * 0.5, ch = (cmax - cmin) * 0.5;
    highp float tc = clamp(dot(cc - ro, rd), 0.0, 1.6);
    highp vec3 q = abs(ro + rd * tc - cc) - ch;
    float d = float(length(max(q, 0.0)));
    float halo = exp(-d * d * 90.0);
    float whiteCore = smoothstep(cs * 1.4, cs * 2.0, thick);
    float heat = vXf.z;
    vec3 hot = mix(col, vec3(1.0), clamp(whiteCore * 0.4 + lit * 0.6 + heat, 0.0, 1.0));
    vec3 emit = (hot * a + col * halo * (0.35 + 0.8 * heat)) * core * uGlass2.y;

    // The lit row: white veins through the glass, rising to the burst.
    if (lit > 0.0) {
        float nz = texture(uNoise, vec2(vLocal.xy) * 0.6 + vec2(vWorld.xy) * 0.11 + vec2(uTime.x * 0.21, -uTime.x * 0.13)).r;
        float vein = smoothstep(0.62 - 0.25 * lit, 0.66 - 0.2 * lit, nz) * lit;
        emit += vec3(vein * (3.0 + 5.0 * lit));
    }

    // Light inside the body: its own scatter and its neighbours' (the light grid).
    highp vec2 guv = (vWorld.xy - uGridRect.xy) * uGridRect.zw;
    vec4 g = texture(uLightGrid, guv);
    vec3 body = col * core * 0.03 + g.rgb * 0.05;

    // A taken neighbour darkens the bevel beside it (no screen-space pass).
    float occ = 1.0;
    if ((nb & 1) != 0 && (fused & 1) == 0) occ -= 0.35 * smoothstep(0.30, 0.5, float(vLocal.x));
    if ((nb & 2) != 0 && (fused & 2) == 0) occ -= 0.35 * smoothstep(0.30, 0.5, -float(vLocal.x));
    if ((nb & 4) != 0 && (fused & 4) == 0) occ -= 0.35 * smoothstep(0.30, 0.5, float(vLocal.y));
    if ((nb & 8) != 0 && (fused & 8) == 0) occ -= 0.35 * smoothstep(0.30, 0.5, -float(vLocal.y));
    occ = max(occ, 0.3);

    float rim = pow(1.0 - NdV, 2.0) * vMisc.z;
    vec3 c;
    if (uGlass.z > 0.5) {  // mirror glass (a metal): the tint is its reflectance
        vec3 f3 = mix(col * 0.55 + 0.35, vec3(1.0), fres);
        c = refl * f3 * occ + emit * 0.7 + vec3(spec) * 2.0 + rim * (col + 1.0) * 2.0;
    } else {
        float F = 0.04 + 0.96 * fres;
        c = trans * (1.0 - F) * occ + body * occ + emit + refl * F * (0.6 + 0.4 * sh) + vec3(spec) * 1.5 +
            rim * (col + 1.0) * 2.0;
    }
    oColor = sceneOut(c, 1.0);
}
