#include "joltc_api.h"

// The Jolt headers don't include Jolt.h. Always include Jolt.h before including any other Jolt header.
// You can use Jolt.h in your precompiled header to speed up compilation.
#include <Jolt/Jolt.h>

// Jolt includes
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/RTTI.h>
#include <Jolt/Core/TempAllocator.h>

#include "NpcReactionConsts.h"
#include "FrontendBattle.h"
#include "BackendBattle.h"
#include <unordered_set>

#ifndef NDEBUG
#include "DebugLog.h"
#endif

JPH_SUPPRESS_WARNING_PUSH
JPH_SUPPRESS_WARNINGS

// All Jolt symbols are in the JPH namespace
using namespace JPH;

const PrimitiveConsts* globalPrimitiveConsts = nullptr;
const ConfigConsts* globalConfigConsts = nullptr;
std::unordered_map<uint32_t, BaseNpcReaction*> globalNpcReactionMap;
std::unordered_set<uint32_t> waivingConstraintHelperTpts; 

/*
[WARNING] "inputPatternToSlotIndex" is populated in "PrimitiveConsts_Init" using the runtime pattern ids from "PrimitiveConsts.pb", and is IMMUTABLE afterwards -- it's read concurrently from the multi-threaded "prePhysicsUpdateMTBarrier" jobs (via "useInventorySlot"), which is safe as long as nothing mutates it.
*/
std::unordered_map<int32_t, int> inputPatternToSlotIndex;

bool PrimitiveConsts_Init(char* inBytes, int inBytesCnt) {
    if (nullptr != globalPrimitiveConsts) {
        delete globalPrimitiveConsts;
    }
    PrimitiveConsts tmp;
    tmp.ParseFromArray(inBytes, inBytesCnt);
    globalPrimitiveConsts = new PrimitiveConsts(tmp);

    auto& chSpecies = globalPrimitiveConsts->ch_species();
    for (auto& it : globalNpcReactionMap) {
        delete it.second;
    }
    globalNpcReactionMap.clear();
    globalNpcReactionMap[chSpecies.blacksaber1()] = new BlackSaber1NpcReaction();
    globalNpcReactionMap[chSpecies.blackshooter1()] = new BlackShooter1NpcReaction();
    globalNpcReactionMap[chSpecies.acrobat1()] = new Acrobat1NpcReaction();
    globalNpcReactionMap[chSpecies.blackthrower1()] = new BlackThrower1NpcReaction();
    globalNpcReactionMap[chSpecies.blacksaber1_test_with_vision()] = new BlackSaber1NpcReaction();
    globalNpcReactionMap[chSpecies.blackthrower1_test_with_vision()] = new BlackThrower1NpcReaction();
    // Without a registered reaction the vision-reaction pass is skipped entirely (BaseBattle), so
    // Wolf1 must have a melee-chaser reaction to hunt and use its "InitSkillTransit" bite at all.
    globalNpcReactionMap[chSpecies.wolf1()] = new Wolf1NpcReaction();

    globalNpcReactionMap[chSpecies.blacksaber2()] = new BlackSaber2NpcReaction();
    globalNpcReactionMap[chSpecies.blackshooter2()] = new BlackShooter2NpcReaction();
    // Police ally NPCs (Astro skirmish): extend BlackShooter1 but override the recovery/MP-shortage branch to
    // UNCHANGED instead of FLEE -- police does not flee by definition -- and hold position while the Atk1
    // magazine is empty instead of chasing. Atk1 is the single-shot RedRidinghood clone.
    // Team filtering targets non-team-1 enemies.
    globalNpcReactionMap[chSpecies.policeman1()] = new Policeman1NpcReaction();
    globalNpcReactionMap[chSpecies.policeman2()] = new Policeman1NpcReaction();
    globalNpcReactionMap[chSpecies.defense_tower_1()] = new DefenseTower1NpcReaction();
    globalNpcReactionMap[chSpecies.shieldguard1()] = new ShieldGuard1NpcReaction();
    globalNpcReactionMap[chSpecies.bat1()] = new Bat1NpcReaction();
    globalNpcReactionMap[chSpecies.bat1_test_with_vision()] = new Bat1NpcReaction();
    globalNpcReactionMap[chSpecies.firebat1()] = new FireBat1NpcReaction();
    globalNpcReactionMap[chSpecies.firebat1_test_with_vision()] = new FireBat1NpcReaction();

    globalNpcReactionMap[chSpecies.wolverine1()] = new Wolverine1NpcReaction();
    globalNpcReactionMap[chSpecies.wolverine1_test_with_vision()] = new Wolverine1NpcReaction();
    globalNpcReactionMap[chSpecies.golem()] = new GolemNpcReaction();
    globalNpcReactionMap[chSpecies.ironclad_crab()] = new IroncladCrabNpcReaction();
    // DemonFireSlime owns a range-driven action selector (RangeInput, plus the Atk1 TimedMagazineIv magic formation); its ground
    // movement handler is inherited from the Wolverine1 reaction so it keeps the ledge/pillar guards.
    globalNpcReactionMap[chSpecies.demonfireslime()] = new DemonFireSlimeNpcReaction();

    waivingConstraintHelperTpts = {
        globalPrimitiveConsts->tpts().conveyor_belt(), 
        globalPrimitiveConsts->tpts().spring(), 
        globalPrimitiveConsts->tpts().brick(),  
        globalPrimitiveConsts->tpts().powder_bucket(),
        globalPrimitiveConsts->tpts().boss_door(), 
    };

    inputPatternToSlotIndex = {
        { globalPrimitiveConsts->pattern_inventory_slot_d(), 0 },
        { globalPrimitiveConsts->pattern_l(), 1 },
        { globalPrimitiveConsts->pattern_r(), 2 },
    };

    return true;
}

