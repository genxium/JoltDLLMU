#ifndef DEFENSETOWER1_NPC_REACTION_H_
#define DEFENSETOWER1_NPC_REACTION_H_ 1

#include "BlackShooter2NpcReaction.h"

using namespace jtshared;
using namespace JPH;

/*
DefenseTower1 shares BlackShooter2's vision reaction, including the "aiming_q" write that tilts the emitter
sprite at the locked opponent and the +/-45-degree clamp that keeps the beam inside the animation's arc. What it
does not share is the closing move: a tower fires from where it stands.
*/
class DefenseTower1NpcReaction : public BlackShooter2NpcReaction {
public:
    DefenseTower1NpcReaction() : BlackShooter2NpcReaction() {

    }

    virtual int deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe);
};

#endif
