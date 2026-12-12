#ifndef NPC_REACTION_H_
#define NPC_REACTION_H_ 1

#include "BaseBattleCollisionFilter.h"
#include "joltc_export.h"

#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <cstdint>
#include <map>
#include <atomic>

using namespace jtshared;
using namespace JPH;

extern JOLTC_EXPORT std::atomic<int32_t> gNpcReactionLiveCnt;

using VISION_HIT_COLLECTOR_T = AllHitCollisionCollector<CollideShapeCollector>;

const int TARGET_CH_REACTION_UNCHANGED = 0;
const int TARGET_CH_REACTION_USE_MELEE = 1;
const int TARGET_CH_REACTION_USE_DRAGONPUNCH = 2;
const int TARGET_CH_REACTION_USE_FIREBALL = 3;
const int TARGET_CH_REACTION_FOLLOW = 4;
const int TARGET_CH_REACTION_USE_SLOT_C = 5;
const int TARGET_CH_REACTION_NOT_ENOUGH_MP = 6;
const int TARGET_CH_REACTION_FLEE_OPPO = 7;
const int TARGET_CH_REACTION_DEF1 = 8;
const int TARGET_CH_REACTION_STOP_BY_MV_BLOCKER = 9;

const int TARGET_CH_REACTION_JUMP_TOWARDS_CH = 10;
const int TARGET_CH_REACTION_JUMP_TOWARDS_MV_BLOCKER = 11;
const int TARGET_CH_REACTION_SLIP_JUMP_TOWARDS_CH = 12;
const int TARGET_CH_REACTION_WALK_ALONG = 13;
const int TARGET_CH_REACTION_TURNAROUND_MV_BLOCKER = 14;

const int TARGET_CH_REACTION_STOP_BY_PATROL_CUE_ENTER = 15;
const int TARGET_CH_REACTION_STOP_BY_PATROL_CUE_CAPTURED = 16;

const int TARGET_CH_REACTION_HUNTING_LOSS = 17;

const int NPC_DEF1_MIN_HOLDING_RDF_CNT = 90;

const int VISION_SEARCH_RDF_RANDOMIZE_MASK = (1 << 4) + (1 << 3) + (1 << 1);

const float OPPO_DX_OFFSET = 10.0f; 
const float TURNAROUND_FROM_MV_BLOCKER_DX_THRESHOLD = 24.0f;

/*
[WARNING] The default implementation DOESN'T take into consideration flying/flyable-on-ground NPCs!
*/
class BaseNpcReaction {
public:
    BaseNpcReaction() {
        ++gNpcReactionLiveCnt;
    }

    virtual ~BaseNpcReaction() {
        --gNpcReactionLiveCnt;
    }

    /*
    [WARNING] Intentionally NOT using "const NpcCharacterDownsync& currNpc" or "NpcCharacterDownsync* nextNpc" in parameters, because I want this class to be also reusable by "PlayerCharacterDownsync" for mocking Player inputs in an online arena when real-player-matching is difficult.
    */
    virtual void postStepDeriveNpcVisionReaction(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, std::unordered_map<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, const NpcCharacterDownsync* nextSelfNpc, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const NpcGoal currNpcGoal, const uint64_t currNpcCachedCueCmd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, NpcGoal& outNextNpcGoal, uint64_t& outCmd, int& outLastFledRdfId);

    void extractKeyEntitiesInVision(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, std::unordered_map<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const AABox* selfNpcAABB, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const AABox& visionAABB, const Vec3Arg& effVisionOffsetFromNpcChd, const Vec3Arg& visionNarrowPhaseInBaseOffset, const Vec3Arg& visionDirection, const VISION_HIT_COLLECTOR_T& visionCastResultCollector, uint64_t& outToHandleAllyUd, Vec3& outSelfNpcPositionDiffForAllyUd, uint64_t& outToHandleOppoChUd, Vec3& outSelfNpcPositionDiffForOppoChUd, uint64_t& outToHandleOppoBlUd, Vec3& outSelfNpcPositionDiffForOppoBlUd, uint64_t& outToHandleMvBlockerUd, BodyID& outToHandleMvBlockerBodyID, GapToJump& outCurrGapToJump, GapToJump& outMinGapToJump, GapToJump& outCurrGroundMvTolerance);

    virtual int deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe);

    /*
    Whether a shot this character already committed is still pending (i.e. exists but has not been launched), which has
    to hold the target lock even though "frames_to_recover" no longer does. Only species that fire aimed rounds have any
    notion of this, so the base answer is "no".
    */
    virtual bool holdsCommittedShot(const BaseBattleCollisionFilter* baseBattleFilter, const CharacterConfig* cc, const CharacterDownsync& currChd) const { return false; }

    /* Called when the target lock is dropped, so a species that keeps an aim of its own can retire it. */
    virtual void onTargetLockReleased(CharacterDownsync* nextChd) const { }

    virtual int deriveReactionAgainstGroundAndMvBlocker(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, const BodyInterface* biNoLock, const CH_COLLIDER_T* selfNpcCollider, const AABox* selfNpcAABB, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const NpcGoal inNpcGoal, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const AABox& visionAABB, const Vec3Arg& visionNarrowPhaseInBaseOffset, const Vec3& visionDirection, const BodyID& toHandleMvBlockerBodyID, const uint64_t toHandleMvBlockerUd, const GapToJump& currGapToJump, const GapToJump& minGapToJump, const GapToJump& currGroundMvTolerance, const int visionReactionByFar, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, const bool opponentBehindMe, const bool opponentAboveMe, const bool opponentIsAttacking, const bool opponentIsFacingMe, const bool temptingToMove, const bool inFleeingGracePeriod);

    virtual int deriveReactionAgainstMvBlockerAfterApproximation(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const bool cvSupported, const bool canJumpWithinInertia, const bool isMinGapJumpable, const bool isCurrGapJumpable, const bool currGroundCanHoldMeIfWalkOn, const bool toHandleMvBlockerCanHoldMeIfWalkOn, const float currGapToJumpVisionAlignment, const bool temptingToMove, const bool inFleeingGracePeriod, const int visionReactionByFar);

    bool isGapJumpable(const float gravityMagnitude, const float forwardDistanceAbs, const float jumpingAxisDistance, const float forwardSpeed, const float chJumpAccSeconds, const float chJumpInitSpeed, const float extraAccendingY);
};

#endif
