// The blurred hall behind everything (already scaled for the target).
in highp vec2 vUV;
uniform sampler2D uSrc;
layout(location = 0) out vec4 oColor;
void main() { oColor = vec4(texture(uSrc, vUV).rgb, 1.0); }
