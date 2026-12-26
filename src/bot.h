// A scripted player used by --bot to prove the level can be finished with ordinary inputs.
#pragma once
#include "game.h"
struct Bot {
    std::vector<float> field; vec3 goal; float refield = 0, stuck = 0, wig = 0, useCd = 0, log = 0, still = 0, esc = 0; vec3 last, escTo; int side = 1; std::string status, note; Rng rng{9}; int pickGoal = -1; float pickT = 0; std::vector<int> skip;
    Input step(Game& g, float dt);
};
