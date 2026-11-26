// RAVEFORM's capsule (its look.md section 9): one instance a segment, the quad expanded from gl_VertexID (a 4-vertex strip).
// Pixels, top-left origin, in the target drawn into (uScreen).
layout(location = 0) in vec4 aEnds;  // p0.xy, p1.xy
layout(location = 1) in vec4 aC0;    // colour at p0, half width
layout(location = 2) in vec4 aC1;    // colour at p1, flags (1 flat start, 2 flat end, 4 disc, + 8 x skirt px)
flat out vec3 vC0;
flat out vec3 vC1;
out vec2 vLocal;       // (along, across) in pixels
flat out vec4 vShape;  // length, half width, end flags, skirt px
void main() {
    vec2 p0 = aEnds.xy, p1 = aEnds.zw;
    float flags = aC1.w;
    float skirt = floor(flags / 8.0 + 0.001);
    float ends = flags - 8.0 * skirt;
    float r = aC0.w;
    vec2 d = p1 - p0;
    float len = length(d);
    vec2 dir = len > 1e-4 ? d / len : vec2(1.0, 0.0);
    vec2 nrm = vec2(-dir.y, dir.x);
    float ext = r + 1.5 + skirt * 2.5;
    float along = (gl_VertexID & 1) != 0 ? len + ext : -ext;
    float across = (gl_VertexID & 2) != 0 ? ext : -ext;
    vec2 pos = p0 + dir * along + nrm * across;
    vLocal = vec2(along, across);
    vShape = vec4(len, r, ends, skirt);
    vC0 = aC0.rgb;
    vC1 = aC1.rgb;
    gl_Position = vec4(pos.x * uScreen.z * 2.0 - 1.0, 1.0 - pos.y * uScreen.w * 2.0, 0.0, 1.0);
}
