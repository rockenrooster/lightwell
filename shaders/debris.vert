// Debris (TECH_SPEC 5.6): jagged glass chunks flung from a burst, tumbling.
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec4 iPos;  // centre, scale
layout(location = 3) in vec4 iRot;  // axis, angle
layout(location = 4) in vec4 iCol;  // colour, how hot its broken faces are
out highp vec3 vWorld;
out vec3 vNrm;
flat out vec4 vCol;
vec3 rot(vec3 v, vec3 k, float a) {
    float c = cos(a), s = sin(a);
    return v * c + cross(k, v) * s + k * dot(k, v) * (1.0 - c);
}
void main() {
    vec3 k = normalize(iRot.xyz + vec3(1e-4));
    vec3 w = iPos.xyz + rot(aPos, k, iRot.w) * iPos.w;
    vWorld = w;
    vNrm = rot(aNrm, k, iRot.w);
    vCol = iCol;
    gl_Position = uViewProj * vec4(w, 1.0);
}
