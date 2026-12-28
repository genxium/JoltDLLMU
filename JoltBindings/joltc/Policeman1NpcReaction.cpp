#include "Policeman1NpcReaction.h"

int Policeman1NpcReaction::deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe) {

    int newVisionReaction = BaseNpcReaction::deriveNpcVisionReactionAgainstOppoChUd(rdfId, baseBattleFilter, selfNpcCollider, selfNpcBodyID, selfNpcUd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionDirection, toHandleOppoChUd, selfNpcPositionDiffForOppoChUd, outOpponentBehindMe, outOpponentAboveMe, outOpponentIsAttacking, outOpponentIsFacingMe);

    const CharacterDownsync* rhsCurrChd = baseBattleFilter->immutableCurrChdPtrFromUd(toHandleOppoChUd);
    if (nullptr == rhsCurrChd) {
        return newVisionReaction;
    }

    float candAbsX = std::abs(selfNpcPositionDiffForOppoChUd.GetX());
    auto& ccs = globalConfigConsts->character_configs();
    auto& rhsCc = ccs.at(rhsCurrChd->species_id());

    auto refAbsDx = (cc->capsule_radius()+rhsCc.capsule_radius());
    bool closeEnoughForMelee = candAbsX <= (10*cc->capsule_radius()+refAbsDx);

    auto* initSkillDict = &(cc->init_skill_transit());
    const google::protobuf::Map<uint32, Skill>& skillConfigs = globalConfigConsts->skill_configs();
    int encodedPattern = BaseBattleCollisionFilter::EncodePatternForInitSkill(globalPrimitiveConsts->pattern_b(), currEffInAir, false, false, false, false, false, false, false);
    uint32 targetSkillId = initSkillDict->at(encodedPattern);
    const Skill& targetSkillConfig = skillConfigs.at(targetSkillId);

    // Police does not chase empty-handed: while the Atk1 magazine has no round for the next shot, hold
    // position and let the timed magazine refill instead of using FOLLOW to walk up to the opponent.
    // TARGET_CH_REACTION_NOT_ENOUGH_MP is the base reaction's "cannot shoot -> pause in place" state: its
    // movement path zeroes direction + buttons and sets NIdleIfGoHuntingThenPatrol until the magazine is back.
    bool waitingForAmmo = (
        cc->atk1_uses_magazine()
        && 0 < targetSkillConfig.atk1_magazine_delta()
        && currChd.has_atk1_magazine()
        && currChd.atk1_magazine().quota() < targetSkillConfig.atk1_magazine_delta()
    );
    if (waitingForAmmo) {
        return TARGET_CH_REACTION_NOT_ENOUGH_MP;
    }

    if (0 >= currChd.frames_to_recover() && targetSkillConfig.mp_delta() <= currChd.mp()) {
        if (outOpponentBehindMe) {
            newVisionReaction = TARGET_CH_REACTION_FOLLOW;
        } else if (closeEnoughForMelee) {
            newVisionReaction = TARGET_CH_REACTION_USE_MELEE;
        } else {
            newVisionReaction = TARGET_CH_REACTION_FOLLOW;
        }
    } else {
        // Police never flees: while recovering, or if a future skill cannot be paid for, keep the current
        // reaction instead of BlackShooter1's FLEE_OPPO (which stamped a flee timer and turned the officer away).
        newVisionReaction = TARGET_CH_REACTION_UNCHANGED;
    }
    return newVisionReaction;
}
