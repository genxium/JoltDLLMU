#include "BlackShooter2NpcReaction.h"
#include "CharacterCollisionCollector.h"
#include "CollisionLayers.h"
#include "CollisionCallbacks.h"

#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/TaperedCylinderShape.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>

#include <climits>

#ifndef NDEBUG
#include "DebugLog.h"
#endif

int BlackShooter2NpcReaction::deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe) {

    int newVisionReaction = BaseNpcReaction::deriveNpcVisionReactionAgainstOppoChUd(rdfId, baseBattleFilter, selfNpcCollider, selfNpcBodyID, selfNpcUd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionDirection, toHandleOppoChUd, selfNpcPositionDiffForOppoChUd, outOpponentBehindMe, outOpponentAboveMe, outOpponentIsAttacking, outOpponentIsFacingMe);

    const CharacterDownsync* rhsCurrChd = baseBattleFilter->immutableCurrChdPtrFromUd(toHandleOppoChUd);
    if (nullptr == rhsCurrChd) {
        return newVisionReaction;
    }
    float candAbsX = std::abs(selfNpcPositionDiffForOppoChUd.GetX());
    auto& ccs = globalConfigConsts->character_configs();
    auto& rhsCc = ccs.at(rhsCurrChd->species_id());

    auto refAbsDx = (cc->capsule_radius()+rhsCc.capsule_radius()); 
    auto refAbsDy = (cc->capsule_half_height()+rhsCc.capsule_half_height()); 
    bool closeEnoughForMelee = candAbsX <= (10*cc->capsule_radius()+refAbsDx);

    auto* initSkillDict = &(cc->init_skill_transit());
    const google::protobuf::Map<uint32, Skill>& skillConfigs = globalConfigConsts->skill_configs();
    int encodedPattern = BaseBattleCollisionFilter::EncodePatternForInitSkill(globalPrimitiveConsts->pattern_b(), currEffInAir, false, false, false, false, false, false, false);
    uint32 targetSkillId = initSkillDict->at(encodedPattern);
    const Skill& targetSkillConfig = skillConfigs.at(targetSkillId);

    if (0 >= currChd.frames_to_recover() && targetSkillConfig.mp_delta() <= currChd.mp()) {
        if (outOpponentBehindMe) {
            // Intentionally left blank, just use existing "newVisionReaction"
            newVisionReaction = TARGET_CH_REACTION_FOLLOW;
        } else {
            if (closeEnoughForMelee) {
                newVisionReaction = TARGET_CH_REACTION_USE_MELEE;
            } else {
                newVisionReaction = TARGET_CH_REACTION_FOLLOW;
            }
        }
    } else if (0 < currChd.frames_to_recover()) {
        /*
        Committed to a skill already, possibly with the round still in the barrel. Declaring a flee here would stamp
        "last_fled_rdf_id" on every shot ("BaseNpcReaction" does that for FLEE), so the NPC would start running away the
        moment its recovery ends -- turning around, which now also drops the aiming ray -- even with plenty of MP.
        */
        newVisionReaction = TARGET_CH_REACTION_UNCHANGED;
    } else {
        newVisionReaction = TARGET_CH_REACTION_FLEE_OPPO;
    }

    /*
    [AIMING] The aim is latched while the character is committed to an action. "frames_to_recover" is armed on the
    very rdf a skill fires, and that rdf's round keeps the "aiming_q" it was emitted with -- a projectile only starts
    moving "startup_frames" later (see "BaseBattle::elapse1RdfForBl"), so re-aiming through a 120-rdf wind-up swings
    the aiming ray and the client's aim arm away from a direction the round can no longer take. Testing "nextChd"
    rather than "currChd" starts the latch on the firing rdf itself, which is the value that round captured.
    */
    if (0 >= nextChd->frames_to_recover()) {
        const float xfac = (0 < currChdFacing.GetX()) ? 1.0f : -1.0f;
        Vec3 aimN(xfac*selfNpcPositionDiffForOppoChUd.GetX(), xfac*selfNpcPositionDiffForOppoChUd.GetY(), 0);
        const float aimLength = aimN.Length();
        const float lengthEps = globalPrimitiveConsts->length_eps();
        if (lengthEps < aimLength) {
            aimN = aimN / aimLength;
            const float kSin45 = 0.70710678f;
            if (kSin45 < std::abs(aimN.GetY())) {
                aimN = Vec3(0 <= aimN.GetX() ? kSin45 : -kSin45, 0 < aimN.GetY() ? kSin45 : -kSin45, 0);
            }
            Quat aimQ;
            if (aimN.GetX() < 0 && std::abs(aimN.GetY()) <= lengthEps) {
                aimQ = Quat(0, 0, 1, 0);
            } else {
                aimQ = Quat::sFromTo(Vec3(1, 0, 0), aimN);
            }
            baseBattleFilter->clampRotatedXAxisToXOYPlane(aimQ);
            nextChd->set_aiming_q_x(aimQ.GetX());
            nextChd->set_aiming_q_y(aimQ.GetY());
            nextChd->set_aiming_q_z(aimQ.GetZ());
            nextChd->set_aiming_q_w(aimQ.GetW());
        }
    }
    return newVisionReaction;
}

