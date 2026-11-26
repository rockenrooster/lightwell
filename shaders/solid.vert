// The vault's fixed geometry: the wall, the frame, the floor (world positions, no instances).
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
out highp vec3 vWorld;
out vec3 vNrm;
out highp vec4 vShadow;
void main() {
    vWorld = aPos;
    vNrm = aNrm;
    vShadow = uShadowMat * vec4(aPos, 1.0);
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
