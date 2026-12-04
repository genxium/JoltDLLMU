#include "GolemNpcReaction.h"

int GolemNpcReaction::deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe) {
    int ret = BaseNpcReaction::deriveNpcVisionReactionAgainstOppoChUd(rdfId, baseBattleFilter, selfNpcCollider, selfNpcBodyID, selfNpcUd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionDirection, toHandleOppoChUd, selfNpcPositionDiffForOppoChUd, outOpponentBehindMe, outOpponentAboveMe, outOpponentIsAttacking, outOpponentIsFacingMe);

    // The base compares "capsule_half_height" with the opponent's y-diff, which misfires on the Golem's tall compound
    // body; the caller then vetoes hunting through a jump check this character can never pass.
    outOpponentAboveMe = false;
    return ret;
}

int GolemNpcReaction::deriveReactionAgainstGroundAndMvBlocker(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, const BodyInterface* biNoLock, const CH_COLLIDER_T* selfNpcCollider, const AABox* selfNpcAABB, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const NpcGoal inNpcGoal, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const AABox& visionAABB, const Vec3Arg& visionNarrowPhaseInBaseOffset, const Vec3& visionDirection, const BodyID& toHandleMvBlockerBodyID, const uint64_t toHandleMvBlockerUd, const GapToJump& currGapToJump, const GapToJump& minGapToJump, const GapToJump& currGroundMvTolerance, const int visionReactionByFar, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, const bool opponentBehindMe, const bool opponentAboveMe, const bool opponentIsAttacking, const bool opponentIsFacingMe, const bool temptingToMove, const bool inFleeingGracePeriod) {
    // The base stops a jump-less character here and zeroes the command; the turnaround is handled in
    // "postStepDeriveNpcVisionReaction" instead.
    return TARGET_CH_REACTION_UNCHANGED;
}

int GolemNpcReaction::deriveReactionAgainstMvBlockerAfterApproximation(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const bool cvSupported, const bool canJumpWithinInertia, const bool isMinGapJumpable, const bool isCurrGapJumpable, const bool currGroundCanHoldMeIfWalkOn, const bool toHandleMvBlockerCanHoldMeIfWalkOn, const float currGapToJumpVisionAlignment, const bool temptingToMove, const bool inFleeingGracePeriod, const int visionReactionByFar) {
    return TARGET_CH_REACTION_UNCHANGED;
}

void GolemNpcReaction::postStepDeriveNpcVisionReaction(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, std::unordered_map<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, const NpcCharacterDownsync* nextSelfNpc, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const NpcGoal currNpcGoal, const uint64_t currNpcCachedCueCmd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, NpcGoal& outNextNpcGoal, uint64_t& outCmd, int& outLastFledRdfId) {
    BaseNpcReaction::postStepDeriveNpcVisionReaction(currRdfId, mvIntentionNorm, antiGravityNorm, gravityMagnitude, currBulletsMap, biNoLock, narrowPhaseQuery, baseBattleFilter, bplf, olf, nextSelfNpc, selfNpcCollider, selfNpcBodyID, selfNpcUd, currNpcGoal, currNpcCachedCueCmd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, outNextNpcGoal, outCmd, outLastFledRdfId);

    if (currIsFlying || 0 == walkingSet.count(nextChd->ch_state())) {
        return;
    }

    InputFrameDecoded decoded;
    BaseBattleCollisionFilter::decodeInput(outCmd, &decoded);
    const int dx = decoded.dx();
    if (0 == dx) {
        return;
    }

    // The base re-emits the cached command when the goal is plain "NIdle", so a lost target must be stopped here.
    if (NpcGoal::NIdle == outNextNpcGoal) {
        decoded.set_dx(0);
        decoded.set_dy(0);
        outCmd = BaseBattleCollisionFilter::encodeInput(decoded);
        return;
    }

    const int grace = globalPrimitiveConsts->default_fleeing_grace_period_rdf_cnt();
    const bool inGrace = (currRdfId < outLastFledRdfId + grace);
    if (inGrace) {
        // Only flip a direction the base re-derived this frame: flipping a re-emitted cue (patrol) inverts it every rdf.
        if (outCmd != currNpcCachedCueCmd) {
            decoded.set_dx(-dx);
            decoded.set_dy(0);
            outCmd = BaseBattleCollisionFilter::encodeInput(decoded);
        }
        return;
    }

    // Wall turnaround: a static wall leaves both the collider velocity and "vel_x" at zero, so the base sees no blocker;
    // here the command is still known, hence "command says walk but the body does not move".
    const float estDt = globalPrimitiveConsts->estimated_seconds_per_rdf();
    const float mvEps = 0.1f * cc->speed() * estDt;
    const float movedX = fabsf(nextChd->x() - currChd.x());
    const Vec3 chColliderVel = selfNpcCollider->GetLinearVelocity(false);
    const bool stuck = (movedX < mvEps) && (fabsf(chColliderVel.GetX()) < mvEps);
    if (stuck) {
        decoded.set_dx(-dx);
        decoded.set_dy(0);
        outCmd = BaseBattleCollisionFilter::encodeInput(decoded);
        outLastFledRdfId = currRdfId;
    }
}
