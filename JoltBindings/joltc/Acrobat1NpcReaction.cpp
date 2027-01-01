#include "Acrobat1NpcReaction.h"

void Acrobat1NpcReaction::postStepDeriveNpcVisionReaction(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, ReusableHashMap<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, const NpcCharacterDownsync* nextSelfNpc, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const NpcGoal currNpcGoal, const uint64_t currNpcCachedCueCmd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, NpcGoal& outNextNpcGoal, uint64_t& outCmd, int& outLastFledRdfId) {
    BlackShooter1NpcReaction::postStepDeriveNpcVisionReaction(currRdfId, mvIntentionNorm, antiGravityNorm, gravityMagnitude, currBulletsMap, biNoLock, narrowPhaseQuery, baseBattleFilter, bplf, olf, nextSelfNpc, selfNpcCollider, selfNpcBodyID, selfNpcUd, currNpcGoal, currNpcCachedCueCmd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, outNextNpcGoal, outCmd, outLastFledRdfId);

    // Leave air movement, hit-recovery and attack cues exactly as the BlackShooter1 reaction produced them.
    if (cvInAir || currIsFlying || currChd.omit_gravity() || cc->omit_gravity() || currChd.frames_to_recover() > 0) {
        return;
    }

    // While fleeing, "BaseNpcReaction" clears "locking_on_ud" as soon as the opponent is behind it and the fleeing
    // grace period is active. That is still a committed retreat, not idle time: keep the prance/hop overlay out of
    // the way until the grace period expires, otherwise it reverses the Acrobat's direction every prance phase.
    const int fleeingGraceRdfCnt = globalPrimitiveConsts->default_fleeing_grace_period_rdf_cnt();
    if (currRdfId < outLastFledRdfId + fleeingGraceRdfCnt) {
        return;
    }

    InputFrameDecoded decoded;
    BaseBattleCollisionFilter::decodeInput(outCmd, &decoded);
    const bool attacking = (0 != decoded.btn_b_level()) || (0 != decoded.btn_c_level()) || (0 != decoded.btn_e_level()) || (0 != decoded.btn_f_level());
    const bool lockedOn = (0 != nextChd->locking_on_ud());

    if (!lockedOn && !attacking) {
        // Prance: deterministic left/right alternation every 96 rdf (1.6 s at 60 fps), de-phased per NPC by UD parity.
        // Because the base leaves an idle NPC's cue at whatever was cached, direction must be written unconditionally
        // when unlocked, not only when the cached dx happens to be zero.
        const uint32_t phase = (static_cast<uint32_t>(currRdfId / 96) + static_cast<uint32_t>(selfNpcUd & 1u)) & 1u;
        decoded.set_dx(0u == phase ? 1 : -1);
        decoded.set_dy(0);
    }

    // Acrobatic hop: tap BtnA for 2 rdf on a per-NPC-shifted 64-rdf period while grounded and not attacking.
    if (cvSupported && !attacking && !inJumpStartupOrJustEnded && 0 == decoded.btn_a_level()) {
        const uint32_t hopPhase = (static_cast<uint32_t>(currRdfId) + static_cast<uint32_t>(selfNpcUd & 31u)) & 63u;
        if (hopPhase < 2u) {
            decoded.set_btn_a_level(1);
        }
    }

    outCmd = BaseBattleCollisionFilter::encodeInput(decoded);
}
