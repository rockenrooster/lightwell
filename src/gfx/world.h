#pragma once
// The vault and the well in 3D (TECH_SPEC 5.2 to 5.6; GAME_DESIGN 8.2, 8.3): the blurred hall, the wall with its lattice,
// the metal frame, the black floor, the shaft of light, the glass cells with their cores, the debris; the shadow map; the
// environment cube a Track; the light grid. World units: one cell = 1; the well's floor is y = 0, its columns x = -4.5..4.5,
// the cells' centres z = 0, the camera on +z looking at -z.

#include "core/mathx.h"
#include "gfx/gl.h"
#include "gfx/lines.h"
#include "gfx/mesh.h"
#include "gfx/target.h"

namespace lw {

constexpr float kWellHalfW = 4.5f, kWellH = 18.0f;
constexpr float kWallZ = -1.1f;        // 0.6 of a cell behind the cells' backs
constexpr float kFloorY = -0.7f;       // the plinth's foot: the black mirror floor
constexpr int kGridW = 24, kGridH = 48;  // the light grid over x -6..6, y -2..22 (half a cell a texel)
constexpr float kGridX0 = -6.0f, kGridY0 = -2.0f, kGridSpanX = 12.0f, kGridSpanY = 24.0f;

struct Camera {
    V3 eye{0, 9, 40}, target{0, 9, 0};
    float fovY = 30.0f * kPi / 180.0f;
    int w = 1080, h = 2400;
    M4 view, proj, viewProj;
    void update();
    // World to frame pixels (top-left origin); returns false behind the eye. `depth` is the view distance.
    bool project(V3 p, float& sx, float& sy, float* depth = nullptr) const;
    // The point on the plane z = `z` under frame pixel (sx, sy).
    V3 unproject(float sx, float sy, float z) const;
    // Pixels a world unit covers at distance `depth` (for line widths in world units).
    float pixelsPerUnit(float depth) const;
};

// World to the shadow map ([0, 1] on each axis): an orthographic view from the oculus over the well.
void shadowMatrix(float out[16]);
// Toward the key light (the oculus).
V3 keyLightDir();

// The camera that fits the well, its frame and the floor into the frame with the HUD's margins (GAME_DESIGN 8.2, 8.5):
// 30 degrees of vertical view, pitched 4 degrees down. `topPx` and `bottomPx` are the frame pixels kept for the HUD.
Camera fitCamera(int w, int h, float topPx, float bottomPx);

struct CellInst {
    float x, y, z, scale;      // centre (world), size (1 in the well; the HUD's minis are smaller)
    float r, g, b, core;       // colour at the centre (linear), core light (HDR x)
    float gr, gg, gb, axis;    // colour change per cell along the piece's axis (0 x, 1 y)
    float fused, neigh, flash, lit;  // fused sides (1 +x, 2 -x, 4 +y, 8 -y), taken neighbours (8 bits), rim flash, lit 0..1
    float turn, sqx, sqy, heat;      // the view's motion (0 = at rest): turn about z (radians), squash x and y (scale - 1),
                                     // white heat of the core 0..1
};
static_assert(sizeof(CellInst) == 80, "cell instance");

struct DebrisInst {
    float x, y, z, scale;
    float ax, ay, az, angle;   // rotation axis and angle
    float r, g, b, glow;       // colour, how hot its broken faces still are
};
static_assert(sizeof(DebrisInst) == 48, "debris instance");

struct WorldDraw {
    static constexpr int kMaxCells = 320, kMaxDebris = 1200;
    CellInst cells[kMaxCells];
    int cellCount = 0;
    DebrisInst debris[8][kMaxDebris / 8];  // by chunk shape
    int debrisCount[8] = {};
    CapsuleList wallLines;   // the lattice: into the opaque pass, so the glass refracts it
    GlowList wallGlows;      // pools of light on the wall
    GlowList hallGlows;      // the hall's far lights (bokeh): into the quarter-resolution hall, blurred
    float grid[kGridW * kGridH * 4];  // the light grid: rgb (linear HDR) and how taken (a), already blurred
    int tier = 1;            // 0 Low, 1 Medium, 2 High
    bool hallDirty = true;   // redraw the blurred hall this frame
    void clear() {
        cellCount = 0;
        for (int& n : debrisCount) n = 0;
        wallLines.clear();
        wallGlows.clear();
        hallGlows.clear();
    }
};

// What a Track's vault looks like (GAME_DESIGN 7; P5 fills one a Track).
struct VaultLook {
    V3 bg0, bg1, accent, grid, gridHot;
    float glassRough = 0.03f, absorb = 0.55f, metal = 0.0f, dispersion = 0.0f, bevel = 0.12f, frost = 0.0f;
    float shaftTop = 2.5f, shaftBottom = 4.5f, shaftLevel = 0.25f;
    int feature = 0;  // the Track's vault feature (P5)
};

class WorldRenderer {
public:
    bool init(int w, int h, const HdrFormat& fmt);
    void destroy();
    void resize(int w, int h);
    // A Track's look; its environment cube is drawn in the next prepare() (the Frame block holds its palette then).
    void setLook(const VaultLook& look);
    // Pass 1 and 2: the shadow map and the blurred hall (before the scene target is bound).
    void prepare(const WorldDraw& d, const Camera& cam, LineRenderer& lines);
    // Pass 4: the opaque vault into the bound scene target; then the caller copies it for the refraction.
    void drawOpaque(const WorldDraw& d, LineRenderer& lines);
    // Pass 6: the glass and the debris, reading the refraction copy.
    void drawGlass(const WorldDraw& d, GLuint refrTex);
    // The shaft's near half and the motes (additive), after the glass.
    void drawShaftNear();
    int drawCalls() const { return drawCalls_; }
    void resetCounters() { drawCalls_ = 0; }

private:
    void buildEnv(const VaultLook& look);
    void uploadGrid(const WorldDraw& d);
    void drawShaft(bool near);
    int w_ = 0, h_ = 0;
    HdrFormat fmt_;
    Target hall_[2], shadow_;
    GLuint env_ = 0, gridTex_ = 0, noiseTex_ = 0;
    GLuint pHall_ = 0, pBlur_ = 0, pBack_ = 0, pSolid_ = 0, pCell_ = 0, pShadow_ = 0, pDebris_ = 0, pShaft_ = 0, pEnv_ = 0;
    GLint hallParams_ = -1, blurDir_ = -1, solidMat_ = -1, shaftNear_ = -1, shaftMarch_ = -1, envFace_ = -1;
    bool march_ = false;
    GLuint vaoCell_ = 0, vboCellMesh_ = 0, iboCell_ = 0, vboCellInst_ = 0;
    GLuint vaoDebris_ = 0, vboDebrisMesh_ = 0, iboDebris_ = 0, vboDebrisInst_ = 0;
    GLuint vaoSolid_ = 0, vboSolid_ = 0, iboSolid_ = 0;
    GLuint vaoEmpty_ = 0;
    int cellIndices_ = 0, debrisPer_ = 0;
    int solidRanges_[4][2] = {};  // first index, count: 0 the wall, 1 the frame, 2 the floor, 3 the hall's pillars
    int drawCalls_ = 0;
    VaultLook look_;
    bool envDirty_ = true;
    MeshData* scratch_ = nullptr;  // init only
};

}  // namespace lw
