// A glass cell (TECH_SPEC 5.3): the bevelled cube, instanced. A side fused to another cell of the same piece loses its bevel,
// so a piece is one body. The view's motion turns and squashes it (a shard's turn, its lean, a landing's squash).
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec4 iPos;    // centre, scale
layout(location = 3) in vec4 iCol;    // colour, core level
layout(location = 4) in vec4 iGrad;   // colour change per cell, axis
layout(location = 5) in vec4 iMisc;   // fused mask, neighbour mask, flash, lit
layout(location = 6) in vec4 iXf;     // turn about z (radians), squash x and y (scale - 1), white heat
out highp vec3 vWorld;
out highp vec3 vLocal;
out vec3 vNrm;
flat out vec4 vCol;
flat out vec4 vGrad;
flat out vec4 vMisc;
flat out vec4 vXf;
out highp vec4 vShadow;
void main() {
    vec3 p = aPos;
    vec3 n = aNrm;
    int fused = int(iMisc.x + 0.5);
    float h = 0.5 - uGlass2.x;
    if ((fused & 1) != 0 && p.x > h - 0.001) { p.x = 0.5; n.x = 0.0; }
    if ((fused & 2) != 0 && p.x < -h + 0.001) { p.x = -0.5; n.x = 0.0; }
    if ((fused & 4) != 0 && p.y > h - 0.001) { p.y = 0.5; n.y = 0.0; }
    if ((fused & 8) != 0 && p.y < -h + 0.001) { p.y = -0.5; n.y = 0.0; }
    n = normalize(n + vec3(0.0, 0.0, 1e-4));
    vec3 sq = vec3(1.0 + iXf.y, 1.0 + iXf.z, 1.0);
    float c = cos(iXf.x), s = sin(iXf.x);
    vec3 sp = p * sq;
    vec3 sn = n / sq;
    vec3 rp = vec3(c * sp.x - s * sp.y, s * sp.x + c * sp.y, sp.z);
    vec3 rn = vec3(c * sn.x - s * sn.y, s * sn.x + c * sn.y, sn.z);
    vec3 w = iPos.xyz + rp * iPos.w;
    vWorld = w;
    vLocal = p;
    vNrm = normalize(rn);
    vCol = iCol;
    vGrad = iGrad;
    vMisc = iMisc;
    vXf = vec4(c, s, iXf.w, 0.0);
    vShadow = uShadowMat * vec4(w, 1.0);
    gl_Position = uViewProj * vec4(w, 1.0);
}
