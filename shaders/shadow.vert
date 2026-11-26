// The shadow map (TECH_SPEC 5.2 pass 1): cells and debris from the oculus. uShadowMat maps to [0, 1]; clip space is twice that.
layout(location = 0) in vec3 aPos;
layout(location = 2) in vec4 iPos;
void main() {
    vec4 s = uShadowMat * vec4(iPos.xyz + aPos * iPos.w, 1.0);
    gl_Position = vec4(s.xyz * 2.0 - 1.0, 1.0);
}