/*
A round still in the barrel must hold the lock, and with it the aiming ray and the client's aim arm: damage taken
mid-wind-up replaces the skill's remaining recovery with hitstun, so "frames_to_recover" can run out while the round
is still in "StartUp".

The window is read from the character's own active skill instead of from the live bullet list, which would cost a scan
per character per rdf: a skill's shot is spawned on the rdf the character enters the skill and stays in "StartUp" until
its bullet config's "startup_frames" pass, so "frames_in_ch_state" counts the same rdfs as the bullet's
"frames_in_bl_state".
*/
static bool holdsShotInBarrel(const BaseBattleCollisionFilter* baseBattleFilter, const CharacterConfig* cc, const CharacterDownsync& currChd) {
    if (nullptr == baseBattleFilter || nullptr == cc || !cc->aiming_ray_at_target() || 0 >= currChd.frames_in_ch_state()) {
        return false;
    }
    const Skill* activeSkill = nullptr;
    const BulletConfig* activeBlConfig = nullptr;
    baseBattleFilter->FindBulletConfig(currChd.active_skill_id(), currChd.active_skill_hit(), activeSkill, activeBlConfig, globalConfigConsts->skill_configs());
    return nullptr != activeBlConfig && currChd.frames_in_ch_state() <= activeBlConfig->startup_frames();
}

