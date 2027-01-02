#include "DemonFireSlimeNpcReaction.h"

#include <cmath>
#include <cstdint>

namespace {

enum class DfsAction : uint8_t {
    None,
    Cleave,
    FireBreath,
    Advance,
    LeapSlam,
    LeapSlamDescending,
    MagicFormation,
};

// Must match PbSkillsOverride.DemonFireSlimeMagicFormation1Id (the go-wild tornado skill).
// The reaction reads each skill's MpDelta from the replicated config instead of hard-coding its cost.
constexpr uint32_t dDfsMagicFormationSkillId = 1052u;
constexpr uint32_t dDfsLeapSlamAscendingSkillId = 1053u;
constexpr uint32_t dDfsFireBreathSkillId = 1047u;

// Reactive rolls must be pure functions of replicated state because the reaction object is shared per species.
inline uint32_t dfsRoll(const int32_t rdfId, const uint64_t selfUd) {
    uint32_t x = static_cast<uint32_t>(rdfId) ^ static_cast<uint32_t>(selfUd >> 17) ^ (static_cast<uint32_t>(selfUd) * 2654435761u);
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

inline bool dfsPressureWindowOpen(const int32_t rdfId, const uint64_t selfUd, const bool enraged) {
    const uint32_t cycle = enraged ? 45u : 60u;
    const uint32_t openFrom = enraged ? 30u : 48u;
    return openFrom <= ((static_cast<uint32_t>(rdfId) + static_cast<uint32_t>(selfUd)) % cycle);
}

// World-unit bands for this 32 px/unit roster. LeapSlam answers a hostile projectile in vision (approaching
// bullets when a live target is locked in front, and any qualifying in-vision bullet without target lock or
// heading requirements) and a close target above the boss (a jump-in), before DragonPunch or Cleave. Close-up
// melee uses deterministic pressure windows. FireBreath is a DragonPunch response: only a target closing in from
// the front inside the whip's reach can trigger it. The boss otherwise keeps advancing; its abilities are
// reactive instead of random gap-closers.
// HP<=50% keeps the enraged cadence: wider close range, shorter/more frequent pressure window, longer
// DragonPunch reach and an immediate reaction roll (normal opens one eligible rdf in three). HP<=20% is
// handled separately as the go-wild super.
inline DfsAction dfsChooseAction(const int32_t rdfId, const uint64_t selfUd, const float absDx, const float selfHeight, const float opponentRelativeY, const bool enraged, const bool leapSlamAffordable, const bool fireBreathAffordable, const bool opponentIncomingFromFront) {
    const float closeRange = enraged ? 2.55f : 2.35f;
    const float dragonPunchRange = enraged ? 4.75f : 4.25f;
    if (leapSlamAffordable && absDx <= closeRange && opponentRelativeY > 0.1f * selfHeight) {
        // A melee jump-in is not a hostile Bullet to counter, but it is still an airborne close target.
        return DfsAction::LeapSlam;
    }

    if (fireBreathAffordable && opponentIncomingFromFront && absDx <= dragonPunchRange) {
        const uint32_t roll = dfsRoll(rdfId, selfUd);
        if (enraged || 0u == roll % 3u) {
            return DfsAction::FireBreath;
        }
    }

    if (absDx <= closeRange) {
        if (!dfsPressureWindowOpen(rdfId, selfUd, enraged)) {
            if (!leapSlamAffordable && !fireBreathAffordable) {
                // Nothing left to save MP for: keep advancing instead of idling through the closed pressure window.
                return DfsAction::Advance;
            }
            return DfsAction::None;
        }
        return DfsAction::Cleave;
    }

    return DfsAction::Advance;
}

inline bool dfsButtonClear(const CharacterDownsync& chd) {
    return 0 == chd.btn_b_holding_rdf_cnt() && 0 == chd.btn_c_holding_rdf_cnt() && 0 == chd.btn_e_holding_rdf_cnt() && 0 == chd.btn_f_holding_rdf_cnt();
}

// The hostile bullets this boss counters: live projectiles that are not melee swings, terrain spikes or summon
// carriers. The vision query only registers Active bullets, so the StartUp check is only for direct callers.
inline bool dfsIsCounterableOppoBullet(const Bullet& bl) {
    if (BulletState::StartUp != bl.bl_state() && BulletState::Active != bl.bl_state()) return false;
    const auto& allSkillConfigs = globalConfigConsts->skill_configs();
    const auto skillIt = allSkillConfigs.find(bl.skill_id());
    if (skillIt == allSkillConfigs.end()) return false;
    const int hitIndex = bl.active_skill_hit();
    if (1 > hitIndex || hitIndex > skillIt->second.hits_size()) return false;
    const auto bType = skillIt->second.hits(hitIndex - 1).b_type();
    return BulletType::Melee != bType && BulletType::Summon != bType && BulletType::TerrainMelee != bType;
}

inline void dfsEncodeAction(const DfsAction action, uint64_t& outCmd) {
    InputFrameDecoded nextInput;
    switch (action) {
    case DfsAction::Cleave:
        nextInput.set_btn_b_level(1);
        break;
    case DfsAction::FireBreath:
        nextInput.set_dy(-2);
        nextInput.set_btn_b_level(1);
        break;
    case DfsAction::LeapSlam:
        nextInput.set_btn_f_level(1);
        break;
    case DfsAction::LeapSlamDescending:
        nextInput.set_dy(-2);
        nextInput.set_btn_b_level(1);
        break;
    case DfsAction::MagicFormation:
        nextInput.set_btn_c_level(1);
        break;
    default:
        return;
    }
    outCmd = BaseBattleCollisionFilter::encodeInput(nextInput);
}

} // namespace

bool DemonFireSlimeNpcReaction::isVisionOppoBulletCounterCandidate(const Bullet& bl, const CharacterDownsync& currChd) const {
    if (!dfsIsCounterableOppoBullet(bl)) return false;
    const float toSelfX = currChd.x() - bl.x();
    const float toSelfY = currChd.y() - bl.y();
    return 0.0f < toSelfX * bl.vel_x() + toSelfY * bl.vel_y();
}

bool DemonFireSlimeNpcReaction::isVisionOppoAnyBulletCandidate(const Bullet& bl, const CharacterDownsync&) const {
    // The in-vision anti-bullet path does not care which way the bullet is heading or who the boss has locked;
    // the approaching-bullet path above still runs first when a live target is locked in front.
    return dfsIsCounterableOppoBullet(bl);
}

int DemonFireSlimeNpcReaction::deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe) {
    // Keep BaseNpcReaction's target lock and facing; postStepDeriveNpcVisionReaction overrides the base movement
    // whenever the boss commits to an action, so target range never defaults to a slow walk-up.
    return BaseNpcReaction::deriveNpcVisionReactionAgainstOppoChUd(rdfId, baseBattleFilter, selfNpcCollider, selfNpcBodyID, selfNpcUd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionDirection, toHandleOppoChUd, selfNpcPositionDiffForOppoChUd, outOpponentBehindMe, outOpponentAboveMe, outOpponentIsAttacking, outOpponentIsFacingMe);
}