bool ConfigConsts_Init(char* inBytes, int inBytesCnt) {
    if (nullptr != globalConfigConsts) {
        delete globalConfigConsts;
    }
    ConfigConsts tmp;
    tmp.ParseFromArray(inBytes, inBytesCnt);
    globalConfigConsts = new ConfigConsts(tmp);
    return true;
}

static TempAllocatorImplWithMallocFallback* globalTempAllocator = nullptr;
bool JPH_Init(int nBytesForTempAllocator)
{
    // Register allocation hook. by far we'll just let Jolt use malloc / free but you can override these if you want (see Memory.h).
    // This needs to be done before any other Jolt function is called.
    JPH::RegisterDefaultAllocator();

    // Create a factory
    if (nullptr == JPH::Factory::sInstance) {
        JPH::Factory::sInstance = new JPH::Factory();
    }

    // Register all Jolt physics types
    JPH::RegisterTypes();

    // Init temp allocator
    if (nullptr == globalTempAllocator) {
        globalTempAllocator = new TempAllocatorImplWithMallocFallback(nBytesForTempAllocator);
    } 

    return true;
}

bool JPH_Shutdown(void)
{
    if (nullptr != globalTempAllocator) {
        delete globalTempAllocator;
        globalTempAllocator = nullptr;
    } 

    for (auto& it : globalNpcReactionMap) {
        delete it.second;
    }
    globalNpcReactionMap.clear();

    delete globalPrimitiveConsts;
    globalPrimitiveConsts = nullptr;
    delete globalConfigConsts;
    globalConfigConsts = nullptr;

    // Unregisters all types with the factory and cleans up the default material
    JPH::UnregisterTypes();

    // Destroy the factory
    if (nullptr != JPH::Factory::sInstance) {
        delete JPH::Factory::sInstance;
        JPH::Factory::sInstance = nullptr;
    }

    return true;
}

void APP_ClearBattle(void* inBattle) {
    auto battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return;
    battle->Clear();
}

namespace {
    const CharacterConfig* findCharacterConfigById(const uint32_t speciesId) {
        if (nullptr == globalConfigConsts) return nullptr;
        const auto& characterConfigs = globalConfigConsts->character_configs();
        const auto it = characterConfigs.find(speciesId);
        return (it == characterConfigs.end() ? nullptr : &(it->second));
    }
}

