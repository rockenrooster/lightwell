#pragma once
// The bot (GAME_DESIGN 13): tests, benchmarks, pictures and the title's attract run need a player. For each shard it tries
// every turn and column (a straight drop), scores the well that would result and plays the best with a person's hands.

#include "sim/world.h"

namespace lw::sim {

enum class BotPolicy { Play, Sloppy, Fast };
bool botFromName(const char* name, BotPolicy& out);

class Bot {
public:
    void init(BotPolicy p, u64 seed);
    Input think(const World& w);

private:
    void plan(const World& w);
    BotPolicy policy_ = BotPolicy::Play;
    Rng rng_;
    int planned_ = -1;  // the shard (its deal count and shape) the plan is for
    int targetRot_ = 0, targetX_ = 0;
    int cooldown_ = 0;
    bool slamNext_ = false;
};

}  // namespace lw::sim
