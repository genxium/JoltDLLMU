#include "DemonFireSlimeNpcReaction.h"

#include <cmath>
#include <cstdint>

namespace {

enum class DfsAction : uint8_t {
    None,
    Cleave,
    Smash,
    FireBreath,
    CastSpell,
    LeapSlam,
    Inferno,
};

// The reaction object is shared per species, so attack choice must be a pure function of replicated state.
inline uint32_t dfsRoll(const int32_t rdfId, const uint64_t selfUd) {
    uint32_t x = static_cast<uint32_t>(rdfId) ^ static_cast<uint32_t>(selfUd >> 17) ^ (static_cast<uint32_t>(selfUd) * 2654435761u);
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// World-unit bands for this 32 px/unit roster. The idle step between skills lets target distance change first.
inline DfsAction dfsChooseAction(const int32_t rdfId, const uint64_t selfUd, const float absDx, const bool enraged) {
    const float closeRange = enraged ? 2.55f : 2.35f;
    const float midRange = enraged ? 5.8f : 5.3f;
    if (absDx > midRange) {
        return DfsAction::None;
    }

    const uint32_t roll = dfsRoll(rdfId, selfUd);
    if (absDx <= closeRange) {
        if (enraged) {
            return (0u == (roll & 1u)) ? DfsAction::Cleave : DfsAction::Smash;
        }
        return (0u == (roll % 3u)) ? DfsAction::Smash : DfsAction::Cleave;
    }

    if (enraged) {
        return (0u == (roll % 3u)) ? DfsAction::FireBreath : DfsAction::LeapSlam;
    }
    switch (roll % 3u) {
    case 0u:
        return DfsAction::LeapSlam;
    case 1u:
        return DfsAction::FireBreath;
    default:
        return DfsAction::CastSpell;
    }
}

inline bool dfsButtonClear(const CharacterDownsync& chd) {
    return 0 == chd.btn_b_holding_rdf_cnt() && 0 == chd.btn_c_holding_rdf_cnt() && 0 == chd.btn_e_holding_rdf_cnt() && 0 == chd.btn_f_holding_rdf_cnt();
}

inline void dfsEncodeAction(const DfsAction action, uint64_t& outCmd) {
    InputFrameDecoded nextInput;
    switch (action) {
    case DfsAction::Cleave:
        nextInput.set_btn_b_level(1);
        break;
    case DfsAction::Smash:
        nextInput.set_dy(2);
        nextInput.set_btn_b_level(1);
        break;
    case DfsAction::FireBreath:
        nextInput.set_dy(-2);
        nextInput.set_btn_b_level(1);
        break;
    case DfsAction::CastSpell:
        nextInput.set_btn_e_level(1);
        break;
    case DfsAction::LeapSlam:
        nextInput.set_btn_f_level(1);
        break;
    case DfsAction::Inferno:
        nextInput.set_btn_c_level(1);
        break;
    default:
        return;
    }
    outCmd = BaseBattleCollisionFilter::encodeInput(nextInput);
}

} // namespace

int DemonFireSlimeNpcReaction::deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe) {
    // Keep BaseNpcReaction's target lock, facing, and FOLLOW movement; the dedicated attack input is applied in
    // postStepDeriveNpcVisionReaction after the base has encoded the chase movement.
    return BaseNpcReaction::deriveNpcVisionReactionAgainstOppoChUd(rdfId, baseBattleFilter, selfNpcCollider, selfNpcBodyID, selfNpcUd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionDirection, toHandleOppoChUd, selfNpcPositionDiffForOppoChUd, outOpponentBehindMe, outOpponentAboveMe, outOpponentIsAttacking, outOpponentIsFacingMe);
}

void DemonFireSlimeNpcReaction::postStepDeriveNpcVisionReaction(int currRdfId, const Vec3& mvIntentionNorm, const Vec3& antiGravityNorm, const float gravityMagnitude, ReusableHashMap<uint64_t, const Bullet*>& currBulletsMap, const BodyInterface* biNoLock, const NarrowPhaseQuery* narrowPhaseQuery, const BaseBattleCollisionFilter* baseBattleFilter, const DefaultBroadPhaseLayerFilter& bplf, const DefaultObjectLayerFilter& olf, const NpcCharacterDownsync* nextself, const CH_COLLIDER_T* selfCollider, const BodyID& selfBodyID, const uint64_t selfUd, const NpcGoal currNpcGoal, const uint64_t currNpcCachedCueCmd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, NpcGoal& outNextNpcGoal, uint64_t& outCmd, int& outLastFledRdfId) {
    BaseNpcReaction::postStepDeriveNpcVisionReaction(currRdfId, mvIntentionNorm, antiGravityNorm, gravityMagnitude, currBulletsMap, biNoLock, narrowPhaseQuery, baseBattleFilter, bplf, olf, nextself, selfCollider, selfBodyID, selfUd, currNpcGoal, currNpcCachedCueCmd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, outNextNpcGoal, outCmd, outLastFledRdfId);

    if (0 >= currChd.hp() || currEffInAir || cvInAir || !nonAttackingSet.count(currChd.ch_state())) {
        return;
    }
    if (0 < currChd.frames_to_recover() || globalPrimitiveConsts->no_skill() != currChd.active_skill_id()) {
        return;
    }

    const uint64_t oppUd = nextChd->locking_on_ud();
    if (0 == oppUd) {
        return;
    }
    const CharacterDownsync* opp = baseBattleFilter->immutableCurrChdPtrFromUd(oppUd);
    if (nullptr == opp || 0 >= opp->hp()) {
        return;
    }

    const float dx = opp->x() - currChd.x();
    if (dx * currChdFacing.GetX() <= 0.0f) {
        return;
    }
    if (!dfsButtonClear(currChd)) {
        // A jammed button must first observe one clear rdf or the next press becomes pattern_hold_b.
        return;
    }

    const float absDx = std::abs(dx);
    const bool enraged = currChd.hp() * 2 <= cc->hp();
    if (0 < cc->hp()
        && 0.0f < cc->hp_ratio_threshold_to_go_wild()
        && currChd.hp() < cc->hp() * cc->hp_ratio_threshold_to_go_wild()
        && 0 < currChd.super_atk_gauge().quota()) {
        dfsEncodeAction(DfsAction::Inferno, outCmd);
        return;
    }

    const DfsAction action = dfsChooseAction(currRdfId, selfUd, absDx, enraged);
    if (DfsAction::None != action) {
        dfsEncodeAction(action, outCmd);
    }
}
