#ifndef NPC_REACTION_H_
#define NPC_REACTION_H_ 1

#include "BaseBattleCollisionFilter.h"
#include "CharacterCollisionCollector.h"
#include "ReusableBattleContainers.h"
#include "joltc_export.h"

#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <map>
#include <atomic>

using namespace jtshared;
using namespace JPH;

extern JOLTC_EXPORT std::atomic<int32_t> gNpcReactionLiveCnt;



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

/*
A newly changed target lock is held for this many rdfs before another target switch is allowed. The reaction is
skipped while an NPC is turning, and BlackShooter2's vision cone follows the local "aiming_q"; without this hold a
stale aim on the other side can re-target the NPC on every half-turn. Dead/removed targets are never protected.
*/
const int LOCK_CHANGE_GRACE_RDF_CNT = 30;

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
    virtual void postStepDeriveNpcVisionReaction(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, ReusableHashMap<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, const NpcCharacterDownsync* nextSelfNpc, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const NpcGoal currNpcGoal, const uint64_t currNpcCachedCueCmd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, NpcGoal& outNextNpcGoal, uint64_t& outCmd, int& outLastFledRdfId);

    void extractKeyEntitiesInVision(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, ReusableHashMap<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const AABox* selfNpcAABB, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const AABox& visionAABB, const Vec3Arg& effVisionOffsetFromNpcChd, const Vec3Arg& visionNarrowPhaseInBaseOffset, const Vec3Arg& visionDirection, const Shape* effVisionShape, const Mat44& visionCOMTransform, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, uint64_t& outToHandleAllyUd, Vec3& outSelfNpcPositionDiffForAllyUd, uint64_t& outToHandleOppoChUd, Vec3& outSelfNpcPositionDiffForOppoChUd, uint64_t& outToHandleOppoBlUd, Vec3& outSelfNpcPositionDiffForOppoBlUd, uint64_t& outToHandleMvBlockerUd, BodyID& outToHandleMvBlockerBodyID, GapToJump& outCurrGapToJump, GapToJump& outMinGapToJump, GapToJump& outCurrGroundMvTolerance);

    virtual int deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe);

    /* Called when the target lock is dropped, so a species that keeps an aim of its own can retire it. */
    virtual void onTargetLockReleased(CharacterDownsync* nextChd) const { }

    /*
    Reusable free-aim helper: latches "nextChd->aiming_q" toward the locked opponent's offset, clamped to a
    +/-45 degree elevation band and mirrored into the NPC's facing frame. Shared by BlackShooter2/DefenseTower1
    today; a new ranged species (e.g. FlyingDemon) reuses it instead of duplicating the quaternion math.
    */
    static void clampAimQAtTarget(const BaseBattleCollisionFilter* baseBattleFilter, CharacterDownsync* nextChd, const Vec3& currChdFacing, const Vec3& selfPositionDiffForOppoChUd);

    /*
    [LOCK CHANGE GRACE] While the incumbent lock is alive and was changed less than "LOCK_CHANGE_GRACE_RDF_CNT"
    rdfs ago, keep it as the effective opponent even if the vision pass currently selects another one. After the
    grace expires the normal vision selection is free to switch targets again. A dead/removed incumbent does not
    hold the lock. Kept stateless on the shared reaction object; the anchor lives in NpcCharacterDownsync.
    */
    static inline void applyLockChangeGrace(int currRdfId, const NpcCharacterDownsync* nextSelfNpc, const CharacterDownsync& currChd, const BaseBattleCollisionFilter* baseBattleFilter, const BodyInterface* biNoLock, const Vec3& selfPosition, uint64_t& ioToHandleOppoChUd, Vec3& ioDiffForOppoChUd) {
        const uint64_t incumbentUd = currChd.locking_on_ud();
        const int lastChangedRdfId = nextSelfNpc->last_lock_changed_rdf_id();
        if (0 == incumbentUd || 0 >= lastChangedRdfId || currRdfId >= lastChangedRdfId + LOCK_CHANGE_GRACE_RDF_CNT) {
            return;
        }
        const uint64_t incumbentUdt = BaseBattleCollisionFilter::getUDT(incumbentUd);
        if (UDT_PLAYER != incumbentUdt && UDT_NPC != incumbentUdt) {
            return;
        }
        const CharacterDownsync* incumbentChd = baseBattleFilter->immutableCurrChdPtrFromUd(incumbentUdt, incumbentUd);
        if (nullptr == incumbentChd || 0 >= incumbentChd->hp() || CharacterState::Dying == incumbentChd->ch_state()) {
            return;
        }
        const RVec3 incumbentPos = baseBattleFilter->getColliderPositionByUd(incumbentUd, biNoLock);
        if (incumbentPos.IsNaN()) {
            return;
        }
        ioToHandleOppoChUd = incumbentUd;
        ioDiffForOppoChUd = incumbentPos - selfPosition;
    }

    // Some species can see through slip-jumpable platforms even though those platforms still block movement.
    virtual bool shouldIgnoreSlipJumpablePlatformsInVision(const uint32_t speciesId) const { return false; }

    virtual int deriveReactionAgainstGroundAndMvBlocker(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, const BodyInterface* biNoLock, const CH_COLLIDER_T* selfNpcCollider, const AABox* selfNpcAABB, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const NpcGoal inNpcGoal, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const AABox& visionAABB, const Vec3Arg& visionNarrowPhaseInBaseOffset, const Vec3& visionDirection, const BodyID& toHandleMvBlockerBodyID, const uint64_t toHandleMvBlockerUd, const GapToJump& currGapToJump, const GapToJump& minGapToJump, const GapToJump& currGroundMvTolerance, const int visionReactionByFar, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, const bool opponentBehindMe, const bool opponentAboveMe, const bool opponentIsAttacking, const bool opponentIsFacingMe, const bool temptingToMove, const bool inFleeingGracePeriod);

    virtual int deriveReactionAgainstMvBlockerAfterApproximation(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const bool cvSupported, const bool canJumpWithinInertia, const bool isMinGapJumpable, const bool isCurrGapJumpable, const bool currGroundCanHoldMeIfWalkOn, const bool toHandleMvBlockerCanHoldMeIfWalkOn, const float currGapToJumpVisionAlignment, const bool temptingToMove, const bool inFleeingGracePeriod, const int visionReactionByFar);

    bool isGapJumpable(const float gravityMagnitude, const float forwardDistanceAbs, const float jumpingAxisDistance, const float forwardSpeed, const float chJumpAccSeconds, const float chJumpInitSpeed, const float extraAccendingY);

    // Same single-candidate pattern as toHandleOppoChUd: extractKeyEntitiesInVision evaluates each vision
    // hit as it arrives and keeps only the best-aligned qualifying hostile bullet. Species reactions can
    // opt into which vision bullets qualify without allocating a per-NPC vector or rescanning the map.
    // Reaction objects are shared per-species globals, so the results live in the owning battle's per-NPC
    // transient state ("NpcVisionBulletResult") rather than on this object.
    virtual bool isVisionOppoBulletCounterCandidate(const Bullet& bl, const CharacterDownsync& currChd) const { return true; }

    // A second, broader in-vision bullet hook for species that react to a hostile bullet's mere presence in
    // the vision shape: no approach-direction or target-lock precondition is applied by the base class.
    virtual bool isVisionOppoAnyBulletCandidate(const Bullet& bl, const CharacterDownsync& currChd) const { return false; }
};

