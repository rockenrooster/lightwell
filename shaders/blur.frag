// A 9-tap Gaussian along one axis (the hall's depth of field).
in highp vec2 vUV;
uniform sampler2D uSrc;
uniform highp vec2 uDir;  // texel step in uv
layout(location = 0) out vec4 oColor;
void main() {
    vec3 c = texture(uSrc, vUV).rgb * 0.227;
    c += (texture(uSrc, vUV + uDir * 1.385).rgb + texture(uSrc, vUV - uDir * 1.385).rgb) * 0.316;
    c += (texture(uSrc, vUV + uDir * 3.231).rgb + texture(uSrc, vUV - uDir * 3.231).rgb) * 0.070;
    oColor = vec4(c, 1.0);
}
