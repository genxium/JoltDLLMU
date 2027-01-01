#ifndef PB_CONSTS_H
#define PB_CONSTS_H 1

#include <google/protobuf/arena.h>
#include "serializable_data.pb.h"
#include "joltc_export.h"
#include <set>
#include <utility>
#include <unordered_set>
#include <unordered_map>

using namespace jtshared;

// Run-scoped attribute powerup bits, shared with "AttrPowerupUtil.cs" (frontend). They live on
// "CharacterDownsync.attr_powerup_state" and are seeded from "CharacterBattleSpecificConfig.attr_powerup_state".
const uint64_t ATTR_POWERUP_MAX_HP_PLUS20 = 1ULL << 0;
const uint64_t ATTR_POWERUP_SUPER_CHARGE_PLUS1 = 1ULL << 1;
const uint64_t ATTR_POWERUP_HPSMALL_HEAL_PLUS10 = 1ULL << 2;

// Reflecting Pool trading chest: a Pattern-F interaction whose window stays open for one choice/cancel.
// Trigger types in maps use the runtime TRT ids from "PbPrimitives.cs" (ByPatternF is 4); 10 is the next free id.
const uint32_t TRT_REFLECTING_POOL = 10;
// Bits 12..14 of a 64-bit command carry the chosen option (1..3 -> option 0..2); bit 15 carries cancel.
// Bits 0..11 are the existing direction/button layout, so the wire input frame is unchanged.
const uint64_t SHOP_CMD_CHOICE_SHIFT = 12;
const uint64_t SHOP_CMD_CHOICE_MASK = 7ULL << SHOP_CMD_CHOICE_SHIFT;
const uint64_t SHOP_CMD_CANCEL_BIT = 1ULL << 15;
// Fallback only: each injected shop TriggerConfigFromTiled carries its open-window timeout in RecoveryFrames
// (OnlineArenaBattleConfig.ReflectingPoolOpenTimeoutSeconds = 30 s by default for Arena; Story 60 s, paused while open).
const int REFLECTING_POOL_OPEN_TIMEOUT_FRAMES = 30 * 60;

extern JOLTC_EXPORT const PrimitiveConsts* globalPrimitiveConsts;
extern JOLTC_EXPORT const ConfigConsts* globalConfigConsts;
extern JOLTC_EXPORT std::unordered_set<uint32_t> waivingConstraintHelperTpts;
extern JOLTC_EXPORT std::unordered_map<int32_t, int> inputPatternToSlotIndex; // input pattern id -> "CharacterDownsync.inventory_slots" index

const std::unordered_set<CharacterState> onWallSet = {
    OnWallIdle1, 
    OnWallAtk1, 
};

const std::unordered_set<CharacterState> proactiveJumpingSet = {
    InAirIdle1ByJump,
    InAirIdle1ByWallJump,
    InAirIdle2ByJump,
    InAirIdle1BySlipJump,
};

const std::unordered_set<CharacterState> inAirSet = {
    InAirIdle1NoJump,
    InAirIdle1ByJump,
    InAirIdle1ByWallJump,
    InAirIdle2ByJump,
    InAirIdle1BySlipJump,
    InAirAtk1,
    InAirAtk2,
    InAirAtk6,
    BlownUp1,
    OnWallIdle1,
    OnWallAtk1,
    InAirDashing,
    InAirBackDashing,
    InAirWalking,
};

const std::unordered_set<CharacterState> atkedSet = {
    Atked1,
    CrouchAtked1,
};

const std::unordered_set<CharacterState> noOpSet = {
    BlownUp1,
    LayDown1,
    // [WARNING] During the invincible frames of GetUp1, the player is allowed to take any action
    Dying,
    Dimmed,
    Awaking,
};

const std::unordered_set<CharacterState> walkingSet = {
    Walking,
    WalkingAtk1,
    WalkingAtk1_Charging,
    WalkingAtk4,

    BackWalking,
    CrouchWalking,

    InAirWalking,
    InAirWalkingAtk1,
    InAirWalkingAtk1_Charging,
    InAirWalkingAtk4,
};

const std::unordered_set<CharacterState> walkingAtkSet = {
    WalkingAtk1,
    WalkingAtk1_Charging,
    WalkingAtk4,

    InAirWalkingAtk1,
    InAirWalkingAtk1_Charging,
    InAirWalkingAtk4,
};

const std::unordered_set<CharacterState> invincibleSet = {
    BlownUp1,
    LayDown1,
    GetUp1,
    Dying,
    TransformingInto
};