/*
Aggregates one NPC vision pass: each shape-query hit is evaluated as it arrives and only the best-aligned
candidate per category is kept. The reaction object is shared per species, so per-pass outputs stay in the
battle's transient state; "self" only supplies the species' bullet-candidate hooks, which
"reportOppoBulletCandidates" can turn off for passes that do not consume the two candidate UDs. Bullets are still
evaluated by the "UDT_BL" branch either way; only those two extra outputs are skipped.
*/
class BaseNpcVisionHitAggregator final : public CollideShapeCollector {
public:
    int currRdfId;
    Vec3 mvIntentionNorm;
    Vec3 antiGravityNorm;
    ReusableHashMap<uint64_t, const Bullet*>* currBulletsMapPtr;
    const BodyInterface* biNoLock;
    const NarrowPhaseQuery* narrowPhaseQuery;
    const BaseBattleCollisionFilter* baseBattleFilter;
    const CharacterDownsync* currChdPtr;
    CharacterDownsync* nextChd;
    const AABox* selfAABB;
    BodyID selfBodyID;
    uint64_t selfUd;
    bool currIsFlying;
    Vec3 visionNarrowPhaseInBaseOffset;
    Vec3 effVisionOffsetFromNpcChd;
    Vec3 visionDirection;
    float selfAABBMvIntentionAlignmentMax;
    float selfAABBMvIntentionAlignmentMin;
    float selfAABBAntiGAlignmentMax;
    float selfAABBAntiGAlignmentMin;
    float selfAABBVisionAlignmentMax;
    float selfAABBVisionAlignmentMin;
    float groundAABBMvIntentionAlignmentMax;
    float groundAABBMvIntentionAlignmentMin;
    float groundAABBAntiGAlignmentMax;
    float groundAABBAntiGAlignmentMin;
    float groundAABBVisionAlignmentMax;
    float groundAABBVisionAlignmentMin;
    Vec3 lhsPos;
    Vec3 lhsCOMPos;
    BodyID groundBodyID;
    float bestVisionAlignmentForOppo = FLT_MAX;
    float bestVisionAlignmentForAlly = FLT_MAX;
    float bestVisionAlignmentForMvBlocker = FLT_MAX;
    bool foundSameLockedUd = false;
    uint64_t* pOutToHandleAllyUd = nullptr;
    Vec3* pOutselfPositionDiffForAllyUd = nullptr;
    uint64_t* pOutToHandleOppoChUd = nullptr;
    Vec3* pOutSelfPositionDiffForOppoChUd = nullptr;
    uint64_t* pOutToHandleOppoBlUd = nullptr;
    Vec3* pOutSelfPositionDiffForOppoBlUd = nullptr;
    uint64_t* pOutToHandleMvBlockerUd = nullptr;
    BodyID* pOutToHandleMvBlockerBodyID = nullptr;
    GapToJump* pOutCurrGapToJump = nullptr;
    GapToJump* pOutMinGapToJump = nullptr;
    GapToJump* pOutCurrGroundMvTolerance = nullptr;
    bool anyHit = false;
    const BaseNpcReaction* self = nullptr;
    uint64_t* visionOppoBulletUdPtr = nullptr;
    float bestVisionAlignmentForOppoBullet = FLT_MAX;
    uint64_t* visionOppoAnyBulletUdPtr = nullptr;
    float bestVisionAlignmentForOppoAnyBullet = FLT_MAX;
    bool ignoreSlipJumpablePlatforms = false;
    bool reportOppoBulletCandidates = true;

