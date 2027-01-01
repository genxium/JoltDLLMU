#ifndef POLICEMAN1_NPC_REACTION_H_
#define POLICEMAN1_NPC_REACTION_H_ 1

#include "BlackShooter1NpcReaction.h"

// Ally police (Astro skirmish): extends the straightforward BlackShooter1 chase/shoot reaction, but police does
// not flee by definition -- the recovery / insufficient-MP branch is rewritten to TARGET_CH_REACTION_UNCHANGED
// instead of FLEE_OPPO, so the officer never turns around to run after a shot. It also holds position while its
// Atk1 magazine is empty instead of chasing to close the distance. Its single-shot pistol skill is configured
// separately in PbSkills/PbCharacters.
class Policeman1NpcReaction : public BlackShooter1NpcReaction {
public:
    Policeman1NpcReaction() : BlackShooter1NpcReaction() {
    }

    virtual int deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe);
};

#endif
