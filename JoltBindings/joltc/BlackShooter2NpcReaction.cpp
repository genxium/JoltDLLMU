#include "BlackShooter2NpcReaction.h"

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
    } else {
        newVisionReaction = TARGET_CH_REACTION_FLEE_OPPO;
    }

    {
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