    void AddHit(const ResultType& inResult) override {
        anyHit = true;
        uint64_t& outToHandleAllyUd = *pOutToHandleAllyUd;
        Vec3& outselfPositionDiffForAllyUd = *pOutselfPositionDiffForAllyUd;
        uint64_t& outToHandleOppoChUd = *pOutToHandleOppoChUd;
        Vec3& outSelfPositionDiffForOppoChUd = *pOutSelfPositionDiffForOppoChUd;
        uint64_t& outToHandleOppoBlUd = *pOutToHandleOppoBlUd;
        Vec3& outSelfPositionDiffForOppoBlUd = *pOutSelfPositionDiffForOppoBlUd;
        uint64_t& outToHandleMvBlockerUd = *pOutToHandleMvBlockerUd;
        BodyID& outToHandleMvBlockerBodyID = *pOutToHandleMvBlockerBodyID;
        GapToJump& outCurrGapToJump = *pOutCurrGapToJump;
        GapToJump& outMinGapToJump = *pOutMinGapToJump;
        GapToJump& outCurrGroundMvTolerance = *pOutCurrGroundMvTolerance;
        const CharacterDownsync& currChd = *currChdPtr;
        ReusableHashMap<uint64_t, const Bullet*>& currBulletsMap = *currBulletsMapPtr;
    const BodyID rhsBodyID = inResult.mBodyID2;
    float rhsVisionAlignmentFromNpcChdPosition = visionDirection.Dot(inResult.mContactPointOn1 + effVisionOffsetFromNpcChd);
    if (!rhsBodyID.IsInvalid() && rhsBodyID == groundBodyID) {
        // [WARNING] When "groundBody" is of complicated shape, it's too inefficient to traverse all its vertices and find the largest projected value on "visionDirection", instead we can just allow "groundBody" to collide with "effVisionShape" and use the immediately visible distance as "currGroundMvTolerance" to roughly decide whether or not we can move on.
        outCurrGroundMvTolerance.set_vision_alignment(rhsVisionAlignmentFromNpcChdPosition);
        return;
        // [WARNING] Intentionally NOT proceeding from here even if the "rhsBodyID" refers to an opponent character or bullet.
    }

    const TransformedShape& rhsTransformedShape = biNoLock->GetTransformedShape(rhsBodyID);
    const AABox& rhsAABB = rhsTransformedShape.GetWorldSpaceBounds();
    const uint64_t udRhs = biNoLock->GetUserData(rhsBodyID);
    const uint64_t udtRhs = BaseBattleCollisionFilter::getUDT(udRhs);

    switch (udtRhs) {
    case UDT_PLAYER:
    case UDT_NPC: {
        if (foundSameLockedUd) {
            return;
        }
        BlackShooter2VisionRayCastBodyFilter visionRayCastBodyFilter(currRdfId, selfAABB, ((const CharacterDownsync*)&currChd), (const CharacterDownsync*)nextChd, selfBodyID, selfUd, UDT_NPC, baseBattleFilter, ignoreSlipJumpablePlatforms);
        RRayCast ray(visionNarrowPhaseInBaseOffset, inResult.mContactPointOn1);
        bool rayTestPassed = false;
        RayCastResult rcResult;
        narrowPhaseQuery->CastRay(ray, rcResult, {}, {}, visionRayCastBodyFilter); // [REMINDER] "RayCast direction" MUST come with a magnitude, i.e. DON'T just use a normalized vector!
        if (!rcResult.mBodyID.IsInvalid() && rcResult.mBodyID != rhsBodyID) {
            // If blocked by others.
            return;
        }
        const CharacterDownsync* rhsCurrChd = baseBattleFilter->immutableCurrChdPtrFromUd(udtRhs, udRhs);
        if (nullptr == rhsCurrChd) {
            return;
        }
        auto& rhsCc = globalConfigConsts->character_configs().at(rhsCurrChd->species_id());
        const Vec3 rhsPos = biNoLock->GetPosition(rhsBodyID);
        const Vec3 rhsCOMPos = biNoLock->GetCenterOfMassPosition(rhsBodyID);
        Vec3 selfPositionDiff = (rhsPos - lhsPos);
        if (currIsFlying) {
            selfPositionDiff = (rhsCOMPos - lhsCOMPos);
            if (fabs(selfPositionDiff.GetY()) < 0.3f * rhsCc.capsule_half_height()) {
                selfPositionDiff.SetY(0.f);
            }
        }
        if (rhsCurrChd->bullet_team_id() != currChd.bullet_team_id()) {
            if (currChd.locking_on_ud() == udRhs) {
                // [REMINDER] Lock on the same opponent whenever possible.
                foundSameLockedUd = true;
            } else {
                if (rhsVisionAlignmentFromNpcChdPosition >= bestVisionAlignmentForOppo) {
                    return;
                }
                bestVisionAlignmentForOppo = rhsVisionAlignmentFromNpcChdPosition;
            }

            outToHandleOppoChUd = udRhs;
            outToHandleOppoBlUd = 0;
            outSelfPositionDiffForOppoChUd = selfPositionDiff;
            outSelfPositionDiffForOppoBlUd = Vec3::sZero();
        } else {
            if (rhsVisionAlignmentFromNpcChdPosition >= bestVisionAlignmentForAlly) {
                return;
            }

            bestVisionAlignmentForAlly = rhsVisionAlignmentFromNpcChdPosition;
            outToHandleAllyUd = udRhs;
            outselfPositionDiffForAllyUd = selfPositionDiff;
        }
        break;
    }
    case UDT_BL: {
        auto itCurrBlMap = currBulletsMap.find(udRhs);
        JPH_ASSERT(itCurrBlMap != currBulletsMap.end());
        if (itCurrBlMap == currBulletsMap.end()) {
            return;
        }
        const Bullet* rhsCurrBl = itCurrBlMap->second;
        if (reportOppoBulletCandidates) {
            uint64_t& visionOppoBulletUd = *visionOppoBulletUdPtr;
            uint64_t& visionOppoAnyBulletUd = *visionOppoAnyBulletUdPtr;
            if (rhsCurrBl->team_id() != currChd.bullet_team_id()
                && self->isVisionOppoBulletCounterCandidate(*rhsCurrBl, currChd)
                && rhsVisionAlignmentFromNpcChdPosition < bestVisionAlignmentForOppoBullet) {
                bestVisionAlignmentForOppoBullet = rhsVisionAlignmentFromNpcChdPosition;
                visionOppoBulletUd = udRhs;
            }
            if (rhsCurrBl->team_id() != currChd.bullet_team_id()
                && self->isVisionOppoAnyBulletCandidate(*rhsCurrBl, currChd)
                && rhsVisionAlignmentFromNpcChdPosition < bestVisionAlignmentForOppoAnyBullet) {
                bestVisionAlignmentForOppoAnyBullet = rhsVisionAlignmentFromNpcChdPosition;
                visionOppoAnyBulletUd = udRhs;
            }
        }
        if (foundSameLockedUd) {
            return;
        }
        const Vec3 rhsPos = biNoLock->GetPosition(rhsBodyID);
        const Vec3 rhsCOMPos = biNoLock->GetCenterOfMassPosition(rhsBodyID);
        const Vec3 selfPositionDiff = currIsFlying ? (rhsCOMPos - lhsCOMPos) : (rhsPos - lhsPos);
        if (rhsCurrBl->team_id() != currChd.bullet_team_id()) {
            Vec3 rhsCurrBlFacing = Quat(rhsCurrBl->q_x(), rhsCurrBl->q_y(), rhsCurrBl->q_z(), rhsCurrBl->q_w())*Vec3::sAxisX();
            if (0 <= selfPositionDiff.Dot(rhsCurrBlFacing)) {
                return; // seemingly not offensive
            }

            if (rhsVisionAlignmentFromNpcChdPosition > bestVisionAlignmentForOppo) {
                return;
            }

            bestVisionAlignmentForOppo = rhsVisionAlignmentFromNpcChdPosition;
            outToHandleOppoChUd = 0;
            outToHandleOppoBlUd = udRhs;
            outSelfPositionDiffForOppoChUd = Vec3::sZero();
            outSelfPositionDiffForOppoBlUd = selfPositionDiff;
        } else {
            // [TODO] Handling of "for ally bullets"
        }
        break;
    }
    case UDT_TRAP:
    case UDT_OBSTACLE: {
        bool isGround = (udRhs == nextChd->ground_ud());
        if (isGround) {
            return;
        }

        bool isAlongForwardMv = (0 < rhsVisionAlignmentFromNpcChdPosition);

        if (!isAlongForwardMv) {
            // Not a "movement blocker candidate"
#ifndef  NDEBUG
            /*
            if (globalPrimitiveConsts->ch_species().bat1() == currChd.species_id() && InAirIdle1NoJump != currChd.ch_state()) {
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", (selfUd=" << selfUd << ", udRhs=" << udRhs << "), pos=(" << currChd.x() << ", " << currChd.y() << "), vel=(" << currChd.vel_x() << ", " << currChd.vel_y() << "), skipping because NOT isAlongForwardMv, rhsVisionAlignmentFromNpcChdPosition=" << rhsVisionAlignmentFromNpcChdPosition << "." << std::endl;
                Debug::Log(oss.str(), DColor::Yellow);
            }
            */
#endif // ! NDEBUG
            return;
        }

        float rhsAABBMvIntentionAlignmentMax = rhsAABB.mMax.Dot(mvIntentionNorm);
        float rhsAABBMvIntentionAlignmentMin = rhsAABB.mMin.Dot(mvIntentionNorm);
        if (rhsAABBMvIntentionAlignmentMax < rhsAABBMvIntentionAlignmentMin) {
            std::swap(rhsAABBMvIntentionAlignmentMax, rhsAABBMvIntentionAlignmentMin);
        }

        float rhsAABBAntiGAlignmentMax = rhsAABB.mMax.Dot(antiGravityNorm);
        float rhsAABBAntiGAlignmentMin = rhsAABB.mMin.Dot(antiGravityNorm);
        if (rhsAABBAntiGAlignmentMax < rhsAABBAntiGAlignmentMin) {
            std::swap(rhsAABBAntiGAlignmentMax, rhsAABBAntiGAlignmentMin);
        }

        float rhsAABBVisionAlignmentMax = rhsAABB.mMax.Dot(visionDirection);
        float rhsAABBVisionAlignmentMin = rhsAABB.mMin.Dot(visionDirection);
        if (rhsAABBVisionAlignmentMax < rhsAABBVisionAlignmentMin) {
            std::swap(rhsAABBVisionAlignmentMax, rhsAABBVisionAlignmentMin);
        }

        bool holdableBothForwardAndBackward = (rhsAABBVisionAlignmentMax >= selfAABBVisionAlignmentMax && rhsAABBVisionAlignmentMin <= selfAABBVisionAlignmentMin);
        bool strictlyUp = (rhsAABBAntiGAlignmentMin + globalPrimitiveConsts->collision_tolerance() >= selfAABBAntiGAlignmentMax); // the bottom of rhs is higher than self top
        bool strictlyDown = (rhsAABBAntiGAlignmentMax <= selfAABBAntiGAlignmentMin + globalPrimitiveConsts->collision_tolerance()); // the top of rhs is lower than self bottom
        if (holdableBothForwardAndBackward && (!strictlyUp && !strictlyDown)) {
            strictlyUp = (rhsAABBAntiGAlignmentMax >= selfAABBAntiGAlignmentMax);
            if (!strictlyUp) {
                strictlyDown = true;
            }
        }

        bool strictlyRight = (rhsAABBMvIntentionAlignmentMin + globalPrimitiveConsts->collision_tolerance() >= selfAABBMvIntentionAlignmentMax);
        bool strictlyLeft = (rhsAABBMvIntentionAlignmentMax <= selfAABBMvIntentionAlignmentMin + globalPrimitiveConsts->collision_tolerance());
        bool holdableBothUpwardAndDownward = (rhsAABBAntiGAlignmentMax >= selfAABBAntiGAlignmentMax && rhsAABBAntiGAlignmentMin <= selfAABBAntiGAlignmentMin);
        if (holdableBothUpwardAndDownward && (!strictlyRight && !strictlyLeft)) {
            strictlyRight = (rhsAABBMvIntentionAlignmentMax >= selfAABBMvIntentionAlignmentMax);
            if (!strictlyRight) {
                strictlyLeft = true;
            }
        }

        if (0 > mvIntentionNorm.GetX()) {
            std::swap(strictlyLeft, strictlyRight);
        }
        if (0 > mvIntentionNorm.GetY()) {
            std::swap(strictlyUp, strictlyDown);
        }

        if (!currIsFlying) {
            if (strictlyUp && holdableBothForwardAndBackward) {
                // Not a "movement blocker candidate"
                return;
            }
        } else {
            // For a flying NPC, "strictlyUp" might be a valid "movement blocker candidate"
            if ((strictlyUp || strictlyDown) && holdableBothForwardAndBackward) {
                rhsVisionAlignmentFromNpcChdPosition = FLT_MAX * 0.5;
            }
        }

        bool compositingGap = false;
        if (currIsFlying) {
            // For composite gap
            if (0 == outMinGapToJump.vision_alignment() && (strictlyRight || strictlyLeft)) {
                rhsVisionAlignmentFromNpcChdPosition = bestVisionAlignmentForMvBlocker;
                compositingGap = true;
            } else if (0 == outMinGapToJump.anti_gravity_alignment() && (strictlyUp || strictlyDown)) {
                rhsVisionAlignmentFromNpcChdPosition = bestVisionAlignmentForMvBlocker;
                compositingGap = true;
            }
        }

        if (rhsVisionAlignmentFromNpcChdPosition > bestVisionAlignmentForMvBlocker) {
            if (!compositingGap) {
                return;
            }
        }

        bool rayTestPassed = false, rayTestCanIgnoreground = false;

        if (!currIsFlying) {
            rayTestCanIgnoreground = (rhsAABBVisionAlignmentMax > groundAABBVisionAlignmentMax) && (rhsAABBAntiGAlignmentMax <= groundAABBAntiGAlignmentMin);
        } else {
            rayTestCanIgnoreground = true;
        }

        BlackShooter2VisionBlockerRayCastBodyFilter visionRayCastBodyFilter(selfBodyID, baseBattleFilter, ignoreSlipJumpablePlatforms);
        RRayCast ray(visionNarrowPhaseInBaseOffset, inResult.mContactPointOn1);
        RayCastResult rcResult;
        narrowPhaseQuery->CastRay(ray, rcResult, {}, {}, visionRayCastBodyFilter); // [REMINDER] "RayCast direction" MUST come with a magnitude, i.e. DON'T just use a normalized vector!
        if (!rcResult.mBodyID.IsInvalid() && rcResult.mBodyID != rhsBodyID) {
            if (!rayTestCanIgnoreground && rcResult.mBodyID == groundBodyID) {
                /*
                // [REMINDER] If "groundBodyID" has too much overlapping volume with "rhsBodyID" (which ideally it shouldn't have any), then "rhsBodyID" might fail this RayCast test.
#ifndef NDEBUG
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", selfUd=" << selfUd << " has visionAABB=(minX=" << visionAABB.mMin.GetX() << ", maxX=" << visionAABB.mMax.GetX() << ", minY=" << visionAABB.mMin.GetY() << ", maxY=" << visionAABB.mMax.GetY() << "), curr_ch_state=" << currChd.ch_state() << ", curr_frames_in_ch_state=" << currChd.frames_in_ch_state() << ", cvSupported=" << cvSupported << ", vision hit rhsBodyID=" << rhsBodyID.GetIndexAndSequenceNumber() << " is invalid due to being blocked by rcResult.mBodyID=" << rcResult.mBodyID.GetIndexAndSequenceNumber();
                Debug::Log(oss.str(), DColor::Orange);
#endif
            */
                return;
            }
        }

        bestVisionAlignmentForMvBlocker = rhsVisionAlignmentFromNpcChdPosition;
        outToHandleMvBlockerUd = udRhs;
        outToHandleMvBlockerBodyID = rhsBodyID;

        if (currIsFlying) {
            bool rhsOnTop = (rhsAABBAntiGAlignmentMax > selfAABBAntiGAlignmentMax);

            if (strictlyUp || strictlyDown) {
                if (!compositingGap) {
                    outCurrGapToJump.set_vision_alignment(0); // To avoid unexpected "hasEffectiveMvBlocker"
                }
                outCurrGapToJump.set_anti_gravity_alignment(rhsOnTop ? (rhsAABBAntiGAlignmentMin - selfAABBAntiGAlignmentMax) : (selfAABBAntiGAlignmentMin - rhsAABBAntiGAlignmentMax));
                if (!compositingGap) {
                    outMinGapToJump.set_vision_alignment(outCurrGapToJump.vision_alignment());
                }
                outMinGapToJump.set_anti_gravity_alignment(strictlyUp ? +1.0f : -1.0f);
            } else if (strictlyRight || strictlyLeft) {
                outCurrGapToJump.set_vision_alignment(rhsAABBVisionAlignmentMin - (selfAABBVisionAlignmentMax + globalPrimitiveConsts->collision_tolerance()));
                if (!compositingGap) {
                    outCurrGapToJump.set_anti_gravity_alignment(0); // To avoid unexpected "hasEffectiveMvBlocker"
                }

                outMinGapToJump.set_vision_alignment(strictlyRight ? +1.0f : -1.0f);
                if (!compositingGap) {
                    outMinGapToJump.set_anti_gravity_alignment(outCurrGapToJump.anti_gravity_alignment());
                }
            } else {
                outCurrGapToJump.set_vision_alignment(rhsAABBVisionAlignmentMin - (selfAABBVisionAlignmentMax + globalPrimitiveConsts->collision_tolerance()));
                outCurrGapToJump.set_anti_gravity_alignment(rhsOnTop ? (rhsAABBAntiGAlignmentMin - selfAABBAntiGAlignmentMax) : (selfAABBAntiGAlignmentMin - rhsAABBAntiGAlignmentMax));

                outMinGapToJump.set_vision_alignment(outCurrGapToJump.vision_alignment());
                outMinGapToJump.set_anti_gravity_alignment(outCurrGapToJump.anti_gravity_alignment());
            }

#ifndef  NDEBUG
            /*
            if (globalPrimitiveConsts->ch_species().bat1() == currChd.species_id() && InAirIdle1NoJump != currChd.ch_state()) {
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", (selfUd=" << selfUd << ", udRhs=" << udRhs << ", compositingGap=" << compositingGap << "), pos=(" << currChd.x() << ", " << currChd.y() << "), vel=(" << currChd.vel_x() << ", " << currChd.vel_y() << "), setting outCurrGapToJump=(" << outCurrGapToJump.vision_alignment() << ", " << outCurrGapToJump.anti_gravity_alignment() << ") by (strictlyUp=" << strictlyUp << ", strictlyDown=" << strictlyDown << ", strictlyRight=" << strictlyRight << ", strictlyLeft=" << strictlyLeft << ", holdableBothForwardAndBackward=" << holdableBothForwardAndBackward << ", holdableBothUpwardAndDownward=" << holdableBothUpwardAndDownward << "), (selfAABBAntiGAlignmentMin=" << selfAABBAntiGAlignmentMin << ", selfAABBAntiGAlignmentMax=" << selfAABBAntiGAlignmentMax << "), (rhsAABBAntiGAlignmentMin=" << rhsAABBAntiGAlignmentMin << ", rhsAABBAntiGAlignmentMax=" << rhsAABBAntiGAlignmentMax << "), (selfAABBMvIntentionAlignmentMin=" << selfAABBMvIntentionAlignmentMin << ", selfAABBMvIntentionAlignmentMax=" << selfAABBMvIntentionAlignmentMax << "), (rhsAABBMvIntentionAlignmentMin=" << rhsAABBMvIntentionAlignmentMin << ", rhsAABBMvIntentionAlignmentMax=" << rhsAABBMvIntentionAlignmentMax << "), mvIntentionNorm=(" << mvIntentionNorm.GetX() << ", " << mvIntentionNorm.GetY() << "), (selfAABBVisionAlignmentMin=" << selfAABBVisionAlignmentMin << ", selfAABBVisionAlignmentMax=" << selfAABBVisionAlignmentMax << "), (rhsAABBVisionAlignmentMin=" << rhsAABBVisionAlignmentMin << ", rhsAABBVisionAlignmentMax=" << rhsAABBVisionAlignmentMax << "), visionDirection=(" << visionDirection.GetX() << ", " << visionDirection.GetY() << "), currChS=" << currChd.ch_state() << ", currFc=" << currChd.frames_in_ch_state() << ", cvSupported=" << cvSupported << ", groundBodyUd=" << currChd.ground_ud() << ", bestVisionAlignmentForMvBlocker=" << bestVisionAlignmentForMvBlocker << "." << std::endl;
                Debug::Log(oss.str(), DColor::Orange);
            }
            */
#endif // ! NDEBUG
        } else {
            // Calc "outCurrGapToJump", if "true == currIsFlying", these "xxxGapToJump" variables still provide useful information about the gaps.
            outCurrGapToJump.set_vision_alignment(rhsAABBVisionAlignmentMin - selfAABBVisionAlignmentMax);
            outCurrGapToJump.set_anti_gravity_alignment(rhsAABBMvIntentionAlignmentMax - selfAABBMvIntentionAlignmentMin);

            if (!groundBodyID.IsInvalid()) {
                // Calc "minGapToJump"
                outMinGapToJump.set_vision_alignment(rhsAABBVisionAlignmentMin - groundAABBVisionAlignmentMax);
                outMinGapToJump.set_anti_gravity_alignment(rhsAABBMvIntentionAlignmentMax - groundAABBMvIntentionAlignmentMax);
            }
        }

        break;
    }
    default:
        break;
    }
    }
};

#endif
