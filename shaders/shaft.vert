// The shaft of light (GAME_DESIGN 8.2): a cone from over the lintel to the floor, one quad behind the cells and one in front.
uniform highp float uNear;  // 0 the far half, 1 the near half
out highp vec2 vLocal;  // x across (-1..1 at the cone's edge), y 0 top .. 1 floor
out highp vec3 vWorld;
void main() {
    vec2 c = vec2(float(gl_VertexID & 1), float((gl_VertexID >> 1) & 1));
    float top = uWell.y + 1.6, bottom = -0.7;
    float y = mix(top, bottom, c.y);
    float half_ = mix(uShaft.x, uShaft.y, c.y) * 1.6;
    float x = (c.x * 2.0 - 1.0) * half_;
    float z = uNear > 0.5 ? 0.75 : -0.85;
    vLocal = vec2((c.x * 2.0 - 1.0) * 1.6, c.y);
    vWorld = vec3(x + uShaft.w, y, z);
    gl_Position = uViewProj * vec4(vWorld, 1.0);
}
