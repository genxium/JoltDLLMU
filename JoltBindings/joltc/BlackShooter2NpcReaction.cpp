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
    } else if (0 < currChd.frames_to_recover()) {
        /* A committed shot keeps its telegraph even though the MP was already spent. */
        /*
        Committed to a skill already, possibly with the round still in the barrel. Declaring a flee here would stamp
        "last_fled_rdf_id" on every shot ("BaseNpcReaction" does that for FLEE), so the NPC would start running away the
        moment its recovery ends -- turning around and dragging the aiming ray with it -- even with plenty of MP.
        */
        newVisionReaction = TARGET_CH_REACTION_UNCHANGED;
    } else {
        newVisionReaction = TARGET_CH_REACTION_FLEE_OPPO;
    }

    /*
    Whether the frontend should draw this character's aiming ray. It is the shot-taking intent itself, so a shooter that
    runs away instead of firing (the branch above picks FLEE when it cannot pay the MP, or has none left) stops
    telegraphing immediately -- the lock alone cannot express that, it stays set for as long as the target is handled.
    */
    const bool willingToShoot = (0 < currChd.frames_to_recover()) || (targetSkillConfig.mp_delta() <= currChd.mp());
    nextChd->set_aiming_ray_wanted(willingToShoot);

    /*
    [AIMING] The aim is latched while the character is committed to an action. "frames_to_recover" is armed on the
    very rdf a skill fires, and that rdf's round keeps the "aiming_q" it was emitted with -- a projectile only starts
    moving "startup_frames" later (see "BaseBattle::elapse1RdfForBl"), so re-aiming through a 120-rdf wind-up swings
    the telegraph ray and the client's aim arm away from a direction the round can no longer take. Testing "nextChd"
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
A shot that has not left the barrel yet must hold the lock, and with it the aiming ray and the client's aim arm: damage
taken mid-wind-up replaces the skill's remaining recovery with hitstun, so "frames_to_recover" can run out while the
round is still in "StartUp".

The window is read from the character's own active skill instead of from the live bullet list, which would cost a scan
per character per rdf: a skill's shot is spawned on the rdf the character enters the skill and stays in "StartUp" until
its bullet config's "startup_frames" pass, so "frames_in_ch_state" counts the same rdfs as the bullet's
"frames_in_bl_state".
*/
bool BlackShooter2NpcReaction::holdsCommittedShot(const BaseBattleCollisionFilter* baseBattleFilter, const CharacterConfig* cc, const CharacterDownsync& currChd) const {
    if (nullptr == baseBattleFilter || nullptr == cc || !cc->aiming_ray_at_target() || 0 >= currChd.frames_in_ch_state()) {
        return false;
    }
    const Skill* activeSkill = nullptr;
    const BulletConfig* activeBlConfig = nullptr;
    baseBattleFilter->FindBulletConfig(currChd.active_skill_id(), currChd.active_skill_hit(), activeSkill, activeBlConfig, globalConfigConsts->skill_configs());
    return nullptr != activeBlConfig && currChd.frames_in_ch_state() <= activeBlConfig->startup_frames();
}

/* No lock, no aim: a stale "aiming_q" must not survive the commitment it belonged to. */
void BlackShooter2NpcReaction::onTargetLockReleased(CharacterDownsync* nextChd) const {
    nextChd->set_aiming_ray_wanted(false);
    nextChd->set_aiming_q_x(0);
    nextChd->set_aiming_q_y(0);
    nextChd->set_aiming_q_z(0);
    nextChd->set_aiming_q_w(1);
}
