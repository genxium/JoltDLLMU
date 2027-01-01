#include "Wolverine1NpcReaction.h"

#ifndef NDEBUG
#include "DebugLog.h"
#endif

int Wolverine1NpcReaction::deriveReactionAgainstGroundAndMvBlocker(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, const BodyInterface* biNoLock, const CH_COLLIDER_T* selfNpcCollider, const AABox* selfNpcAABB, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const NpcGoal inNpcGoal, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const AABox& visionAABB, const Vec3Arg& visionNarrowPhaseInBaseOffset, const Vec3& visionDirection, const BodyID& toHandleMvBlockerBodyID, const uint64_t toHandleMvBlockerUd, const GapToJump& currGapToJump, const GapToJump& minGapToJump, const GapToJump& currGroundMvTolerance, const int visionReactionByFar, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, const bool opponentBehindMe, const bool opponentAboveMe, const bool opponentIsAttacking, const bool opponentIsFacingMe, const bool temptingToMove, const bool inFleeingGracePeriod) {
    
    if (NpcGoal::NIdle == inNpcGoal || NpcGoal::NIdleIfGoHuntingThenPatrol == inNpcGoal || NpcGoal::NIdleIfGoHuntingThenPathPatrol == inNpcGoal) {
        return visionReactionByFar;
    }

    int newVisionReaction = visionReactionByFar;

    /*
    [WARNING] DON'T use "selfNpcCollider->GetLinearVelocity()" to evaluate "currGroundCanHoldMeIfWalkOn". 

    When a jumping character touches the vertical-side-edge of a higher platform, its velocity might be calculated by the ContactManager to an opposite direction than the vision direction.  
    */
    const float potentialMv = cc->speed()*globalPrimitiveConsts->estimated_seconds_per_rdf();

    bool currGroundCanHoldMeIfWalkOn = (0 < currGroundMvTolerance.vision_alignment());
    bool toHandleMvBlockerCanHoldMeIfWalkOn = false;
    const Vec3& chColliderVel = selfNpcCollider->GetLinearVelocity(false);
    const float constraintVelXDiff = chColliderVel.GetX() - nextChd->vel_x();
    const float constraintVelYDiff = chColliderVel.GetY() - nextChd->vel_y();
    bool hasEffectiveMvBlocker = false;

    hasEffectiveMvBlocker = (walkingSet.count(currChd.ch_state()) || temptingToMove) &&
        (
        (0 > constraintVelXDiff * nextChd->vel_x()) && !BaseBattleCollisionFilter::IsLengthNearZero(constraintVelXDiff * globalPrimitiveConsts->estimated_seconds_per_rdf())
        ||
        (0 > currGapToJump.vision_alignment())
    );

    if (cvSupported) {
        if (!currGroundCanHoldMeIfWalkOn || hasEffectiveMvBlocker) {
            /*
            [WARNING] Don't IMMEDIATELY return the "newVisionReaction" if "0 != toHandleMvBlockerUd", there might be still chance to jump onto a horizontally forward holding platform.
            */
            /*
            [WARNING] Don't emit "TARGET_CH_REACTION_STOP_BY_MV_BLOCKER" merely because "inFleeingGracePeriod"!

            "TARGET_CH_REACTION_TURNAROUND_MV_BLOCKER" yields exactly ONE frame of movement: "BaseNpcReaction::postStepDeriveNpcVisionReaction" writes "dx = -2/+2" (away from "visionDirection") on the single frame that returns it, and arms "inFleeingGracePeriod" through "outLastFledRdfId"; during that grace period the same branch writes "dx = 0", i.e. a standstill for the whole "default_fleeing_grace_period_rdf_cnt" (2s by default).

            Other species get away with that single frame because their "ang_y_speed" is big enough to flip "visionDirection" within it, so the "inheritedDirX = +2/-2" re-injection in "postStepDeriveNpcVisionReaction" re-aims them AWAY from the mvBlocker once the grace expires. Wolverine1's "ang_y_speed" is deliberately reduced (see "WOLVERINE1.AngYSpeed" in "PbCharactersOverride.cs"), and its "0 < currGroundMvTolerance.vision_alignment()" test below re-classifies the spot right next to the pillar as walkable again after the one-frame retreat, so "forward" still points at the opponent -- the boss keeps "stops -> walks a few frames towards the opponent -> stops almost where it started" forever.

            "TARGET_CH_REACTION_WALK_ALONG" makes "postStepDeriveNpcVisionReaction" re-emit the "inheritedDirX" that the turning-around frame already wrote, i.e. the boss CONTINUES the retreat instead of standing still, until the grace period ends.
            */
            if (temptingToMove) {
                newVisionReaction = inFleeingGracePeriod ? TARGET_CH_REACTION_WALK_ALONG : TARGET_CH_REACTION_TURNAROUND_MV_BLOCKER;
            } else {
                newVisionReaction = TARGET_CH_REACTION_STOP_BY_MV_BLOCKER;
            }
        } else {
            if (temptingToMove) {
                newVisionReaction = TARGET_CH_REACTION_WALK_ALONG;
            } else {
                newVisionReaction = TARGET_CH_REACTION_STOP_BY_MV_BLOCKER;
            }
        }
    } else {
        if (temptingToMove) {
            newVisionReaction = TARGET_CH_REACTION_WALK_ALONG;
        } else {
            newVisionReaction = TARGET_CH_REACTION_STOP_BY_MV_BLOCKER;
        }
    }

    if (0 == toHandleMvBlockerUd) {
        return newVisionReaction;
    }

    bool isMinGapJumpable = false, isCurrGapJumpable = false;
    float currGapEstimatedSpeedX = BaseBattleCollisionFilter::IsLengthNearZero(currChd.vel_x()) ? 0.7f * cc->speed() : 0.8f * std::abs(currChd.vel_x());
    float minGapEstimatedSpeedX = 0.8f * cc->speed();
    float currGapToJumpVisionAlignment = currGapToJump.vision_alignment(), currGapToJumpAntiGravityAlignment = currGapToJump.anti_gravity_alignment();

    if (FLT_MAX != currGapToJumpVisionAlignment && cvSupported) {
        const float jumpAccMagY = cc->jump_acc_mag_y();
        const int jumpStartupFrames = cc->jump_startup_frames();
        const float chJumpAccSeconds = ((jumpStartupFrames + 1) * globalPrimitiveConsts->estimated_seconds_per_rdf());
        const float chJumpInitSpeed = jumpAccMagY * chJumpAccSeconds;
        const float extraAccendingY = ((chJumpInitSpeed * 0.5f) * chJumpAccSeconds);
        isMinGapJumpable = isGapJumpable(gravityMagnitude, minGapToJump.vision_alignment() + cc->capsule_radius(), minGapToJump.anti_gravity_alignment(), minGapEstimatedSpeedX, chJumpAccSeconds, chJumpInitSpeed, extraAccendingY);
        isCurrGapJumpable = isGapJumpable(gravityMagnitude, currGapToJumpVisionAlignment + cc->capsule_radius(), currGapToJumpAntiGravityAlignment, currGapEstimatedSpeedX, chJumpAccSeconds, chJumpInitSpeed, extraAccendingY);
        toHandleMvBlockerCanHoldMeIfWalkOn = isCurrGapJumpable && (0 >= currGapToJumpVisionAlignment && 0 >= currGapToJumpAntiGravityAlignment);
    }

    newVisionReaction = deriveReactionAgainstMvBlockerAfterApproximation(currRdfId, mvIntentionNorm, antiGravityNorm, selfNpcUd, currChd, massProps, currChdFacing, cvSupported, canJumpWithinInertia, isMinGapJumpable, isCurrGapJumpable, currGroundCanHoldMeIfWalkOn, toHandleMvBlockerCanHoldMeIfWalkOn, currGapToJumpVisionAlignment, temptingToMove, inFleeingGracePeriod, newVisionReaction);

    if (temptingToMove && inFleeingGracePeriod
        && (TARGET_CH_REACTION_STOP_BY_MV_BLOCKER == newVisionReaction || TARGET_CH_REACTION_TURNAROUND_MV_BLOCKER == newVisionReaction)) {
        // [WARNING] See the comment above the "cvSupported" branch -- never let the fleeing grace period cancel an ongoing retreat.
        newVisionReaction = TARGET_CH_REACTION_WALK_ALONG;
    }

    return newVisionReaction;
}

