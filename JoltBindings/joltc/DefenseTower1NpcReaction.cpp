#include "DefenseTower1NpcReaction.h"
#include "BaseBattleCollisionFilter.h"

int DefenseTower1NpcReaction::deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe) {
    /*
    "BlackShooter2NpcReaction" indexes its "PatternB" trigger with "Map::at", which throws for a species whose
    trigger table lacks that key. The tower's binding is added by "PbCharactersOverride", so a config loaded from
    "ConfigConsts.pb" alone -- the CppTests -- reaches this reaction with an empty table. Stand the pass down
    instead of aborting the whole step.
    */
    const int encodedPattern = BaseBattleCollisionFilter::EncodePatternForInitSkill(globalPrimitiveConsts->pattern_b(), currEffInAir, false, false, false, false, false, false, false);
    if (0 == cc->init_skill_transit().count(encodedPattern)) {
        return TARGET_CH_REACTION_UNCHANGED;
    }

    int newVisionReaction = BlackShooter2NpcReaction::deriveNpcVisionReactionAgainstOppoChUd(rdfId, baseBattleFilter, selfNpcCollider, selfNpcBodyID, selfNpcUd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionDirection, toHandleOppoChUd, selfNpcPositionDiffForOppoChUd, outOpponentBehindMe, outOpponentAboveMe, outOpponentIsAttacking, outOpponentIsFacingMe);

    /*
    The parent answers "FOLLOW" for any opponent beyond melee reach, which the carrier turns into a walk toward
    the target. A tower must hold its ground, so that case becomes an attack -- except against an opponent
    behind it, where "FOLLOW" is what makes the parent turn around first.
    */
    if (TARGET_CH_REACTION_FOLLOW == newVisionReaction && !outOpponentBehindMe) {
        newVisionReaction = TARGET_CH_REACTION_USE_MELEE;
    }
    return newVisionReaction;
}

void DefenseTower1NpcReaction::postStepDeriveNpcVisionReaction(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, ReusableHashMap<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, const NpcCharacterDownsync* nextself, const CH_COLLIDER_T* selfCollider, const BodyID& selfBodyID, const uint64_t selfUd, const NpcGoal currNpcGoal, const uint64_t currNpcCachedCueCmd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, NpcGoal& outNextNpcGoal, uint64_t& outCmd, int& outLastFledRdfId) {
    BlackShooter2NpcReaction::postStepDeriveNpcVisionReaction(currRdfId, mvIntentionNorm, antiGravityNorm, gravityMagnitude, currBulletsMap, biNoLock, narrowPhaseQuery, baseBattleFilter, bplf, olf, nextself, selfCollider, selfBodyID, selfUd, currNpcGoal, currNpcCachedCueCmd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, outNextNpcGoal, outCmd, outLastFledRdfId);

    /*
    The parent's cue carries a walk toward the target (and a jump when it sees a jumpable movement blocker); a
    tower must stay put. Turning around is done directly on the facing quaternion instead, and the target-relative
    aim is rebuilt for the new facing so the latched world direction still points at the opponent.

    The emitter sits at the bound beam's fixed "hitbox_offset_y" rather than at the tower's feet, so BlackShooter2's
    base-to-base aim leaves a point-blank round horizontal and above a same-floor opponent's head. Aim from the
    emitter at the opponent's capsule centre with a quaternion; the tower is stationary, so it does not need the
    parent's +/-45-degree pitch clamp. BlackShooter2 keeps its clamp.
    */
    uint64_t faceUd = nextChd->locking_on_ud();
    if (0 == faceUd) faceUd = currChd.locking_on_ud();
    if (0 != faceUd && 0 >= nextChd->frames_to_recover()) {
        const CharacterDownsync* faceChd = baseBattleFilter->immutableCurrChdPtrFromUd(faceUd);
        if (nullptr != faceChd && 0 < faceChd->hp() && CharacterState::Dying != faceChd->ch_state()) {
            const float diffX = faceChd->x() - nextChd->x();
            const Quat facingQ(nextChd->q_x(), nextChd->q_y(), nextChd->q_z(), nextChd->q_w());
            const float facingX = (facingQ * Vec3::sAxisX()).GetX();
            if (0 != diffX && 0 > diffX * facingX) {
                const Quat newFacingQ = (0 < diffX) ? cIdentityQ : cTurnbackAroundYAxis;
                nextChd->set_q_x(newFacingQ.GetX());
                nextChd->set_q_y(newFacingQ.GetY());
                nextChd->set_q_z(newFacingQ.GetZ());
                nextChd->set_q_w(newFacingQ.GetW());
            }

            const Quat aimFacingQ(nextChd->q_x(), nextChd->q_y(), nextChd->q_z(), nextChd->q_w());
            const float aimFacingSign = (0 < (aimFacingQ * Vec3::sAxisX()).GetX()) ? 1.0f : -1.0f;

            const int encodedPattern = BaseBattleCollisionFilter::EncodePatternForInitSkill(globalPrimitiveConsts->pattern_b(), currEffInAir, false, false, false, false, false, false, false);
            const BulletConfig* towerHitConfig = nullptr;
            auto transitIt = cc->init_skill_transit().find(encodedPattern);
            if (transitIt != cc->init_skill_transit().end()) {
                const Skill* towerSkillConfig = nullptr;
                baseBattleFilter->FindBulletConfig(transitIt->second, 1, towerSkillConfig, towerHitConfig, globalConfigConsts->skill_configs());
            }
            const Vec3 emitterOffset = aimFacingQ * Vec3(
                nullptr != towerHitConfig ? towerHitConfig->hitbox_offset_x() : 0.0f,
                nullptr != towerHitConfig ? towerHitConfig->hitbox_offset_y() : 0.0f,
                0
            );

            const CharacterConfig& faceCc = globalConfigConsts->character_configs().at(faceChd->species_id());
            const float targetCenterY = faceChd->y() + faceCc.capsule_radius() + faceCc.capsule_half_height();
            const Vec3 aimWorld(
                faceChd->x() - (nextChd->x() + emitterOffset.GetX()),
                targetCenterY - (nextChd->y() + emitterOffset.GetY()),
                0
            );
            const Vec3 aimLocal(aimFacingSign * aimWorld.GetX(), aimFacingSign * aimWorld.GetY(), 0);
            const float lengthEps = globalPrimitiveConsts->length_eps();
            if (aimLocal.LengthSq() > lengthEps * lengthEps) {
                Quat aimQ = Quat::sFromTo(Vec3(1, 0, 0), aimLocal);
                baseBattleFilter->clampRotatedXAxisToXOYPlane(aimQ);
                nextChd->set_aiming_q_x(aimQ.GetX());
                nextChd->set_aiming_q_y(aimQ.GetY());
                nextChd->set_aiming_q_z(aimQ.GetZ());
                nextChd->set_aiming_q_w(aimQ.GetW());
            }
        }
    }

    InputFrameDecoded decoded;
    BaseBattleCollisionFilter::decodeInput(outCmd, &decoded);
    decoded.set_dx(0);
    decoded.set_dy(0);
    decoded.set_btn_a_level(0);
    decoded.set_btn_c_level(0);
    decoded.set_btn_d_level(0);
    decoded.set_btn_e_level(0);
    decoded.set_btn_f_level(0);
    decoded.set_btn_l_level(0);
    decoded.set_btn_r_level(0);
    outCmd = BaseBattleCollisionFilter::encodeInput(decoded);
}
