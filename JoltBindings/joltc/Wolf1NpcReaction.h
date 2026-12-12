#ifndef WOLF1_NPC_REACTION_H_
#define WOLF1_NPC_REACTION_H_ 1

#include "BlackSaber1NpcReaction.h"

// Wolf1 is a summoned quadruped melee chaser, so for now it reuses BlackSaber1's melee-range reaction wholesale.
// The class exists so Wolf1-specific tuning (vision priority, chase cadence, fleeing) can be added here without
// touching the saber classes or any other species. Register it in "joltc_api.cpp" like the rest: a species that is
// absent from "globalNpcReactionMap" has its whole vision-reaction pass skipped in "BaseBattle", and its
// "InitSkillTransit" attack never fires.
class Wolf1NpcReaction : public BlackSaber1NpcReaction {
public:
    Wolf1NpcReaction() : BlackSaber1NpcReaction() {

    }
};

#endif
