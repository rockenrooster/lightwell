// The shadow map (TECH_SPEC 5.2 pass 1): the cells from the oculus, turned and squashed as in cell.vert. uShadowMat maps to
// [0, 1]; clip space is twice that.
layout(location = 0) in vec3 aPos;
layout(location = 2) in vec4 iPos;
layout(location = 6) in vec4 iXf;
void main() {
    vec3 sp = aPos * vec3(1.0 + iXf.y, 1.0 + iXf.z, 1.0);
    float c = cos(iXf.x), s = sin(iXf.x);
    vec3 rp = vec3(c * sp.x - s * sp.y, s * sp.x + c * sp.y, sp.z);
    vec4 sh = uShadowMat * vec4(iPos.xyz + rp * iPos.w, 1.0);
    gl_Position = vec4(sh.xyz * 2.0 - 1.0, 1.0);
}
