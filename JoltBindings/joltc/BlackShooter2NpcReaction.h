#ifndef BLACKSHOOTER2_NPC_REACTION_H_
#define BLACKSHOOTER2_NPC_REACTION_H_ 1

#include "BaseNpcReaction.h"

using namespace jtshared;
using namespace JPH;

class BlackShooter2NpcReaction : public BaseNpcReaction {
public:
    BlackShooter2NpcReaction() : BaseNpcReaction() {

    }

    virtual int deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe);

    /* An aimed round that has not left the barrel yet keeps the lock (and thus the aiming ray) on its target. */
    virtual bool holdsCommittedShot(const BaseBattleCollisionFilter* baseBattleFilter, const CharacterConfig* cc, const CharacterDownsync& currChd) const;

    /* Dropping the lock retires the aim as well, so nothing inherits a stale angle from a finished commitment. */
    virtual void onTargetLockReleased(CharacterDownsync* nextChd) const;
};

#endif
