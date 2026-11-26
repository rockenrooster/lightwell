#pragma once
// The set's ten Tracks (GAME_DESIGN 7): a palette, a glass, a vault. One row a Track; the tempo is the simulation's.

#include "gfx/world.h"

namespace lw {

struct TrackDef {
    const char* name;
    int palette;         // index into design::kPalettes
    float rough, absorb, metal, dispersion, bevel, frost;
    float shaftTop, shaftBottom, shaftLevel;
    int feature;         // the vault's feature (GAME_DESIGN 7; drawn by the hall and the floor)
    float coreWhite;     // how far the cores lean to white (Track 7's amber, Track 10's gold are their hues)
};

const TrackDef& trackDef(int track);  // 1..10
VaultLook vaultLook(int track);

}  // namespace lw
