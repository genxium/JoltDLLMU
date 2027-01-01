#ifndef BLACKSHOOTER2_NPC_REACTION_H_
#define BLACKSHOOTER2_NPC_REACTION_H_ 1

#include "BaseNpcReaction.h"

using namespace jtshared;
using namespace JPH;

class BlackShooter2NpcReaction : public BaseNpcReaction {
public:
    BlackShooter2NpcReaction() : BaseNpcReaction() {

    }

    /* Writes "aiming_q" toward "selfPositionDiffForOppoChUd" in the frame of "currChdFacing", clamped to +/-45 degrees. */
    static void clampAimQAtTarget(const BaseBattleCollisionFilter* baseBattleFilter, CharacterDownsync* nextChd, const Vec3& currChdFacing, const Vec3& selfPositionDiffForOppoChUd);

    virtual int deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe);

    /*
    [COMMITTED LOCK] A skill still in recovery, or a round that exists but has not left the barrel yet, keeps the target
    lock -- and with it "aiming_q" -- even when the opponent leaves the vision cone. This family keeps its own copy of
    the base pass so the lock release can be held for exactly those two windows.
    */
    virtual void postStepDeriveNpcVisionReaction(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, ReusableHashMap<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, const NpcCharacterDownsync* nextSelfNpc, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const NpcGoal currNpcGoal, const uint64_t currNpcCachedCueCmd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, NpcGoal& outNextNpcGoal, uint64_t& outCmd, int& outLastFledRdfId);

    /* Dropping the lock retires the aim as well, so nothing inherits a stale angle from a finished commitment. */
    virtual void onTargetLockReleased(CharacterDownsync* nextChd) const;
};

#endif
