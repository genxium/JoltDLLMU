#ifndef POLICEMAN1_NPC_REACTION_H_
#define POLICEMAN1_NPC_REACTION_H_ 1

#include "BlackShooter1NpcReaction.h"

// Ally police (Astro skirmish): for now inherits the straightforward BlackShooter1 chase/shoot reaction.
// Its single-shot pistol skill is configured separately in PbSkills/PbCharacters.
class Policeman1NpcReaction : public BlackShooter1NpcReaction {
public:
    Policeman1NpcReaction() : BlackShooter1NpcReaction() {
    }
};

#endif
