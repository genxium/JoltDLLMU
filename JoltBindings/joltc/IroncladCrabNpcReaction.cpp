#include "IroncladCrabNpcReaction.h"

void IroncladCrabNpcReaction::postStepDeriveNpcVisionReaction(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, ReusableHashMap<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, const NpcCharacterDownsync* nextSelfNpc, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const NpcGoal currNpcGoal, const uint64_t currNpcCachedCueCmd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, NpcGoal& outNextNpcGoal, uint64_t& outCmd, int& outLastFledRdfId) {
    outNextNpcGoal = NpcGoal::NIdle;
    outCmd = 0;
    (void)currRdfId;
    (void)mvIntentionNorm;
    (void)antiGravityNorm;
    (void)gravityMagnitude;
    (void)currBulletsMap;
    (void)biNoLock;
    (void)narrowPhaseQuery;
    (void)baseBattleFilter;
    (void)bplf;
    (void)olf;
    (void)nextSelfNpc;
    (void)selfNpcCollider;
    (void)selfNpcBodyID;
    (void)selfNpcUd;
    (void)currNpcGoal;
    (void)currNpcCachedCueCmd;
    (void)currChd;
    (void)massProps;
    (void)currChdFacing;
    (void)cc;
    (void)nextChd;
    (void)cvSupported;
    (void)cvInAir;
    (void)cvOnWall;
    (void)currNotDashing;
    (void)currEffInAir;
    (void)currIsFlying;
    (void)oldNextNotDashing;
    (void)oldNextEffInAir;
    (void)inJumpStartupOrJustEnded;
    (void)cvGroundState;
    (void)outLastFledRdfId;
}