void APP_CalcChdDerivedConfig(uint32_t inSpeciesId, int32_t inChState, uint64_t inGroundUd, uint64_t inSkillTreeState, float* outCapsuleRadius, float* outCapsuleHalfHeight, uint32_t* outAirJumpQuotaCap, uint32_t* outAirDashQuotaCap) {
    const CharacterConfig* cc = findCharacterConfigById(inSpeciesId);
    if (nullptr == cc) {
        if (nullptr != outCapsuleRadius) *outCapsuleRadius = 0;
        if (nullptr != outCapsuleHalfHeight) *outCapsuleHalfHeight = 0;
        if (nullptr != outAirJumpQuotaCap) *outAirJumpQuotaCap = 0;
        if (nullptr != outAirDashQuotaCap) *outAirDashQuotaCap = 0;
        return;
    }

    float capsuleRadius = 0, capsuleHalfHeight = 0;
    BaseBattle::calcChdShapeByChState(static_cast<CharacterState>(inChState), inGroundUd, cc, capsuleRadius, capsuleHalfHeight);
    if (nullptr != outCapsuleRadius) *outCapsuleRadius = capsuleRadius;
    if (nullptr != outCapsuleHalfHeight) *outCapsuleHalfHeight = capsuleHalfHeight;
    if (nullptr != outAirJumpQuotaCap) *outAirJumpQuotaCap = BaseBattle::resolveAirJumpQuotaCap(cc, inSkillTreeState);
    if (nullptr != outAirDashQuotaCap) *outAirDashQuotaCap = BaseBattle::resolveAirDashQuotaCap(cc, inSkillTreeState);
}

void APP_ResolveInventorySlotShape(uint32_t inSpeciesId, uint64_t inSkillTreeState, int32_t inForSuperAtkGauge, int32_t* outFound, int32_t* outStockType, uint32_t* outQuota, int32_t* outFramesToRecover, int32_t* outGaugeRequired, char* outBadgeNameUtf8, int32_t inBadgeNameCapacity, int32_t* outBadgeNameLen) {
    if (nullptr != outFound) *outFound = 0;
    if (nullptr != outStockType) *outStockType = 0;
    if (nullptr != outQuota) *outQuota = 0;
    if (nullptr != outFramesToRecover) *outFramesToRecover = 0;
    if (nullptr != outGaugeRequired) *outGaugeRequired = 0;
    if (nullptr != outBadgeNameLen) *outBadgeNameLen = 0;

    const CharacterConfig* cc = findCharacterConfigById(inSpeciesId);
    if (nullptr == cc) return;

    const InventorySlotConfig* slotConfig = (0 != inForSuperAtkGauge ? BaseBattle::resolveSuperAtkGaugeConfig(cc, inSkillTreeState) : BaseBattle::resolveAtk1MagazineConfig(cc, inSkillTreeState));
    if (nullptr == slotConfig) return;

    if (nullptr != outFound) *outFound = 1;
    if (nullptr != outStockType) *outStockType = static_cast<int32_t>(slotConfig->stock_type());
    if (nullptr != outQuota) *outQuota = slotConfig->quota();
    if (nullptr != outFramesToRecover) *outFramesToRecover = slotConfig->frames_to_recover();
    if (nullptr != outGaugeRequired) *outGaugeRequired = slotConfig->gauge_required();

    const std::string& badgeName = slotConfig->badge_name();
    // The required length is reported even when it does not fit, so a caller can tell truncation from an empty name.
    if (nullptr != outBadgeNameLen) *outBadgeNameLen = static_cast<int32_t>(badgeName.size());
    if (nullptr != outBadgeNameUtf8 && 0 < inBadgeNameCapacity) {
        const int32_t copyLen = (std::min)(static_cast<int32_t>(badgeName.size()), inBadgeNameCapacity - 1);
        if (0 < copyLen) {
            memcpy(outBadgeNameUtf8, badgeName.data(), static_cast<size_t>(copyLen));
        }
        // Always terminate, so the buffer is a valid C string even in the truncated case.
        outBadgeNameUtf8[copyLen] = '\0';
    }
}

bool APP_DestroyBattle(void* inBattle) {
    if (nullptr == inBattle) return false;
    delete static_cast<BaseBattle*>(inBattle);
    return true;
}

bool APP_GetRdf(void* inBattle, int inRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return false;
    RenderFrame* rdf = battle->rdfBuffer.GetByFrameId(inRdfId);
    if (nullptr == rdf) {
        return false;
    }
    long byteSize = rdf->ByteSizeLong();
    if (byteSize > *outBytesCntLimit) {
        return false;
    }
    *outBytesCntLimit = byteSize;
    rdf->SerializeToArray(outBytesPreallocatedStart, byteSize);
    return true;
}

