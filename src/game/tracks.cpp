#include "game/tracks.h"

#include "core/tuning.h"
#include "game/design_data.h"

namespace lw {

namespace {
// GAME_DESIGN 7's table. Features: 0 the oculus, 1 water, 2 strip lights, 3 curtains, 4 embers, 5 the wide shaft,
// 6 the low sun, 7 the grid floor, 8 the mirrorball, 9 long shafts.
const TrackDef kTracks[10] = {
    {"OCULUS", 0, 0.03f, 0.55f, 0.0f, 0.00f, 0.12f, 0.00f, 2.5f, 4.5f, 0.25f, 0, 0.0f},
    {"UNDERTOW", 1, 0.25f, 0.70f, 0.0f, 0.00f, 0.12f, 0.35f, 2.6f, 4.8f, 0.22f, 1, 0.0f},
    {"HALOGEN", 2, 0.04f, 0.55f, 0.0f, 0.00f, 0.12f, 0.00f, 2.2f, 4.2f, 0.20f, 2, 0.0f},
    {"BOREALIS", 3, 0.03f, 0.50f, 0.0f, 0.08f, 0.12f, 0.00f, 2.5f, 4.5f, 0.22f, 3, 0.0f},
    {"KILN", 4, 0.06f, 0.80f, 0.0f, 0.00f, 0.12f, 0.00f, 2.3f, 4.4f, 0.24f, 4, 0.0f},
    {"NOON", 5, 0.20f, 0.35f, 0.0f, 0.00f, 0.12f, 0.45f, 4.0f, 5.5f, 0.40f, 5, 0.0f},
    {"AFTERIMAGE", 6, 0.04f, 0.60f, 0.0f, 0.00f, 0.12f, 0.00f, 2.5f, 4.5f, 0.24f, 6, 0.0f},
    {"ARCADE", 7, 0.02f, 0.50f, 0.0f, 0.00f, 0.12f, 0.00f, 2.4f, 4.4f, 0.22f, 7, 0.0f},
    {"MIRROR ROOM", 8, 0.05f, 0.40f, 1.0f, 0.00f, 0.12f, 0.00f, 2.5f, 4.5f, 0.26f, 8, 0.0f},
    {"LIGHTS OUT", 9, 0.03f, 0.55f, 0.0f, 0.05f, 0.12f, 0.00f, 2.8f, 5.0f, 0.30f, 9, 0.0f},
};
}  // namespace

const TrackDef& trackDef(int track) { return kTracks[clampv(track, 1, 10) - 1]; }

VaultLook vaultLook(int track) {
    const TrackDef& t = trackDef(track);
    const design::Palette& p = design::kPalettes[t.palette];
    VaultLook v;
    v.bg0 = p.bg0;
    v.bg1 = p.bg1;
    v.accent = p.accent;
    v.grid = p.grid;
    v.gridHot = p.gridHot;
    v.glassRough = t.rough;
    v.absorb = t.absorb;
    v.metal = t.metal;
    v.dispersion = t.dispersion;
    v.bevel = t.bevel;
    v.frost = t.frost;
    v.shaftTop = t.shaftTop;
    v.shaftBottom = t.shaftBottom;
    v.shaftLevel = t.shaftLevel * tune.shaftLevel / 0.25f;
    v.feature = t.feature;
    return v;
}

}  // namespace lw
