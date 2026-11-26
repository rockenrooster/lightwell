#include "gfx/mesh.h"

#include <cmath>

#include "core/rng.h"

namespace lw {

void MeshData::box(V3 lo, V3 hi, bool noBack) {
    struct Face {
        V3 n, u, v;
    };
    const V3 c = (lo + hi) * 0.5f, e = (hi - lo) * 0.5f;
    const Face faces[6] = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},  {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}}, {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},
                           {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}, {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}}};
    for (int f = 0; f < 6; ++f) {
        if (noBack && f == 5) continue;
        const Face& F = faces[f];
        const V3 o = c + F.n * e;
        auto corner = [&](float a, float b) { return o + F.u * e * a + F.v * e * b; };
        const int i0 = vert(corner(-1, -1), F.n), i1 = vert(corner(1, -1), F.n), i2 = vert(corner(1, 1), F.n),
                  i3 = vert(corner(-1, 1), F.n);
        // Counter-clockwise seen from outside.
        const V3 cr = cross(F.u, F.v);
        if (dot(cr, F.n) > 0) {
            tri(i0, i1, i2);
            tri(i0, i2, i3);
        } else {
            tri(i0, i2, i1);
            tri(i0, i3, i2);
        }
    }
}

void buildCellMesh(MeshData& m, float bevel) {
    // Each face is a grid whose lines crowd toward the edges, mapped onto the rounded box: a point q on the unit cube goes to
    // clamp(q, -h, h) + r * normalize(q - clamp(q, -h, h)), h = 0.5 - r. The flat middle stays one quad.
    const float r = bevel, h = 0.5f - r;
    const float g[] = {-0.5f, -0.5f + r * 0.45f, -0.5f + r * 0.8f, -h, h, 0.5f - r * 0.8f, 0.5f - r * 0.45f, 0.5f};
    constexpr int G = 8;
    struct Face {
        V3 n, u, v;
    };
    const Face faces[5] = {{{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}, {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
                           {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}};
    for (const Face& F : faces) {
        const int base = m.nv;
        for (int j = 0; j < G; ++j)
            for (int i = 0; i < G; ++i) {
                const V3 q = F.n * 0.5f + F.u * g[i] + F.v * g[j];
                const V3 in{clampv(q.x, -h, h), clampv(q.y, -h, h), clampv(q.z, -h, h)};
                const V3 d = q - in;
                const float len = length(d);
                const V3 n = len > 1e-6f ? d * (1.0f / len) : F.n;
                m.vert(in + n * r, n);
            }
        for (int j = 0; j + 1 < G; ++j)
            for (int i = 0; i + 1 < G; ++i) {
                const int a = base + j * G + i, b = a + 1, c = a + G + 1, d = a + G;
                m.tri(a, b, c);
                m.tri(a, c, d);
            }
    }
}

void buildDebrisMeshes(MeshData& m, int& per) {
    // A jagged octahedron a chunk, flat-shaded (each face its own vertices), its points pushed about by a seeded stream.
    Rng rng(91);
    per = 8 * 3;
    for (int k = 0; k < 8; ++k) {
        V3 p[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        for (V3& q : p) q = q * rng.range(0.55f, 1.0f) + V3(rng.range(-0.2f, 0.2f), rng.range(-0.2f, 0.2f), rng.range(-0.2f, 0.2f));
        const int f[8][3] = {{0, 2, 4}, {2, 1, 4}, {1, 3, 4}, {3, 0, 4}, {2, 0, 5}, {1, 2, 5}, {3, 1, 5}, {0, 3, 5}};
        for (const auto& t : f) {
            const V3 a = p[t[0]] * 0.5f, b = p[t[1]] * 0.5f, c = p[t[2]] * 0.5f;
            V3 n = normalize(cross(b - a, c - a));
            if (dot(n, a + b + c) < 0) n = n * -1.0f;
            const int i0 = m.vert(a, n), i1 = m.vert(b, n), i2 = m.vert(c, n);
            if (dot(cross(b - a, c - a), n) > 0) m.tri(i0, i1, i2);
            else m.tri(i0, i2, i1);
        }
    }
}

}  // namespace lw
