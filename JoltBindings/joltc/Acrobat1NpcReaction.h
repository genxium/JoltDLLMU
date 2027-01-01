#ifndef ACROBAT1_NPC_REACTION_H_
#define ACROBAT1_NPC_REACTION_H_ 1

#include "BlackShooter1NpcReaction.h"

using namespace jtshared;
using namespace JPH;

// Acrobat1: a 3D rigged jester whose CharacterConfig is cloned from BlackShooter1; its PatternB skill is
// ThunderBoltId. Combat resolution therefore keeps BlackShooter1NpcReaction (melee-range use of its skill,
// chase at range, flee when out of MP/recovering), and the resulting cue is post-processed so the acrobat is never
// static: with no locked target it prances left/right in deterministic phases, and on the ground it hops periodically.
// All of this is derived from currRdfId/selfNpcUd and the frame's own state (no mutable state on the species-shared
// reaction object), so it stays rollback/desync safe.
class Acrobat1NpcReaction : public BlackShooter1NpcReaction {
public:
    Acrobat1NpcReaction() : BlackShooter1NpcReaction() {

    }

    bool shouldIgnoreSlipJumpablePlatformsInVision(const uint32_t speciesId) const override {
        return true;
    }

    virtual void postStepDeriveNpcVisionReaction(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, ReusableHashMap<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, const NpcCharacterDownsync* nextSelfNpc, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const NpcGoal currNpcGoal, const uint64_t currNpcCachedCueCmd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, NpcGoal& outNextNpcGoal, uint64_t& outCmd, int& outLastFledRdfId);
};

#endif