void DemonFireSlimeNpcReaction::postStepDeriveNpcVisionReaction(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, ReusableHashMap<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, const NpcCharacterDownsync* nextself, const CH_COLLIDER_T* selfCollider, const BodyID& selfBodyID, const uint64_t selfUd, const NpcGoal currNpcGoal, const uint64_t currNpcCachedCueCmd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, NpcGoal& outNextNpcGoal, uint64_t& outCmd, int& outLastFledRdfId) {
    BaseNpcReaction::postStepDeriveNpcVisionReaction(currRdfId, mvIntentionNorm, antiGravityNorm, gravityMagnitude, currBulletsMap, biNoLock, narrowPhaseQuery, baseBattleFilter, bplf, olf, nextself, selfCollider, selfBodyID, selfUd, currNpcGoal, currNpcCachedCueCmd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, outNextNpcGoal, outCmd, outLastFledRdfId);

    // Ascending LeapSlam is its own active skill now. The Demon only watches that active skill for the apex:
    // vel_y crossing zero means gravity has stopped the rise (or a ceiling stopped it early). Sending down+B
    // selects the Ascending hit's cancel-transit, which starts the Descending skill.
    if (dDfsLeapSlamAscendingSkillId == currChd.active_skill_id()) {
        if (0 < currChd.frames_in_ch_state() && 0.0f >= currChd.vel_y()) {
            dfsEncodeAction(DfsAction::LeapSlamDescending, outCmd);
        }
        return;
    }

    if (0 >= currChd.hp() || currEffInAir || cvInAir || !nonAttackingSet.count(currChd.ch_state())) {
        return;
    }
    if (0 < currChd.frames_to_recover() || globalPrimitiveConsts->no_skill() != currChd.active_skill_id()) {
        return;
    }

    if (!dfsButtonClear(currChd)) {
        // A jammed button must first observe one clear rdf or the next press becomes pattern_hold_b.
        return;
    }

    const auto& allSkillConfigs = globalConfigConsts->skill_configs();
    const uint64_t oppUd = nextChd->locking_on_ud();
    const CharacterDownsync* opp = (0 != oppUd) ? baseBattleFilter->immutableCurrChdPtrFromUd(oppUd) : nullptr;
    const float dx = (nullptr != opp) ? (opp->x() - currChd.x()) : 0.0f;
    const bool hasFrontOppo = nullptr != opp && 0 < opp->hp() && dx * currChdFacing.GetX() > 0.0f;
    const float absDx = std::abs(dx);
    const bool enraged = currChd.hp() * 2 <= cc->hp();
    const float goWildThreshold = cc->hp_ratio_threshold_to_go_wild();
    const bool goWild = 0 < cc->hp() && 0.0f < goWildThreshold && currChd.hp() < cc->hp() * goWildThreshold;
    const auto magicFormationSkillIt = allSkillConfigs.find(dDfsMagicFormationSkillId);
    if (hasFrontOppo && goWild && magicFormationSkillIt != allSkillConfigs.end()
        && currChd.mp() >= magicFormationSkillIt->second.mp_delta()) {
        // Below20% HP the tornado is the go-wild super, independent of any incoming bullet and taking
        // priority over cheaper reactions while its all-in MP cost is affordable.
        dfsEncodeAction(DfsAction::MagicFormation, outCmd);
        return;
    }

    const auto leapSlamSkillIt = allSkillConfigs.find(dDfsLeapSlamAscendingSkillId);
    const bool leapSlamAffordable = leapSlamSkillIt != allSkillConfigs.end()
        && currChd.mp() >= leapSlamSkillIt->second.mp_delta();
    NpcVisionBulletResult* visionBulletResult = (nullptr != baseBattleFilter ? baseBattleFilter->mutableNpcVisionBulletResult(selfUd) : nullptr);
    const uint64_t visionOppoBulletUd = (nullptr != visionBulletResult ? visionBulletResult->oppoBulletUd : 0);
    const uint64_t visionOppoAnyBulletUd = (nullptr != visionBulletResult ? visionBulletResult->oppoAnyBulletUd : 0);
    // Committing to counter a bullet also makes its offender the revenge target: the base pass re-acquires
    // that character even when it is outside the forward vision cone, turns toward it and chases it.
    const auto requestRevengeOnBulletOffender = [&](const uint64_t bulletUd) {
        if (nullptr == visionBulletResult || 0 == bulletUd) return;
        auto bulletIt = currBulletsMap.find(bulletUd);
        if (bulletIt == currBulletsMap.end() || nullptr == bulletIt->second) return;
        const uint64_t offenderUd = bulletIt->second->offender_ud();
        const uint64_t offenderUdt = BaseBattleCollisionFilter::getUDT(offenderUd);
        if (UDT_PLAYER != offenderUdt && UDT_NPC != offenderUdt) return;
        visionBulletResult->counterRevengeOppoUd = offenderUd;
    };
    if (hasFrontOppo && leapSlamAffordable && 0 != visionOppoBulletUd) {
        // Bullet vision reaction: leap at an approaching hostile projectile and slam back down.
        requestRevengeOnBulletOffender(visionOppoBulletUd);
        dfsEncodeAction(DfsAction::LeapSlam, outCmd);
        return;
    }
    if (leapSlamAffordable && 0 != visionOppoAnyBulletUd) {
        // In-vision anti-bullet path: any hostile non-Melee/non-TerrainMelee/non-Summon bullet that entered
        // vision triggers the leap regardless of target lock, target facing or the bullet's heading. This is
        // the fallback for bullets that never satisfy the approaching-bullet path above.
        requestRevengeOnBulletOffender(visionOppoAnyBulletUd);
        dfsEncodeAction(DfsAction::LeapSlam, outCmd);
        return;
    }

    if (!hasFrontOppo) {
        return;
    }

    const auto fireBreathSkillIt = allSkillConfigs.find(dDfsFireBreathSkillId);
    const bool fireBreathAffordable = fireBreathSkillIt != allSkillConfigs.end()
        && currChd.mp() >= fireBreathSkillIt->second.mp_delta();
    const float selfHeight = 2.0f * (cc->capsule_half_height() + cc->capsule_radius());
    const bool opponentIncomingFromFront = dx * opp->vel_x() < 0.0f;
    const DfsAction action = dfsChooseAction(currRdfId, selfUd, absDx, selfHeight, opp->y() - currChd.y(), enraged, leapSlamAffordable, fireBreathAffordable, opponentIncomingFromFront);
    if (DfsAction::Advance == action) {
        // Keep BaseNpcReaction's walking cue, and keep walking until the close-range stance takes over.
        return;
    }
    if (DfsAction::None == action) {
        // Hold the close-range stance while MP is still available for a reactive counter.
        outCmd = 0;
        return;
    }
    dfsEncodeAction(action, outCmd);
}