bool APP_GetIfd(void* inBattle, int inIfdId, char* outBytesPreallocatedStart, long* outBytesCntLimit) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return false;
    InputFrameDownsync* ifd = battle->ifdBuffer.GetByFrameId(inIfdId);
    if (nullptr == ifd) {
        return false;
    }
    long byteSize = ifd->ByteSizeLong();
    if (byteSize > *outBytesCntLimit) {
        return false;
    }
    *outBytesCntLimit = byteSize;
    ifd->SerializeToArray(outBytesPreallocatedStart, byteSize);
    return true;
}

 bool APP_GetRdfBufferBounds(void* inBattle, int* outStRdfId, int* outEdRdfId) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return false;
    *outStRdfId = battle->rdfBuffer.StFrameId; 
    *outEdRdfId = battle->rdfBuffer.EdFrameId; 
    return true;
}

 bool APP_SetFrameLogEnabled(void* inBattle, bool val) {
     BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
     if (nullptr == battle) return false;
     return battle->SetFrameLogEnabled(val);
 }

bool APP_GetTrapConfigFromTiled(void* inBattle, uint32_t trapId, char* outBytesPreallocatedStart, long* outBytesCntLimit) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return false;
    return battle->GetTrapConfigFromTiledBytes(trapId, outBytesPreallocatedStart, outBytesCntLimit);
}

int APP_AddTrapToRdf(void* inBattle, int inRdfId, uint32_t tpt, float posX, float posY, float posZ, float velX, float velY, float boxHalfSizeX, float boxHalfSizeY, int hpOverride, int bulletTeamIdOverride) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return 0;
    return battle->AddTrapToRdf(inRdfId, tpt, posX, posY, posZ, velX, velY, boxHalfSizeX, boxHalfSizeY, hpOverride, bulletTeamIdOverride);
}

bool APP_SetTriggerSubCycleIndex(void* inBattle, int inRdfId, uint32_t triggerId, int newSubCycleIndex) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return false;
    return battle->SetTriggerSubCycleIndex(inRdfId, triggerId, newSubCycleIndex);
}

bool APP_GetFrameLog(void* inBattle, int inRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return false;
    FrameLog* frameLog = battle->frameLogBuffer.GetByFrameId(inRdfId);
    if (nullptr != frameLog && (!frameLog->has_rdf() || frameLog->rdf().id() != inRdfId)) {
        // Placeholder slot (e.g. a frame id skipped by a snatch) or a pre-start padding entry;
        // it does not describe inRdfId, so never serialize it under that request id.
        frameLog = nullptr;
    }
    if (nullptr == frameLog) {
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "@inRdfId=" << inRdfId << ", couldn't get frameLog, frameLogBuff stat=" << battle->frameLogBuffer.toSimpleStat();
        Debug::Log(oss.str(), DColor::Orange);
#endif
        return false;
    }

    long byteSize = frameLog->ByteSizeLong();
    if (byteSize > *outBytesCntLimit) {
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "@inRdfId=" << inRdfId << ", couldn't serialize frameLog, frameLogBuff stat=" << battle->frameLogBuffer.toSimpleStat() << ", byteSize=" << byteSize << ".";
        Debug::Log(oss.str(), DColor::Orange);
#endif
        return false;
    }
    *outBytesCntLimit = byteSize;
    frameLog->SerializeToArray(outBytesPreallocatedStart, byteSize);
    return true;
}

bool APP_GetStepResult(void* inBattle, int inRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return false;
    StepResult* stepResult = battle->stepResultBuffer.GetByFrameId(inRdfId);
    if (nullptr == stepResult) {
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "@inRdfId=" << inRdfId << ", couldn't get stepResult, stepResultBuffer stat=" << battle->stepResultBuffer.toSimpleStat();
        Debug::Log(oss.str(), DColor::Orange);
#endif
        return false;
    }

    long byteSize = stepResult->ByteSizeLong();
    if (byteSize > *outBytesCntLimit) {
        return false;
    }
    *outBytesCntLimit = byteSize;
    stepResult->SerializeToArray(outBytesPreallocatedStart, byteSize);
    return true;
}

