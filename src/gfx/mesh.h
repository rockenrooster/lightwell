#pragma once
// Meshes built in code at start-up (TECH_SPEC 5.3, 5.6): the bevelled glass cell, the debris chunks, the vault's boxes.

#include "core/mathx.h"

namespace lw {

struct MeshVertex {
    float x, y, z;
    float nx, ny, nz;
};

struct MeshData {
    static constexpr int kMaxV = 4096, kMaxI = 8192;
    MeshVertex v[kMaxV];
    u16 idx[kMaxI];
    int nv = 0, ni = 0;
    void clear() { nv = ni = 0; }
    int vert(V3 p, V3 n) {
        if (nv >= kMaxV) return 0;
        v[nv] = {p.x, p.y, p.z, n.x, n.y, n.z};
        return nv++;
    }
    void tri(int a, int b, int c) {
        if (ni + 3 > kMaxI) return;
        idx[ni++] = u16(a);
        idx[ni++] = u16(b);
        idx[ni++] = u16(c);
    }
    // An axis-aligned box from `lo` to `hi`, every face with its own normal (the back face left out when `noBack`).
    void box(V3 lo, V3 hi, bool noBack = false);
};

// The glass cell: a unit cube (-0.5..0.5) with rounded edges of radius `bevel`; the back face (-z) is left out (never seen).
void buildCellMesh(MeshData& m, float bevel);
// Eight jagged chunks for the burst's debris, one after another: chunk k is indices [k * per, (k + 1) * per).
void buildDebrisMeshes(MeshData& m, int& indicesPerChunk);

}  // namespace lw
