// One face of a Track's environment cube (TECH_SPEC 5.4): what the glass and the metal reflect. The oculus overhead, two
// strip lights behind the viewer, the hall's far glow, a dark ceiling and floor. Stored as sqrt(c / 4) in 8 bits a channel.
uniform vec4 uEnvFace;  // x face 0..5, y size, z shaft level, w feature
layout(location = 0) out vec4 oColor;
void main() {
    vec2 st = gl_FragCoord.xy / uEnvFace.y * 2.0 - 1.0;
    float sc = st.x, tc = st.y;
    int f = int(uEnvFace.x + 0.5);
    vec3 d;
    if (f == 0) d = vec3(1.0, -tc, -sc);
    else if (f == 1) d = vec3(-1.0, -tc, sc);
    else if (f == 2) d = vec3(sc, 1.0, tc);
    else if (f == 3) d = vec3(sc, -1.0, -tc);
    else if (f == 4) d = vec3(sc, -tc, 1.0);
    else d = vec3(-sc, -tc, -1.0);
    d = normalize(d);
    vec3 c = uBg0.rgb * 0.6;
    // The far hall behind the well (-z) and its glow at the horizon.
    float horizon = exp(-d.y * d.y * 9.0);
    c += uBg1.rgb * 2.2 * horizon * smoothstep(0.2, -0.6, d.z);
    c += uBg1.rgb * 0.8 * horizon;
    // The oculus: a bright disc straight up, a ring around it.
    float up = dot(d, normalize(vec3(0.0, 1.0, 0.12)));
    vec3 sky = mix(uAccent.rgb, vec3(1.0), 0.6);
    c += sky * (smoothstep(0.965, 0.985, up) * 3.6 + smoothstep(0.86, 0.95, up) * 0.25) * (0.5 + uEnvFace.z * 2.0);
    // Two tall strip lights behind the viewer (+z), either side: the bevels catch them.
    float az = atan(d.x, d.z);
    float el = d.y;
    for (int s = 0; s < 2; ++s) {
        float a0 = s == 0 ? -0.55 : 0.55;
        float strip = exp(-pow((az - a0) / 0.045, 2.0)) * smoothstep(-0.35, -0.1, el) * smoothstep(0.75, 0.45, el);
        c += mix(vec3(1.0), uAccent.rgb, 0.3) * strip * 1.6 * step(0.0, d.z);
    }
    // A soft panel high behind the viewer.
    float panel = smoothstep(0.35, 0.6, el) * smoothstep(0.95, 0.65, el) * exp(-az * az * 3.0) * step(0.0, d.z);
    c += vec3(0.9, 0.92, 1.0) * panel * 0.45;
    // The floor: black, a faint reflection of the hall.
    c *= mix(0.25, 1.0, smoothstep(-0.25, 0.05, d.y));
    oColor = vec4(sqrt(clamp(c / 4.0, 0.0, 1.0)), 1.0);
}