uint64_t APP_GetPeerInactiveMask(void* inBattle) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return 0;
    return battle->GetPeerInactiveMask();
}

uint64_t APP_GetPeerInactiveState(void* inBattle, uint32_t joinIndex) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return BaseBattle::PEER_INACTIVE_STATE_INVALID;
    return battle->GetPeerInactiveState(joinIndex);
}

uint64_t APP_TrySetPeerInactive(void* inBattle, uint32_t joinIndex, uint32_t reason) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return BaseBattle::PEER_INACTIVE_STATE_INVALID;
    return battle->TrySetPeerInactive(joinIndex, reason);
}

uint64_t APP_TryClearPeerInactive(void* inBattle, uint32_t joinIndex, uint32_t expectedReasonMask) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return BaseBattle::PEER_INACTIVE_STATE_INVALID;
    return battle->TryClearPeerInactive(joinIndex, expectedReasonMask);
}

void APP_ClearAllPeerInactive(void* inBattle) {
    BaseBattle* battle = static_cast<BaseBattle*>(inBattle);
    if (nullptr == battle) return;
    battle->ClearAllPeerInactive();
}

uint64_t APP_GetUDT(uint64_t ud) {
    return BaseBattleCollisionFilter::getUDT(ud);
}

uint32_t APP_GetUDPayload(uint64_t ud) {
    return BaseBattleCollisionFilter::getUDPayload(ud);
}

uint64_t APP_CalcStaticColliderUserData(uint32_t staticColliderId) {
    return BaseBattleCollisionFilter::calcStaticColliderUserData(staticColliderId);
}

uint64_t APP_CalcPlayerUserData(uint32_t joinIndex) {
    return BaseBattleCollisionFilter::calcPlayerUserData(joinIndex);
}

uint64_t APP_CalcNpcUserData(uint32_t npcId) {
    return BaseBattleCollisionFilter::calcNpcUserData(npcId);
}

uint64_t APP_CalcBulletUserData(uint32_t bulletId) {
    return BaseBattleCollisionFilter::calcBulletUserData(bulletId);
}

uint64_t APP_CalcTriggerUserData(uint32_t triggerId) {
    return BaseBattleCollisionFilter::calcTriggerUserData(triggerId);
}

uint64_t APP_CalcTrapUserData(uint32_t trapId) {
    return BaseBattleCollisionFilter::calcTrapUserData(trapId);
}

uint64_t APP_CalcPickableUserData(uint32_t pickableId) {
    return BaseBattleCollisionFilter::calcPickableUserData(pickableId);
}

uint64_t APP_EncodeInput(const int dx, const int dy, const uint64_t btnALevel, const uint64_t btnBLevel, const uint64_t btnCLevel, const uint64_t btnDLevel, const uint64_t btnELevel, const uint64_t btnFLevel, const uint64_t btnLLevel, const uint64_t btnRLevel) {
    return BaseBattleCollisionFilter::encodeInput(dx, dy, btnALevel, btnBLevel, btnCLevel, btnDLevel, btnELevel, btnFLevel, btnLLevel, btnRLevel);
}

int APP_EncodePatternForCancelTransit(int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking) {
    return BaseBattleCollisionFilter::EncodePatternForCancelTransit(patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking);
}

int APP_EncodePatternForInitSkill(int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking, bool currInBlockStun, bool currAtked, bool currParalyzed) {
    return BaseBattleCollisionFilter::EncodePatternForInitSkill(patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking, currInBlockStun, currAtked, currParalyzed);
}

int APP_ConvertToDelayedInputFrameId(int renderFrameId) {
    return BaseBattle::ConvertToDelayedInputFrameId(renderFrameId);
}

int APP_ConvertToFirstUsedRenderFrameId(int inputFrameId) {
    return BaseBattle::ConvertToFirstUsedRenderFrameId(inputFrameId);
}

int APP_ConvertToLastUsedRenderFrameId(int inputFrameId) {
    return BaseBattle::ConvertToLastUsedRenderFrameId(inputFrameId);
}

void* BACKEND_CreateBattle(int rdfBufferSize) {
    // There's NO rollback on backend, so no need for a big "rdfBufferSize". 
    BackendBattle* result = new BackendBattle(rdfBufferSize, globalPrimitiveConsts->default_backend_input_buffer_size(), globalTempAllocator);
#ifndef NDEBUG
    Debug::Log("BACKEND_CreateBattle/C++", DColor::Green);
#endif
    return result;
} 