void BlackShooter2NpcReaction::postStepDeriveNpcVisionReaction(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, ReusableHashMap<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, const NpcCharacterDownsync* nextself, const CH_COLLIDER_T* selfCollider, const BodyID& selfBodyID, const uint64_t selfUd, const NpcGoal currNpcGoal, const uint64_t currNpcCachedCueCmd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, NpcGoal& outNextNpcGoal, uint64_t& outCmd, int& outLastFledRdfId) {

    /*
    [COMMITTED LOCK] While the character is still committed to what it already emitted -- a skill in recovery, or a
    round that has not left the barrel yet -- the lock on its target, and with it "aiming_q", has to survive the
    opponent leaving the vision cone.
    */
    const bool holdsShotOrNotRecovered = 0 < currChd.frames_to_recover() || 0 < nextChd->frames_to_recover() || holdsShotInBarrel(baseBattleFilter, cc, currChd);

    Vec3 initVisionOffset(cc->vision_offset_x(), cc->vision_offset_y(), 0);
    auto visionInitTransform = cTurn90DegsAroundZAxisMat.PostTranslated(initVisionOffset); // Rotate, and then translate

    if (currIsFlying && InAirIdle1NoJump == currChd.ch_state() && cc->anti_gravity_when_idle()) {
        initVisionOffset.Set(0, 0, 0);
        visionInitTransform = cTurn180DegsAroundZAxisMat.PostTranslated(initVisionOffset); // Rotate, and then translate
    }

    Vec3 selfPosition(currChd.x(), currChd.y(), currChd.z());
    JPH::Quat offenderEffQ = 0 < currChdFacing.GetX() ? cIdentityQ : cTurnbackAroundYAxis;
    const JPH::Quat aimingQ(currChd.aiming_q_x(), currChd.aiming_q_y(), currChd.aiming_q_z(), currChd.aiming_q_w());
    const JPH::Quat offenderEffAimingQ = aimingQ * offenderEffQ;
    auto visionCOMTransform = (JPH::Mat44::sRotation(offenderEffAimingQ)*visionInitTransform).PostTranslated(selfPosition); //and then rotate again by the NPC's orientation and aim (affecting "initVisionOffset" too), and finally apply the NPC's position as translation
    
    float visionHalfHeight = cc->vision_half_height(), visionTopRadius = cc->vision_top_radius(), visionBottomRadius = cc->vision_bottom_radius();
    float visionConvexRadius = (visionTopRadius < visionBottomRadius ? visionTopRadius : visionBottomRadius)*0.9f; // Must be smaller than the min of these two 
    TaperedCylinderShapeSettings initVisionShapeSettings(visionHalfHeight, visionTopRadius, visionBottomRadius, visionConvexRadius);
    TaperedCylinderShapeSettings::ShapeResult shapeResult;
    TaperedCylinderShape initVisionShape(initVisionShapeSettings, shapeResult); // [WARNING] A transient, on-stack shape only bound to lifecycle of the current function & current thread. 

    // [REMINDER] Moreover, the center-of-mass DOESN'T have a local y-coordinate "0" within "initVisionShape" when (visionTopRadius != visionBottomRadius).

    initVisionShape.SetEmbedded(); // To allow deallocation on-stack, i.e. the "mRefCount" will equal 1 when it deallocates on-stack with the current function closure.
    
    const TaperedCylinderShape* effVisionShape = &initVisionShape; 

    const Vec3 effVisionOffsetFromNpcChd = offenderEffAimingQ * initVisionOffset;
    const Vec3 visionNarrowPhaseInBaseOffset = selfPosition + effVisionOffsetFromNpcChd;

    // Reaction logic stays facing-based; only the vision volume follows "aiming_q".
    const Vec3 visionDirection = currChdFacing;
    
    const TransformedShape selfTransformedShape = selfCollider->GetTransformedShape();
    const AABox selfAABB = selfTransformedShape.GetWorldSpaceBounds();

    VisionBodyFilter visionBodyFilter(currRdfId, &selfAABB, ((const CharacterDownsync*)&currChd), (const CharacterDownsync*)nextChd, selfBodyID, selfUd, UDT_NPC, baseBattleFilter);

    VISION_HIT_COLLECTOR_T visionHitCollector;
    const Vec3 scaling = Vec3::sOne();
    
    CollideShapeSettings settings;
    settings.mMaxSeparationDistance = globalPrimitiveConsts->collision_tolerance();
    settings.mActiveEdgeMode = EActiveEdgeMode::CollideOnlyWithActive;
    settings.mActiveEdgeMovementDirection = visionDirection;
    settings.mBackFaceMode = EBackFaceMode::IgnoreBackFaces;
    
	const AABox visionAABB = effVisionShape->GetWorldSpaceBounds(visionCOMTransform, scaling);

    /*
    For "narrowPhaseInBaseOffset", in most cases any value will work BUT it's recommended to choose ONLY among {Vec3::sZero(), centerOfMassTranslationOfBody1InWorldSpace}

    - using "narrowPhaseInBaseOffset = Vec3::sZero()" makes "CollideShapeResult.mContactPointOn[1|2]" in world space, and

    - using "narrowPhaseInBaseOffset = centerOfMassTranslationOfBody1InWorldSpace" makes "CollideShapeResult.mContactPointOn[1|2]" in "body1 local space"
    */

    narrowPhaseQuery->CollideShape(effVisionShape, scaling, visionCOMTransform, settings, visionNarrowPhaseInBaseOffset, visionHitCollector, bplf, olf, visionBodyFilter);
    
    bool hasVisionHit = visionHitCollector.HadHit();
    initVisionShape.Release();

    /*
    Now that we've got all entities in vision, will start handling each.
    */
    uint64_t toHandleAllyUd = 0, toHandleOppoChUd = 0, toHandleOppoBlUd = 0, toHandleMvBlockerUd = 0;
    Vec3 selfPositionDiffForAllyUd = Vec3::sZero(), selfPositionDiffForOppoChUd = Vec3::sZero(), selfPositionDiffForOppoBlUd = Vec3::sZero();
    GapToJump currGapToJump; currGapToJump.set_vision_alignment(FLT_MAX); currGapToJump.set_anti_gravity_alignment(FLT_MAX);
    GapToJump minGapToJump;  minGapToJump.set_vision_alignment(FLT_MAX); minGapToJump.set_anti_gravity_alignment(FLT_MAX);
    GapToJump currGroundMvTolerance; currGroundMvTolerance.set_vision_alignment(0); currGroundMvTolerance.set_anti_gravity_alignment(0);

    BodyID toHandleMvBlockerBodyID;
    extractKeyEntitiesInVision(currRdfId, mvIntentionNorm, antiGravityNorm, currBulletsMap, biNoLock, narrowPhaseQuery, baseBattleFilter, selfCollider, &selfAABB, selfBodyID, selfUd, currChd, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, visionAABB, effVisionOffsetFromNpcChd, visionNarrowPhaseInBaseOffset, visionDirection, visionHitCollector, toHandleAllyUd, selfPositionDiffForAllyUd, toHandleOppoChUd, selfPositionDiffForOppoChUd, toHandleOppoBlUd, selfPositionDiffForOppoBlUd, toHandleMvBlockerUd, toHandleMvBlockerBodyID, currGapToJump, minGapToJump, currGroundMvTolerance);


    int fleeingAnchorRdfId = (outLastFledRdfId + globalPrimitiveConsts->default_fleeing_grace_period_rdf_cnt());
    bool inFleeingGracePeriod = (currRdfId < fleeingAnchorRdfId);

/*
#ifndef NDEBUG
    if (cvSupported) {
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << ", selfUd=" << selfUd << ", groundBodyID=" << selfCollider->GetGroundBodyID().GetIndexAndSequenceNumber() << ", has visionAABB=(minX=" << visionAABB.mMin.GetX() << ", maxX=" << visionAABB.mMax.GetX() << ", minY=" << visionAABB.mMin.GetY() << ", maxY=" << visionAABB.mMax.GetY() << "), currGroundMvTolerance=(" << currGroundMvTolerance.vision_alignment() << "," << currGroundMvTolerance.anti_gravity_alignment() << ")";
        Debug::Log(oss.str(), DColor::Orange);
    }
#endif
*/

    bool notDashing = BaseBattleCollisionFilter::chIsNotDashing(*nextChd);
    bool canJumpWithinInertia = BaseBattleCollisionFilter::chCanJumpWithInertia(currChd, cc, notDashing, inJumpStartupOrJustEnded);
    bool opponentBehindMe = false; 
    bool opponentAboveMe = false;
    bool opponentIsAttacking = false; 
    bool opponentIsFacingMe = false;

    int newVisionReaction = TARGET_CH_REACTION_UNCHANGED;

    bool temptingToMove = (temptingToMoveNpcGoalSet.count(outNextNpcGoal)) && (canJumpWithinInertia || currIsFlying);
    if (currIsFlying && cc->anti_gravity_when_idle() && InAirIdle1NoJump == nextChd->ch_state()) {
        temptingToMove = false;
    }

    uint64_t toRevengeOppoUd = nextself->to_revenge_ud();
    uint64_t toRevengeOppoUdt = BaseBattleCollisionFilter::getUDT(toRevengeOppoUd);
    if (0 == toHandleOppoChUd && 0 != toRevengeOppoUd && (UDT_PLAYER == toRevengeOppoUdt || UDT_NPC == toRevengeOppoUdt)) {
        toHandleOppoChUd = toRevengeOppoUd;
        selfPositionDiffForOppoChUd = globalPrimitiveConsts->length_eps()*visionDirection;
        RVec3 toRevengeOppoColliderPos = baseBattleFilter->getColliderPositionByUd(toRevengeOppoUd, biNoLock);
        if (!toRevengeOppoColliderPos.IsNaN()) {
            selfPositionDiffForOppoChUd = toRevengeOppoColliderPos - selfPosition;
#ifndef NDEBUG
        /*
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", selfUd=" << selfUd << ", found bodyID for toRevengeOppoUd=" << toRevengeOppoUd << ", updated selfPositionDiffForOppoChUd=(" << selfPositionDiffForOppoChUd.GetX() << "," << selfPositionDiffForOppoChUd.GetY() << ") by toRevengeOppoColliderPos=(" << toRevengeOppoColliderPos.GetX() << ", " << toRevengeOppoColliderPos.GetY() << "), selfPosition=(" << selfPosition.GetX() << ", " << selfPosition.GetY() << "), currCachedCueCmd=" << currNpcCachedCueCmd;
            Debug::Log(oss.str(), DColor::Orange);
        } else {
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", selfUd=" << selfUd << ", couldn't find bodyID for toRevengeOppoUd=" << toRevengeOppoUd << ", using selfPositionDiffForOppoChUd=(" << selfPositionDiffForOppoChUd.GetX() << "," << selfPositionDiffForOppoChUd.GetY() << "), currCachedCueCmd=" << currNpcCachedCueCmd;
            Debug::Log(oss.str(), DColor::Yellow);
        */
#endif
        }
    }

    /**
    [TODO]

    Another branch to handle "toHandleOppoBlUd".
    */

    /*
    [WARNING] Re-derive "selfPositionDiffForOppoChUd" from the COLLIDER positions instead of trusting what
    "extractKeyEntitiesInVision" collected from the vision shape. For a humanoid-sized character the collected
    value is close enough, but for a multipart/giant NPC (e.g. "Golem", whose compound shape is ~240 units tall)
    the collected diff could be tens/hundreds of units off, which makes the opponent look "above me" and triggers
    the unreachable-jump veto in the caller, effectively freezing the NPC. The "toRevengeOppoUd" branch below
    already uses this same source of truth.

    [REMINDER] Kept strictly to multipart characters: for regular characters the collected value (which uses COM
    positions while flying) is load-bearing for the existing NPC tests.
    */
    if (0 != toHandleOppoChUd && 0 < cc->parts_size() && !currIsFlying) {
        RVec3 toHandleOppoColliderPos = baseBattleFilter->getColliderPositionByUd(toHandleOppoChUd, biNoLock);
        if (!toHandleOppoColliderPos.IsNaN()) {
            selfPositionDiffForOppoChUd = toHandleOppoColliderPos - selfPosition;
        }
    }

    if (0 != toHandleOppoChUd && !selfPositionDiffForOppoChUd.IsNaN() && (0 == currChd.locking_on_ud() || toHandleOppoChUd == currChd.locking_on_ud())) {
        newVisionReaction = deriveNpcVisionReactionAgainstOppoChUd(currRdfId, baseBattleFilter, selfCollider, selfBodyID, selfUd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionDirection, toHandleOppoChUd, selfPositionDiffForOppoChUd, opponentBehindMe, opponentAboveMe, opponentIsAttacking, opponentIsFacingMe);

       bool shouldHunt = true;
       bool shouldPause = false;
       bool inOppoBehindMeIgnoringPeriod = (currRdfId < (outLastFledRdfId + (globalPrimitiveConsts->default_fleeing_grace_period_rdf_cnt() >> 1)));
       if (inOppoBehindMeIgnoringPeriod && 0 == toRevengeOppoUd && opponentBehindMe) {
           toHandleOppoChUd = 0;
           selfPositionDiffForOppoChUd = Vec3::sZero();
           // [REMINDER] Might be re-assigned by "toRevengeOppoUd" which is the only way to interrupt a fleeing grace period.
           newVisionReaction = TARGET_CH_REACTION_UNCHANGED;
           shouldHunt = false;
       } else {
           if (TARGET_CH_REACTION_FOLLOW == newVisionReaction && !opponentBehindMe && opponentAboveMe) {
               if (!currIsFlying) {
                   // [WARNING] Update "minGapToJump" and "currGapToJump" in this case to help "selfUd" decide whether or not to follow this opponent, e.g. if the opponent stands on somewhere too high to reach.
                   float candVisionAlignment = std::abs(selfPositionDiffForOppoChUd.GetX());
                   float candAntiGravityAlignment = std::abs(selfPositionDiffForOppoChUd.GetY());
                   GapToJump virtualGapToJump;
                   virtualGapToJump.set_vision_alignment(candVisionAlignment);
                   virtualGapToJump.set_anti_gravity_alignment(candAntiGravityAlignment);

                   const float jumpAccMagY = cc->jump_acc_mag_y();
                   const int jumpStartupFrames = cc->jump_startup_frames();
                   const float chJumpAccSeconds = ((jumpStartupFrames + 1) * globalPrimitiveConsts->estimated_seconds_per_rdf());
                   const float chJumpInitSpeed = jumpAccMagY * chJumpAccSeconds;
                   const float extraAccendingY = ((chJumpInitSpeed * 0.5f) * chJumpAccSeconds);
                   float virtualGapEstimatedSpeedX = 0.8f * cc->speed();
                   bool isVirtualGapJumpable = isGapJumpable(gravityMagnitude, virtualGapToJump.vision_alignment() + cc->capsule_radius(), virtualGapToJump.anti_gravity_alignment(), virtualGapEstimatedSpeedX, chJumpAccSeconds, chJumpInitSpeed, extraAccendingY);

                   if (!isVirtualGapJumpable) {
                       shouldHunt = false;
                   }
               }
           } else if (TARGET_CH_REACTION_NOT_ENOUGH_MP == newVisionReaction) {
               shouldHunt = false;
               shouldPause = true;
           }
       }
        
        if (shouldPause) {
            newVisionReaction = TARGET_CH_REACTION_NOT_ENOUGH_MP;
            outNextNpcGoal = NpcGoal::NIdleIfGoHuntingThenPatrol;
        } else if (shouldHunt) {
            switch (currNpcGoal) {
            case NpcGoal::NIdle:
                outNextNpcGoal = NpcGoal::NHuntThenIdle;
                break;
            case NpcGoal::NIdleIfGoHuntingThenPatrol:
            case NpcGoal::NPatrol:
                outNextNpcGoal = NpcGoal::NHuntThenPatrol;
                break;
            case NpcGoal::NIdleIfGoHuntingThenPathPatrol:
            case NpcGoal::NPathPatrol:
                outNextNpcGoal = NpcGoal::NHuntThenPathPatrol;
                break;
            case NpcGoal::NFollowAlly:
                outNextNpcGoal = NpcGoal::NHuntThenFollowAlly;
                break;
            default:
                break;
            }
            nextChd->set_locking_on_ud(toHandleOppoChUd);
        } else {
            // As if hadn't seen the opponent.
            toHandleOppoChUd = 0;
            selfPositionDiffForOppoChUd = Vec3::sZero();
            newVisionReaction = TARGET_CH_REACTION_UNCHANGED;
            if (!holdsShotOrNotRecovered) {
                outNextNpcGoal = currNpcGoal;
                nextChd->set_locking_on_ud(0);
                onTargetLockReleased(nextChd);
            }
        }
    } else {
        if (!holdsShotOrNotRecovered) {
            switch (currNpcGoal) {
            case NpcGoal::NHuntThenIdle:
                outNextNpcGoal = NpcGoal::NIdle;
                newVisionReaction = TARGET_CH_REACTION_HUNTING_LOSS;
                temptingToMove = false;
                break;
            case NpcGoal::NHuntThenPatrol:
                outNextNpcGoal = NpcGoal::NPatrol;
                newVisionReaction = TARGET_CH_REACTION_HUNTING_LOSS;
                break;
            case NpcGoal::NHuntThenPathPatrol:
                outNextNpcGoal = NpcGoal::NPathPatrol;
                newVisionReaction = TARGET_CH_REACTION_HUNTING_LOSS;
                break;
            case NpcGoal::NHuntThenFollowAlly:
                outNextNpcGoal = NpcGoal::NFollowAlly;
                newVisionReaction = TARGET_CH_REACTION_HUNTING_LOSS;
                break;
            default:
                break;
            }
            nextChd->set_locking_on_ud(0);
            onTargetLockReleased(nextChd);
        }
        toHandleOppoChUd = 0;
        selfPositionDiffForOppoChUd = Vec3::sZero();
    }

    if (TARGET_CH_REACTION_FLEE_OPPO == newVisionReaction) {
        outLastFledRdfId = currRdfId;
    }

    InputFrameDecoded ifDecodedHolder;
    uint64_t inheritedCachedCueCmd = BaseBattleCollisionFilter::sanitizeCachedCueCmd(currNpcCachedCueCmd);
    BaseBattleCollisionFilter::decodeInput(inheritedCachedCueCmd, &ifDecodedHolder);
    int inheritedDirX = ifDecodedHolder.dx();
    if (0 == inheritedDirX) {
        if (temptingToMove) {
            if (!inFleeingGracePeriod) {
                inheritedDirX = (0 < visionDirection.GetX() ? +2 : -2);
            }
        }
    }
    int inheritedDirY = 0; // [REMINDER] Intentionally a constant zero even for "currIsFlying" in this case, because when NOT hunting it's more convenient to just stop y-axis flying. 
    
    switch (newVisionReaction) {
        case TARGET_CH_REACTION_NOT_ENOUGH_MP:
        case TARGET_CH_REACTION_DEF1:
        case TARGET_CH_REACTION_USE_DRAGONPUNCH:
        case TARGET_CH_REACTION_USE_MELEE:
        case TARGET_CH_REACTION_USE_SLOT_C:
        case TARGET_CH_REACTION_HUNTING_LOSS:
            break;
        case TARGET_CH_REACTION_FOLLOW: {
            if (!opponentBehindMe) {
                // If opponent is currently behind me, there's no need to check MvBlocker.
                int groundAndMvBlockerReaction = deriveReactionAgainstGroundAndMvBlocker(currRdfId, mvIntentionNorm, antiGravityNorm, gravityMagnitude, biNoLock, selfCollider, &selfAABB, selfBodyID, selfUd, outNextNpcGoal, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionAABB, visionNarrowPhaseInBaseOffset, visionDirection, toHandleMvBlockerBodyID, toHandleMvBlockerUd, currGapToJump, minGapToJump, currGroundMvTolerance, newVisionReaction, toHandleOppoChUd, selfPositionDiffForOppoChUd, opponentBehindMe, opponentAboveMe, opponentIsAttacking, opponentIsFacingMe, temptingToMove, inFleeingGracePeriod);

                switch (groundAndMvBlockerReaction) {
                case TARGET_CH_REACTION_STOP_BY_MV_BLOCKER:
                case TARGET_CH_REACTION_JUMP_TOWARDS_MV_BLOCKER:
                    newVisionReaction = groundAndMvBlockerReaction;
                    break;
                }
            }
            break;
        }
        case TARGET_CH_REACTION_FLEE_OPPO: {
            if (opponentBehindMe) {
                // If opponent is currently in front of me, there's no need to check MvBlocker.
                int groundAndMvBlockerReaction = deriveReactionAgainstGroundAndMvBlocker(currRdfId, mvIntentionNorm, antiGravityNorm, gravityMagnitude, biNoLock, selfCollider, &selfAABB, selfBodyID, selfUd, outNextNpcGoal, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionAABB, visionNarrowPhaseInBaseOffset, visionDirection, toHandleMvBlockerBodyID, toHandleMvBlockerUd, currGapToJump, minGapToJump, currGroundMvTolerance, newVisionReaction, toHandleOppoChUd, selfPositionDiffForOppoChUd, opponentBehindMe, opponentAboveMe, opponentIsAttacking, opponentIsFacingMe, temptingToMove, inFleeingGracePeriod);

                switch (groundAndMvBlockerReaction) {
                case TARGET_CH_REACTION_STOP_BY_MV_BLOCKER:
                case TARGET_CH_REACTION_JUMP_TOWARDS_MV_BLOCKER:
                    newVisionReaction = groundAndMvBlockerReaction;
                    break;
                }
            }
            break;
        }
        default: {
            if (0 <= visionDirection.GetX() * inheritedDirX) {
                int groundAndMvBlockerReaction = deriveReactionAgainstGroundAndMvBlocker(currRdfId, mvIntentionNorm, antiGravityNorm, gravityMagnitude, biNoLock, selfCollider, &selfAABB, selfBodyID, selfUd, outNextNpcGoal, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionAABB, visionNarrowPhaseInBaseOffset, visionDirection, toHandleMvBlockerBodyID, toHandleMvBlockerUd, currGapToJump, minGapToJump, currGroundMvTolerance, newVisionReaction, toHandleOppoChUd, selfPositionDiffForOppoChUd, opponentBehindMe, opponentAboveMe, opponentIsAttacking, opponentIsFacingMe, temptingToMove, inFleeingGracePeriod);
                newVisionReaction = groundAndMvBlockerReaction;
            } // [REMINDER] If "0 > visionDirection.GetX() * inheritedDirX", the character is potentially turning around for revenge.
            break;
        }
    }

    if (TARGET_CH_REACTION_UNCHANGED == newVisionReaction) {
        // Intentionally left blank
    } else if (TARGET_CH_REACTION_USE_MELEE == newVisionReaction) {
        ifDecodedHolder.set_dx(0);
        ifDecodedHolder.set_dy(0);
        ifDecodedHolder.set_btn_a_level(0);
        ifDecodedHolder.set_btn_b_level(1);
        ifDecodedHolder.set_btn_c_level(0);
        ifDecodedHolder.set_btn_d_level(0);
        ifDecodedHolder.set_btn_e_level(0);
        ifDecodedHolder.set_btn_f_level(0);
        ifDecodedHolder.set_btn_l_level(0);
        ifDecodedHolder.set_btn_r_level(0);
    } else if (TARGET_CH_REACTION_USE_DRAGONPUNCH == newVisionReaction) {
        ifDecodedHolder.set_dx(0);
        ifDecodedHolder.set_dy(+2);
        ifDecodedHolder.set_btn_a_level(0);
        ifDecodedHolder.set_btn_b_level(1);
        ifDecodedHolder.set_btn_c_level(0);
        ifDecodedHolder.set_btn_d_level(0);
        ifDecodedHolder.set_btn_e_level(0);
        ifDecodedHolder.set_btn_f_level(0);
        ifDecodedHolder.set_btn_l_level(0);
        ifDecodedHolder.set_btn_r_level(0);
    } else if (TARGET_CH_REACTION_USE_FIREBALL == newVisionReaction) {
        ifDecodedHolder.set_dx(0);
        ifDecodedHolder.set_dy(-2);
        ifDecodedHolder.set_btn_a_level(0);
        ifDecodedHolder.set_btn_b_level(1);
        ifDecodedHolder.set_btn_c_level(0);
        ifDecodedHolder.set_btn_d_level(0);
        ifDecodedHolder.set_btn_e_level(0);
        ifDecodedHolder.set_btn_f_level(0);
        ifDecodedHolder.set_btn_l_level(0);
        ifDecodedHolder.set_btn_r_level(0);
    } else if (TARGET_CH_REACTION_USE_SLOT_C == newVisionReaction) {
        ifDecodedHolder.set_dx(0);
        ifDecodedHolder.set_dy(0);
        ifDecodedHolder.set_btn_a_level(0);
        ifDecodedHolder.set_btn_b_level(0);
        ifDecodedHolder.set_btn_c_level(1);
        ifDecodedHolder.set_btn_d_level(0);
        ifDecodedHolder.set_btn_e_level(0);
        ifDecodedHolder.set_btn_f_level(0);
        ifDecodedHolder.set_btn_l_level(0);
        ifDecodedHolder.set_btn_r_level(0);
    } else if (TARGET_CH_REACTION_SLIP_JUMP_TOWARDS_CH == newVisionReaction) {
        ifDecodedHolder.set_dx(0);
        ifDecodedHolder.set_dy(-2);
        ifDecodedHolder.set_btn_a_level(1);
        ifDecodedHolder.set_btn_b_level(0);
        ifDecodedHolder.set_btn_c_level(0);
        ifDecodedHolder.set_btn_d_level(0);
        ifDecodedHolder.set_btn_e_level(0);
        ifDecodedHolder.set_btn_f_level(0);
        ifDecodedHolder.set_btn_l_level(0);
        ifDecodedHolder.set_btn_r_level(0);
    } else if (TARGET_CH_REACTION_TURNAROUND_MV_BLOCKER == newVisionReaction) {
        bool toEnterFleeingGracePeriod = (currRdfId > (fleeingAnchorRdfId + 1));
        if (inFleeingGracePeriod) {
            int toMoveDirX = 0;
            int toMoveDirY = 0;
            ifDecodedHolder.set_dx(toMoveDirX);
            ifDecodedHolder.set_dy(toMoveDirY);
        } else if (toEnterFleeingGracePeriod) {
            int toMoveDirX = 0;
            int toMoveDirY = 0;
            ifDecodedHolder.set_dx(toMoveDirX);
            ifDecodedHolder.set_dy(toMoveDirY);
            outLastFledRdfId = currRdfId;
            /* 
            [REMINDER] 

            After this assignment to "outLastFledRdfId", we'll have "inFleeingGracePeriod=true" in the next "globalPrimitiveConsts->default_fleeing_grace_period_rdf_cnt()" RenderFrames.

            Once the NPC has the next "currRdfId == fleeingAnchorRdfId", it implies "inFleeingGracePeriod=false && inFleeingGracePeriod=false" thus "TARGET_CH_REACTION_TURNAROUND_MV_BLOCKER" will actually occur. 
            */
        } else {
            int toMoveDirX = 0 < visionDirection.GetX() ? -2 : +2;
            int toMoveDirY = 0;
            if (currIsFlying) {
                if (0 == minGapToJump.vision_alignment()) {
                    // "(strictlyUp || strictlyDown) && holdableBothForwardAndBackward"
                    toMoveDirX = visionDirection.GetX();
                }
                float tolerance = 2 * cc->capsule_half_height();
                float anitGravityAlignmentAbs = fabs(currGapToJump.anti_gravity_alignment());
                if (tolerance < anitGravityAlignmentAbs) {
                    // Too far, just keep flying in the current y-offset
                    toMoveDirY = 0;
                } else if (0 > minGapToJump.anti_gravity_alignment()) {
                    toMoveDirY = (+1);
                } else if (0 < minGapToJump.anti_gravity_alignment()) {
                    toMoveDirY = (-1);
                }
#ifndef NDEBUG
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", flying selfUd=" << selfUd << " has lockingOnUd=" << nextChd->locking_on_ud() << " and turning around, lastFledRdfId=" << outLastFledRdfId << ", pos=(" << currChd.x() << "," << currChd.y() << "), visionDirection=(" << visionDirection.GetX() << ", " << visionDirection.GetY() << "), currChS=" << currChd.ch_state() << ", currFc=" << currChd.frames_in_ch_state() << ", currGapToJump=(" << currGapToJump.vision_alignment() << ", " << currGapToJump.anti_gravity_alignment() << "), minGapToJump=(" << minGapToJump.vision_alignment() << ", " << minGapToJump.anti_gravity_alignment() << "), toHandleMvBlockerUd=" << toHandleMvBlockerUd << ", toMoveDir=(" << toMoveDirX << ", " << toMoveDirY << ")\n";
                Debug::Log(oss.str(), DColor::Yellow);
            } else {
                if (globalPrimitiveConsts->ch_species().wolverine1() == nextChd->species_id()) {
                    std::ostringstream oss;
                    oss << "@currRdfId=" << currRdfId << ", walking selfUd=" << selfUd << " has lockingOnUd=" << nextChd->locking_on_ud() << " and turning around, lastFledRdfId=" << outLastFledRdfId << ", pos=(" << currChd.x() << "," << currChd.y() << "), visionDirection=(" << visionDirection.GetX() << ", " << visionDirection.GetY() << "), currChS=" << currChd.ch_state() << ", currFc=" << currChd.frames_in_ch_state() << ", currGapToJump=(" << currGapToJump.vision_alignment() << ", " << currGapToJump.anti_gravity_alignment() << "), toHandleMvBlockerUd=" << toHandleMvBlockerUd << ", toMoveDir=(" << toMoveDirX << ", " << toMoveDirY << ")\n";
                    Debug::Log(oss.str(), DColor::Yellow);
                }
#endif
            }
            ifDecodedHolder.set_dx(toMoveDirX);
            ifDecodedHolder.set_dy(toMoveDirY);
            outLastFledRdfId = currRdfId;
        }
        ifDecodedHolder.set_btn_a_level(0);
        ifDecodedHolder.set_btn_b_level(0);
        ifDecodedHolder.set_btn_c_level(0);
        ifDecodedHolder.set_btn_d_level(0);
        ifDecodedHolder.set_btn_e_level(0);
        ifDecodedHolder.set_btn_f_level(0);
        ifDecodedHolder.set_btn_l_level(0);
        ifDecodedHolder.set_btn_r_level(0);
    } else if (TARGET_CH_REACTION_JUMP_TOWARDS_CH == newVisionReaction || TARGET_CH_REACTION_JUMP_TOWARDS_MV_BLOCKER == newVisionReaction) {
        // [REMINDER] Not need to consider "currIsFlying" in this case.
        int toMoveDirX = 0 < visionDirection.GetX() ? +2 : -2;
        ifDecodedHolder.set_dx(toMoveDirX);
        ifDecodedHolder.set_dy(0);
        ifDecodedHolder.set_btn_a_level(1);
        ifDecodedHolder.set_btn_b_level(0);
        ifDecodedHolder.set_btn_c_level(0);
        ifDecodedHolder.set_btn_d_level(0);
        ifDecodedHolder.set_btn_e_level(0);
        ifDecodedHolder.set_btn_f_level(0);
        ifDecodedHolder.set_btn_l_level(0);
        ifDecodedHolder.set_btn_r_level(0);
    } else if (TARGET_CH_REACTION_HUNTING_LOSS == newVisionReaction) {
        ifDecodedHolder.set_dx(inheritedDirX);
        ifDecodedHolder.set_dy(inheritedDirY);
        ifDecodedHolder.set_btn_a_level(0);
        ifDecodedHolder.set_btn_b_level(0);
        ifDecodedHolder.set_btn_c_level(0);
        ifDecodedHolder.set_btn_d_level(0);
        ifDecodedHolder.set_btn_e_level(0);
        ifDecodedHolder.set_btn_f_level(0);
        ifDecodedHolder.set_btn_l_level(0);
        ifDecodedHolder.set_btn_r_level(0);
    } else {
        int toMoveDirX = 0, toMoveDirY = 0;
        if ((TARGET_CH_REACTION_STOP_BY_MV_BLOCKER == newVisionReaction || TARGET_CH_REACTION_NOT_ENOUGH_MP == newVisionReaction) || (NpcGoal::NIdle == outNextNpcGoal || NpcGoal::NIdleIfGoHuntingThenPatrol == outNextNpcGoal || NpcGoal::NIdleIfGoHuntingThenPathPatrol == outNextNpcGoal)) {
            toMoveDirX = 0;
            toMoveDirY = 0;
        } else if (0 != toHandleOppoChUd && !selfPositionDiffForOppoChUd.IsNaN()) {
            if (currIsFlying) {
                if (BaseBattleCollisionFilter::IsLengthNearZero(selfPositionDiffForOppoChUd.GetX())) {
                    toMoveDirX = 0;
                } else {
                    if (TARGET_CH_REACTION_FLEE_OPPO == newVisionReaction) {
                        toMoveDirX = 0 < selfPositionDiffForOppoChUd.GetX() ? -2 : +2;
                    } else {
                        toMoveDirX = 0 < selfPositionDiffForOppoChUd.GetX() ? +2 : -2;
                    }
                }
                if (0 == toMoveDirX) {
                    toMoveDirY = 0 < selfPositionDiffForOppoChUd.GetY() ? +2 : -2;
                } else {
                    // [REMINDER] The y-value of "selfPositionDiffForOppoChUd" might've be set to zero in "extractKeyEntitiesInVision" for "UDT_PLAYER/UDT_NPC". 
                    if (!BaseBattleCollisionFilter::IsLengthNearZero(selfPositionDiffForOppoChUd.GetY())) {
                        toMoveDirY = 0 < selfPositionDiffForOppoChUd.GetY() ? +1 : -1;
                    }
                }
            } else {
                if (TARGET_CH_REACTION_FLEE_OPPO == newVisionReaction) {
                    toMoveDirX = 0 < selfPositionDiffForOppoChUd.GetX() ? -2 : +2;
                } else {
                    toMoveDirX = 0 < selfPositionDiffForOppoChUd.GetX() ? +2 : -2;
                }
            }
        } else if (0 != toHandleAllyUd && !selfPositionDiffForAllyUd.IsNaN()) {
            if (NFollowAlly == outNextNpcGoal) {
                // [REMINDER] Don't blindly allow ally following.
                if (currIsFlying) {
                    if (BaseBattleCollisionFilter::IsLengthNearZero(selfPositionDiffForAllyUd.GetX())) {
                        toMoveDirX = 0;
                    } else {
                        toMoveDirX = 0 < selfPositionDiffForAllyUd.GetX() ? +2 : -2;
                    }
                    if (0 == toMoveDirX) {
                        toMoveDirY = 0 < selfPositionDiffForAllyUd.GetY() ? +2 : -2;
                    } else {
                        if (!BaseBattleCollisionFilter::IsLengthNearZero(selfPositionDiffForAllyUd.GetY())) {
                            toMoveDirY = 0 < selfPositionDiffForAllyUd.GetY() ? +1 : -1;
                        }
                    }
                } else {
                    toMoveDirX = 0 < selfPositionDiffForAllyUd.GetX() ? +2 : -2;
                }
            } else {
                toMoveDirX = inheritedDirX;
                toMoveDirY = inheritedDirY;
            }
        } else {
            toMoveDirX = inheritedDirX;
            toMoveDirY = inheritedDirY;
        }
       
        // It's important to unset "BtnALevel" if no proactive jump is implied by vision reaction, otherwise its value will remain even after execution and sanitization
        ifDecodedHolder.set_dx(toMoveDirX);
        ifDecodedHolder.set_dy(toMoveDirY);
        ifDecodedHolder.set_btn_a_level(0);
        ifDecodedHolder.set_btn_b_level(0);
        ifDecodedHolder.set_btn_c_level(0);
        ifDecodedHolder.set_btn_d_level(0);
        ifDecodedHolder.set_btn_e_level(0);
        ifDecodedHolder.set_btn_f_level(0);
        ifDecodedHolder.set_btn_l_level(0);
        ifDecodedHolder.set_btn_r_level(0);
    }

    uint64_t newCachedCueCmd = BaseBattleCollisionFilter::encodeInput(ifDecodedHolder);
    outCmd = newCachedCueCmd;
}

/* No lock, no aim: a stale "aiming_q" must not survive the commitment it belonged to. */
void BlackShooter2NpcReaction::onTargetLockReleased(CharacterDownsync* nextChd) const {
    nextChd->set_aiming_q_x(0);
    nextChd->set_aiming_q_y(0);
    nextChd->set_aiming_q_z(0);
    nextChd->set_aiming_q_w(1);
}