int Wolverine1NpcReaction::deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe) {

    int newVisionReaction = BaseNpcReaction::deriveNpcVisionReactionAgainstOppoChUd(rdfId, baseBattleFilter, selfNpcCollider, selfNpcBodyID, selfNpcUd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionDirection, toHandleOppoChUd, selfNpcPositionDiffForOppoChUd, outOpponentBehindMe, outOpponentAboveMe, outOpponentIsAttacking, outOpponentIsFacingMe);

    /*
    [REMINDER] "Wolverine1Summon1Id" is a super attack bound to "pattern_inventory_slot_c" and gated by "super_atk_gauge" (InventorySlotStockType::QuotaIv, quota 1, non-replenishable).

    Wolverine1 only commits to it below "hp_ratio_threshold_to_go_wild" of max HP (0.1 = 10% for him and his test mirror). The skill then retreats him into the wall behind him via a negative "self_lock_vel_x", and the summon is triggered by the wall impact.

    [WARNING] The button MUST be RELEASED on every frame where the cast couldn't actually start, i.e. this condition has to be "not pressed" rather than "pressed as well" when it's not satisfiable:

    - "deriveCharacterOpPattern" reports "pattern_hold_inventory_slot_c" instead of "pattern_inventory_slot_c" as soon as "btn_c_holding_rdf_cnt" is non-zero, and only the latter is mapped in "init_skill_transit". A single refused press would therefore consume the rising edge permanently.
    - Releasing is sufficient to recover, because "updateBtnHoldingByInput" resets the counter as soon as the bit is 0, and "jamBtnHolding" saturates it upon taking damage.
    - "currChd.btn_c_holding_rdf_cnt() == 0" is the stateless way of demanding a clean rising edge: a refused attempt is followed by a release, hence the next attempt is a fresh edge again.
    - "nextChd->frames_to_recover()" is checked instead of "currChd"'s because this decision is consumed on the NEXT frame, where "useSkill" tests exactly that value.
    */
    if (0 >= nextChd->frames_to_recover()
        && (!noOpSet.count(nextChd->ch_state()) || Awaking == nextChd->ch_state())
        && 0 < cc->hp()
        && 0.0f < cc->hp_ratio_threshold_to_go_wild()
        && currChd.hp() < cc->hp() * cc->hp_ratio_threshold_to_go_wild()
        && 0 < currChd.super_atk_gauge().quota()
        && 0 == currChd.btn_c_holding_rdf_cnt()) {
        return TARGET_CH_REACTION_USE_SLOT_C;
    }

    /*
    [Wolverine1] Anti-air leap. "Wolverine1AirSlash1Id" is bound to "CharacterState.InAirAtk1" and is only
    reachable through the "PatternB + in-air" init-skill key, so on flat arenas -- where the boss never leaves
    the ground -- "InAirAtk1" never plays. Emit an explicit jump toward an opponent that is airborne or standing
    above me: "TARGET_CH_REACTION_JUMP_TOWARDS_CH" is encoded by "BaseNpcReaction::postStepDeriveNpcVisionReaction"
    as btn_a (jump) plus forward dx, and once the leap puts Wolverine1 airborne inside melee reach the ordinary
    PatternB(air) path below turns into "InAirAtk1". "cvSupported" keeps this from re-triggering mid-air, and
    "canJumpWithinInertia" already covers "frames_to_recover" and jump acceleration.

    Only the real boss leaps: the "wolverine1_test_with_vision" mirror ("IsTestCh") reuses this reaction for the
    boss-door/summon tests and must keep its old behaviour, and the leap is skipped unless the in-air PatternB key
    actually resolves to a skill (otherwise the jump would not be followed up by "InAirAtk1").
    */
    const CharacterDownsync* rhsCurrChd = baseBattleFilter->immutableCurrChdPtrFromUd(toHandleOppoChUd);
    const bool opponentAirborne = (nullptr != rhsCurrChd && inAirSet.count(rhsCurrChd->ch_state()));
    const int inAirMeleePattern = BaseBattleCollisionFilter::EncodePatternForInitSkill(globalPrimitiveConsts->pattern_b(), true, false, false, false, false, false, false, false);
    const bool hasInAirMelee = (!cc->is_test_ch() && cc->init_skill_transit().end() != cc->init_skill_transit().find(inAirMeleePattern));
    if (!outOpponentBehindMe
        && (outOpponentAboveMe || opponentAirborne)
        && cvSupported
        && canJumpWithinInertia
        && hasInAirMelee) {
        return TARGET_CH_REACTION_JUMP_TOWARDS_CH;
    }

    /*
    [Wolverine1] "useSkill" refuses every new skill while the jump startup is still running or on the single frame
    it ends ("inJumpStartupOrJustEnded"). A BtnB press on any of those frames is swallowed into
    "btn_b_holding_rdf_cnt", which turns every later frame's pattern into "pattern_hold_b" -- unmapped for the air
    slash -- so the boss holds the attack button through the whole jump and never swings. Keep the button released
    during the startup and press it on the first frame that can actually start the skill (the old trace showed
    "bhld" climbing 1,2,3... while the state stayed "InAirIdle1ByJump").
    */
    const bool jumpStartupBlocksMelee = inJumpStartupOrJustEnded;
    bool meleeCheckValve1 = (!jumpStartupBlocksMelee && !outOpponentBehindMe && !outOpponentAboveMe);

    if (!meleeCheckValve1) {
        return newVisionReaction;
    }

    bool meleeCheckValve2 = false;
    bool currWalking = walkingSet.count(currChd.ch_state());
    bool currOnWall = onWallSet.count(currChd.ch_state());
    bool currCrouching = baseBattleFilter->isCrouching(currChd.ch_state(), cc);
    int proposedEncodedPattern = BaseBattleCollisionFilter::EncodePatternForCancelTransit(globalPrimitiveConsts->pattern_b(), currEffInAir, currCrouching, currOnWall, !currNotDashing, currWalking);

    uint32_t toUseSkillId = globalPrimitiveConsts->no_skill(); 
    const Skill* toUseSkill = nullptr;
    const BulletConfig* toUseBlConfig = nullptr;
    if (0 >= currChd.frames_to_recover()) {
        toUseSkillId = cc->init_skill_transit().at(proposedEncodedPattern);
    } else {
        const Skill* activeSkill = nullptr;
        const BulletConfig* activeBlConfig = nullptr;
        const uint32_t activeSkillId = currChd.active_skill_id();
        const uint32_t activeSkillHit = currChd.active_skill_hit();
        baseBattleFilter->FindBulletConfig(activeSkillId, activeSkillHit, activeSkill, activeBlConfig, globalConfigConsts->skill_configs());
        if (nullptr != activeSkill && nullptr != activeBlConfig) {
            const auto& cancelTransitDict = activeBlConfig->cancel_transit();
            auto cancelTransitIt = cancelTransitDict.find(proposedEncodedPattern);
            if (cancelTransitIt != cancelTransitDict.end()) {
                uint32_t candSkillId = cancelTransitIt->second;
                int cancellableStFramesCompensation = 0;
                const auto& allSkillConfigs = globalConfigConsts->skill_configs();
                auto candSkillIt = allSkillConfigs.find(candSkillId);
                if (candSkillIt != allSkillConfigs.end()) {
                    cancellableStFramesCompensation = candSkillIt->second.cancellable_st_frames_compensation();
                }

                bool activeSkillHitCancellable = (
                    activeBlConfig->cancellable_st_frame() <= currChd.frames_in_ch_state() + cancellableStFramesCompensation
                                                    && 
                                                    currChd.frames_in_ch_state() <= activeBlConfig->cancellable_ed_frame()
                                                 ); 

                if (activeSkillHitCancellable) {
                    toUseSkillId = candSkillId;
                    baseBattleFilter->FindBulletConfig(toUseSkillId, 1, toUseSkill, toUseBlConfig, globalConfigConsts->skill_configs());
                }
            }
        }
    }

    if (globalPrimitiveConsts->no_skill() != toUseSkillId) {
        baseBattleFilter->FindBulletConfig(toUseSkillId, 1, toUseSkill, toUseBlConfig, globalConfigConsts->skill_configs());
        if (nullptr != toUseSkill && nullptr != toUseBlConfig) {
            if (toUseSkill->mp_delta() < currChd.mp()) {
                meleeCheckValve2 = true;
            }
        }
    }

    if (!meleeCheckValve2) {
        return newVisionReaction;
    }

    // Check melee reachable or not.
    if (nullptr == rhsCurrChd) {
        return newVisionReaction;
    }

    float candAbsX = std::abs(selfNpcPositionDiffForOppoChUd.GetX());
    auto& ccs = globalConfigConsts->character_configs();
    auto& rhsCc = ccs.at(rhsCurrChd->species_id());

    auto refAbsDx = (cc->capsule_radius()+rhsCc.capsule_radius()); 
    auto refAbsDy = (cc->capsule_half_height()+rhsCc.capsule_half_height()); 
    float meleeReachX = (cc->capsule_radius()+refAbsDx);
    float meleeReachY = (refAbsDy+cc->capsule_half_height());
    if (currEffInAir && nullptr != toUseBlConfig) {
        /*
        [Wolverine1] The anti-air leap is committed while Wolverine1 is AIRBORNE and closing on a jumping opponent.
        The generic capsule-contact reach above is much shorter than the air slash's real forward hitbox: with the
        authored "SlowButPowerfulBladeAirHit1" (offset 18, half-size 32 pre-PPU) the claws reach
        "offset + half-size + target radius" ahead, while capsule contact is only "attacker radius + both radii".
        The leap typically lands short of capsule contact (target still ~1 world unit ahead), so without this the AI
        never commits "InAirAtk1" in the air and just lands -- even though the swing would have hit. Only the in-air
        reach is extended; ground melee keeps its capsule-contact decision.
        */
        const float airHitboxReachX = (toUseBlConfig->hitbox_offset_x() + toUseBlConfig->hitbox_half_size_x() + rhsCc.capsule_radius());
        if (meleeReachX < airHitboxReachX) meleeReachX = airHitboxReachX;
    }
    if (candAbsX <= meleeReachX && -meleeReachY <= selfNpcPositionDiffForOppoChUd.GetY() && selfNpcPositionDiffForOppoChUd.GetY() <= meleeReachY) {
#ifndef NDEBUG
    /*
        std::ostringstream oss;
        oss << "@currRdfId=" << rdfId << ", Wolverine1 selfNpcUd=" << selfNpcUd << " uses melee because selfNpcPositionDiffForOppoChUd=(x:" << selfNpcPositionDiffForOppoChUd.GetX() << "," << " y:" << selfNpcPositionDiffForOppoChUd.GetY() << ")";
        Debug::Log(oss.str(), DColor::Yellow);
    */
#endif
        newVisionReaction = TARGET_CH_REACTION_USE_MELEE;
    }
    
    return newVisionReaction;
}