bool BACKEND_OnUpsyncSnapshotReqReceived(void* inBattle, char* inBytes, int inBytesCnt, bool fromUdp, bool fromTcp, char* outBytesPreallocatedStart, long* outBytesCntLimit, int* outStEvictedCnt, int* outOldLcacIfdId, int* outNewLcacIfdId, int* outOldDynamicsRdfId, int* outNewDynamicsRdfId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId) {
    auto backendBattle = static_cast<BackendBattle*>(inBattle);
    if (nullptr == backendBattle) return false;
    return backendBattle->OnUpsyncSnapshotReqReceived(inBytes, inBytesCnt, fromUdp, fromTcp, outBytesPreallocatedStart, outBytesCntLimit, outStEvictedCnt, outOldLcacIfdId, outNewLcacIfdId, outOldDynamicsRdfId, outNewDynamicsRdfId, outMaxPlayerInputFrontId, outMinPlayerInputFrontId);
}

int BACKEND_Step(void* inBattle, int fromRdfId, int toRdfId) {
    auto backendBattle = static_cast<BackendBattle*>(inBattle);
    if (nullptr == backendBattle) return false;
    return backendBattle->Step(fromRdfId, toRdfId);
}

int BACKEND_MoveForwardLcacIfdIdAndStep(void* inBattle, bool withRefRdf, int* outOldLcacIfdId, int* outNewLcacIfdId, int* outOldDynamicsRdfId, int* outNewDynamicsRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit) {
    auto backendBattle = static_cast<BackendBattle*>(inBattle);
    if (nullptr == backendBattle) return false;
    return backendBattle->MoveForwardLcacIfdIdAndStep(withRefRdf, outOldLcacIfdId, outNewLcacIfdId, outOldDynamicsRdfId, outNewDynamicsRdfId, outBytesPreallocatedStart, outBytesCntLimit);
}

bool BACKEND_ResetStartRdf(void* inBattle, char* inBytes, int inBytesCnt) {
    auto backendBattle = static_cast<BackendBattle*>(inBattle);
    if (nullptr == backendBattle) return false;
    return backendBattle->ResetStartRdf(inBytes, inBytesCnt);
}

int BACKEND_GetDynamicsRdfId(void* inBattle) {
    auto backendBattle = static_cast<BackendBattle*>(inBattle);
    if (nullptr == backendBattle) return false;
    return backendBattle->GetDynamicsRdfId();
}

void* FRONTEND_CreateBattle(int rdfBufferSize, bool isOnlineBattleMode) {
    FrontendBattle* result = new FrontendBattle(rdfBufferSize, (rdfBufferSize >> (globalPrimitiveConsts->input_scale_frames() >> 1)) + 1, globalTempAllocator, isOnlineBattleMode);
#ifndef NDEBUG
    Debug::Log("FRONTEND_CreateBattle/C++", DColor::Green);
#endif
    return result;
}

bool FRONTEND_ResetStartRdf(void* inBattle, char* inBytes, int inBytesCnt, const uint32_t inSelfJoinIndex, const char * const inSelfPlayerId, const int inSelfCmdAuthKey) {
    auto frontendBattle = static_cast<FrontendBattle*>(inBattle);
    if (nullptr == frontendBattle) return false;
    return frontendBattle->ResetStartRdf(inBytes, inBytesCnt, inSelfJoinIndex, inSelfPlayerId, inSelfCmdAuthKey);
}

bool FRONTEND_UpsertSelfCmd(void* inBattle, uint64_t inSingleInput, int* outChaserRdfId) {
    auto frontendBattle = static_cast<FrontendBattle*>(inBattle);
    if (nullptr == frontendBattle) return false;
    return frontendBattle->UpsertSelfCmd(inSingleInput, outChaserRdfId);
}

bool FRONTEND_UpsertSelfCmd_With_Ifd_Output(void* inBattle, uint64_t inSingleInput, int* outChaserRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit) {
    auto frontendBattle = static_cast<FrontendBattle*>(inBattle);
    if (nullptr == frontendBattle) return false;
    return frontendBattle->UpsertSelfCmd(inSingleInput, outChaserRdfId, outBytesPreallocatedStart, outBytesCntLimit);
}

