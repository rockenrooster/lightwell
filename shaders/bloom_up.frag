// Bloom accumulation on the way up: A_k = tent(A_k+1) + w_k x B_k (look.json's weights).
in highp vec2 vUV;
uniform sampler2D uCoarse;
uniform sampler2D uLevel;
uniform highp vec2 uTexel;  // one coarse texel in uv
uniform vec2 uW;            // coarse weight, level weight
layout(location = 0) out vec4 oColor;
void main() {
    vec3 c = 4.0 * texture(uCoarse, vUV).rgb;
    c += 2.0 * (texture(uCoarse, vUV + vec2(uTexel.x, 0.0)).rgb + texture(uCoarse, vUV - vec2(uTexel.x, 0.0)).rgb +
                texture(uCoarse, vUV + vec2(0.0, uTexel.y)).rgb + texture(uCoarse, vUV - vec2(0.0, uTexel.y)).rgb);
    c += texture(uCoarse, vUV + uTexel).rgb + texture(uCoarse, vUV - uTexel).rgb +
         texture(uCoarse, vUV + vec2(uTexel.x, -uTexel.y)).rgb + texture(uCoarse, vUV + vec2(-uTexel.x, uTexel.y)).rgb;
    oColor = vec4(uW.x * c / 16.0 + uW.y * texture(uLevel, vUV).rgb, 1.0);
}