const std::unordered_set<CharacterState> nonAttackingSet = {
    Idle1,
    Walking,
    WalkingAtk1_Charging,
    InAirWalkingAtk1_Charging,
    Atk1_Charging,
    BackWalking, 
    Dashing,
    BackDashing,
    Sliding,
    InAirIdle1NoJump,
    InAirIdle1ByJump,
    InAirIdle1ByWallJump,
    InAirIdle2ByJump,
    InAirIdle1BySlipJump,
    InAirDashing,
    InAirWalking,
    InAirBackDashing,
    OnWallIdle1,
    OnWallAtk1_Charging,
    CrouchIdle1,
    CrouchAtk1_Charging,
    GetUp1,
    Def1, 
    Atked1,
    InAirAtk1_Charging,
    CrouchWalking,
    BlownUp1,
    LayDown1,
    Dying,
    Dimmed, 
    TransformingInto,
    Awaking,
    Parried
};

const std::unordered_set<CharacterState> shrinkedSizeSet = {
    BlownUp1,
    LayDown1,
    InAirIdle1NoJump,
    InAirIdle1ByJump,
    InAirIdle2ByJump,
    InAirIdle1ByWallJump,
    InAirIdle1BySlipJump,
    InAirDashing,
    InAirAtk1,
    InAirAtk2,
    InAirAtk6,
    InAirWalking,
    OnWallIdle1,
    Sliding,
    Dashing,
    CrouchIdle1,
    CrouchAtk1,
    /*
    // [WARNING] Intentionally NOT added here.
    BackDashing,
    InAirBackDashing,
    */
};

const std::unordered_set<NpcGoal> temptingToMoveNpcGoalSet = {
    NPatrol, 
    NPathPatrol, 
    NHuntThenIdle,
    NHuntThenPatrol,
    NHuntThenPathPatrol,
    NHuntThenFollowAlly,
};

const std::unordered_set<TriggerState> trSubCycleStates = {
    TriggerState::TrSubCycleReady,
    TriggerState::TrSubCycleCoolingDown,
    TriggerState::TrSubCycleCooledDown,
    TriggerState::TrSubCycleExhausted,
};

const std::unordered_set<TriggerState> trActiveSubCycleStates = {
    TriggerState::TrSubCycleReady,
    TriggerState::TrSubCycleCooledDown,
};

const std::unordered_set<TriggerState> trMainCycleStates = {
    TriggerState::TrReady,
    TriggerState::TrCoolingDown,
    TriggerState::TrCooledDown,
    TriggerState::TrExhausted,
    TriggerState::TrExhaustedYetListening,
};

const std::unordered_set<TriggerState> trActiveMainCycleStates = {
    TriggerState::TrReady,
    TriggerState::TrCooledDown,
    TriggerState::TrExhaustedYetListening,
};

typedef struct ChStatePairHasher {
    std::size_t operator()(const std::pair<CharacterState, CharacterState>& v) const {
        return std::hash<CharacterState>()(v.first) ^ std::hash<CharacterState>()(v.second);
    }
} ChStatePairHasher;

const std::unordered_set<std::pair<CharacterState, CharacterState>, ChStatePairHasher> lowerPartForwardTransitionSet = {
    std::make_pair<CharacterState, CharacterState>(Walking, WalkingAtk1),
    std::make_pair<CharacterState, CharacterState>(Walking, WalkingAtk4),
    std::make_pair<CharacterState, CharacterState>(Walking, WalkingAtk1_Charging),

    std::make_pair<CharacterState, CharacterState>(InAirWalking, InAirWalkingAtk1),
    std::make_pair<CharacterState, CharacterState>(InAirWalking, InAirWalkingAtk4),
    std::make_pair<CharacterState, CharacterState>(InAirWalking, InAirWalkingAtk1_Charging),
};

const std::unordered_set<std::pair<CharacterState, CharacterState>, ChStatePairHasher> lowerPartReverseTransitionSet = {
    std::make_pair<CharacterState, CharacterState>(WalkingAtk1, Walking),
    std::make_pair<CharacterState, CharacterState>(WalkingAtk4, Walking),
    std::make_pair<CharacterState, CharacterState>(WalkingAtk1_Charging, Walking),

    std::make_pair<CharacterState, CharacterState>(InAirWalkingAtk1, InAirWalking),
    std::make_pair<CharacterState, CharacterState>(InAirWalkingAtk4, InAirWalking),
    std::make_pair<CharacterState, CharacterState>(InAirWalkingAtk1_Charging, InAirWalking),
};

const std::unordered_set<std::pair<CharacterState, CharacterState>, ChStatePairHasher> lowerPartInheritTransitionSet = {
    std::make_pair<CharacterState, CharacterState>(WalkingAtk1_Charging, WalkingAtk1),
    std::make_pair<CharacterState, CharacterState>(WalkingAtk1, WalkingAtk1_Charging),

    std::make_pair<CharacterState, CharacterState>(InAirWalkingAtk1_Charging, InAirWalkingAtk1),
    std::make_pair<CharacterState, CharacterState>(InAirWalkingAtk1, InAirWalkingAtk1_Charging),
};

const std::unordered_set<TrapState> terrainSpikeAllowedTrapStateSet = {
    TrapState::TpIdle,
    TrapState::TpWalking,
    TrapState::TpActivated,
};

#endif