bool FRONTEND_ProduceUpsyncSnapshotRequest(void* inBattle, int seqNo, int proposedBatchIfdIdSt, int proposedBatchIfdIdEd, int* outLastIfdId, char* outBytesPreallocatedStart, long* outBytesCntLimit) {
    auto frontendBattle = static_cast<FrontendBattle*>(inBattle);
    if (nullptr == frontendBattle) return false;
    return frontendBattle->ProduceUpsyncSnapshotRequest(seqNo, proposedBatchIfdIdSt, proposedBatchIfdIdEd, outLastIfdId, outBytesPreallocatedStart, outBytesCntLimit);
}

bool FRONTEND_OnUpsyncSnapshotReqReceived(void* inBattle, char* inBytes, int inBytesCnt, int* outChaserRdfId, int* outUdpLcacIfdId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId) {
    auto frontendBattle = static_cast<FrontendBattle*>(inBattle);
    if (nullptr == frontendBattle) return false;
    return frontendBattle->OnUpsyncSnapshotReqReceived(inBytes, inBytesCnt, outChaserRdfId, outUdpLcacIfdId, outMaxPlayerInputFrontId, outMinPlayerInputFrontId);
}

bool FRONTEND_OnDownsyncSnapshotReceived(void* inBattle, char* inBytes, int inBytesCnt, int* outPostTimerRdfEvictedCnt, int* outPostTimerRdfDelayedIfdEvictedCnt, int* outChaserRdfId, int* outLcacIfdId, int* outUdpLcacIfdId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId) {
    auto frontendBattle = static_cast<FrontendBattle*>(inBattle);
    if (nullptr == frontendBattle) return false;
    return frontendBattle->OnDownsyncSnapshotReceived(inBytes, inBytesCnt, outPostTimerRdfEvictedCnt, outPostTimerRdfDelayedIfdEvictedCnt, outChaserRdfId, outLcacIfdId, outUdpLcacIfdId, outMaxPlayerInputFrontId, outMinPlayerInputFrontId);
}

bool FRONTEND_ProduceDownsyncSnapshot(void* inBattle, char* outBytesPreallocatedStart, long* outBytesCntLimit, int* outRefRdfId) {
    auto frontendBattle = static_cast<FrontendBattle*>(inBattle);
    if (nullptr == frontendBattle) return false;
    return frontendBattle->ProduceDownsyncSnapshot(outBytesPreallocatedStart, outBytesCntLimit, outRefRdfId);
}

bool FRONTEND_Step(void* inBattle) {
    auto frontendBattle = static_cast<FrontendBattle*>(inBattle);
    if (nullptr == frontendBattle) return false;
    return frontendBattle->Step();
}

bool FRONTEND_ChaseRolledBackRdfs(void* inBattle, int* outChaserRdfId, bool toTimerRdfId) {
    auto frontendBattle = static_cast<FrontendBattle*>(inBattle);
    if (nullptr == frontendBattle) return false;
    return frontendBattle->ChaseRolledBackRdfs(outChaserRdfId, toTimerRdfId);
}

bool FRONTEND_GetRdfAndIfdIds(void* inBattle, int* outTimerRdfId, int* outChaserRdfId, int* outChaserRdfIdLowerBound, int* outLcacIfdId, int* outUdpLcacIfdId, int* outTimerRdfIdGenIfdId, int* outTimerRdfIdToUseIfdId) {
    auto frontendBattle = static_cast<FrontendBattle*>(inBattle);
    if (nullptr == frontendBattle) return false;
    return frontendBattle->GetRdfAndIfdIds(outTimerRdfId, outChaserRdfId, outChaserRdfIdLowerBound, outLcacIfdId, outUdpLcacIfdId, outTimerRdfIdGenIfdId, outTimerRdfIdToUseIfdId);
}

bool FRONTEND_DirectSnatch(void* inBattle) {
    auto frontendBattle = static_cast<FrontendBattle*>(inBattle);
    if (nullptr == frontendBattle) return false;
    return frontendBattle->DirectSnatch();
}

JPH_SUPPRESS_WARNING_POP
