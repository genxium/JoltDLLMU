#include "BaseBattle.h"
#include "NpcReactionConsts.h"
#include "MovementWithSpinConstraint.h"
#ifndef NDEBUG
#include "DebugLog.h" // [LEDGE TRACE], guarded by "#ifndef NDEBUG", see "cLedgeTraceMaxDumpCnt"
#endif

#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexShape.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/TaperedCylinderShape.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionDispatch.h>

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>

#include <atomic>

// STL includes
#include <cstdarg>
#include <thread>
#include <string>
#include <climits> // Required for "INT_MAX", "UINT_MAX" and "FLT_MAX"
#include <cmath> // Required for "ceil()"
#include <queue>
#include <cstdio>
#include <cstring>
#include <exception>

using namespace jtshared;
using namespace JPH;

const float  cUpRotationX = 0;
const float  cUpRotationZ = 0;
const float  cMaxSlopeAngle = DegreesToRadians(45.0f);
const float  cMaxStrength = 100.0f;
const float  cCharacterPadding = 0.02f;
const float  cPenetrationRecoverySpeed = 1.0f;
const float  cPredictiveContactDistance = 0.1f;
const bool   cEnableWalkStairs = true;
const bool   cEnableStickToFloor = true;

static inline int calcEffectiveMaxHp(const CharacterConfig* cc, const CharacterDownsync& chd) {
    return cc->hp() + ((0 != (chd.attr_powerup_state() & ATTR_POWERUP_MAX_HP_PLUS20)) ? 20 : 0);
}

static inline int calcHpSmallHealAmount(const CharacterDownsync& chd, int baseAmount) {
    return baseAmount + ((0 != (chd.attr_powerup_state() & ATTR_POWERUP_HPSMALL_HEAL_PLUS10)) ? 10 : 0);
}

static inline uint64_t fnv1aU32(uint64_t hash, uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        hash ^= static_cast<uint64_t>((value >> (8 * i)) & 0xffu);
        hash *= 1099511628211ULL;
    }
    return hash;
}

static inline uint64_t fnv1aFloat(uint64_t hash, float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return fnv1aU32(hash, bits);
}

static uint64_t hashCompoundTrapPolygon(uint64_t hash, const SerializableConvexPolygon& poly) {
    hash = fnv1aU32(hash, poly.is_box() ? 1u : 0u);
    hash = fnv1aU32(hash, static_cast<uint32_t>(poly.points_size()));
    for (int i = 0; i < poly.points_size(); ++i) {
        hash = fnv1aFloat(hash, poly.points(i).x());
        hash = fnv1aFloat(hash, poly.points(i).y());
    }
    if (poly.is_box()) {
        hash = fnv1aFloat(hash, poly.box_q_x());
        hash = fnv1aFloat(hash, poly.box_q_y());
        hash = fnv1aFloat(hash, poly.box_q_z());
        hash = fnv1aFloat(hash, poly.box_q_w());
    }
    return hash;
}

// Cached compound colliders never refresh their shape in place, so the cache key must distinguish distinct
// section layouts; otherwise two same-tpt traps reuse whichever geometry was pooled first.
static uint64_t calcCompoundTrapGeometrySignature(const TrapConfigFromTiled* cfg) {
    uint64_t hash = 1469598103934665603ULL;
    hash = fnv1aFloat(hash, cfg->box_half_size_x());
    hash = fnv1aFloat(hash, cfg->box_half_size_y());
    hash = fnv1aFloat(hash, globalPrimitiveConsts->default_barrier_half_thickness());
    hash = fnv1aU32(hash, cfg->has_collider_density() ? 1u : 0u);
    if (cfg->has_collider_density()) {
        hash = fnv1aFloat(hash, cfg->collider_density());
    }
    // A spinning rigid toy gets a reduced z-thickness, so its two spin axes are part of the built shape too.
    hash = fnv1aFloat(hash, cfg->init_spin_ang_vel_x());
    hash = fnv1aFloat(hash, cfg->init_spin_ang_vel_y());
    hash = fnv1aU32(hash, cfg->has_colliding_section_override() ? 1u : 0u);
    if (cfg->has_colliding_section_override()) {
        hash = hashCompoundTrapPolygon(hash, cfg->colliding_section_override());
    }
    hash = fnv1aU32(hash, static_cast<uint32_t>(cfg->extra_colliding_sections_size()));
    for (int i = 0; i < cfg->extra_colliding_sections_size(); ++i) {
        hash = hashCompoundTrapPolygon(hash, cfg->extra_colliding_sections(i));
    }
    return hash;
}
// The tower's emitter is fixed at the ball center; only its ray direction follows aiming_q.
static inline bool usesFixedAimOffset(const uint32_t speciesId) {
    return globalPrimitiveConsts->ch_species().defense_tower_1() == speciesId;
}
const bool   cEnhancedInternalEdgeRemoval = false;
const bool   cCreateInnerBody = false;
const bool   cPlayerCanPushOtherCharacters = true;
const bool   cOtherCharactersCanPushPlayer = true;


const EBackFaceMode cBackFaceMode = EBackFaceMode::CollideWithBackFaces;

/*
[LEDGE TRACE] Debug-only diagnostic for the "jump onto the edge of a platform" state flap: on the rdf where a player
loses its ground without jumping, dump that rdf's contact set (peer ud, world normal, contact point, peer AABB)
together with the served ground/wall and the resulting positions and velocities. The output goes through "Debug::Log"
and hence into the Unity Editor log, which is where the offending edges can be identified. It stops after
"cLedgeTraceMaxDumpCnt" dumps or when it has reported the same rdf twice (rollback replays re-step rdfs). The entire
trace is under "#ifndef NDEBUG"; Release builds compile it out. Remove together with the dump block in
"stepSingleChdState" once the flap is fixed.
*/
const int cLedgeTraceMaxDumpCnt = 32;
std::atomic<int> gLedgeTraceDumpCnt(0);
std::atomic<int> gLedgeTraceLastDumpedRdfIds[8];

const char* ledgeTraceStateName(const CharacterState chState) {
    switch (chState) {
    case Idle1: return "Idle1";
    case Walking: return "Walking";
    case BackWalking: return "BackWalking";
    case InAirIdle1NoJump: return "InAirIdle1NoJump";
    case InAirIdle1ByJump: return "InAirIdle1ByJump";
    case InAirIdle1ByWallJump: return "InAirIdle1ByWallJump";
    case InAirIdle2ByJump: return "InAirIdle2ByJump";
    case InAirIdle1BySlipJump: return "InAirIdle1BySlipJump";
    case InAirWalking: return "InAirWalking";
    case CrouchIdle1: return "CrouchIdle1";
    case OnWallIdle1: return "OnWallIdle1";
    case Sliding: return "Sliding";
    case Dashing: return "Dashing";
    case InAirDashing: return "InAirDashing";
    default: break;
    }
    return "Other";
}

namespace {

void reportJobException(const char* inJobName, const char* inWhat) {
    std::fprintf(stderr, "[EXCEPTION CAUGHT IN JOB] %s : %s\n", inJobName, inWhat);
    std::fflush(stderr);
#ifndef NDEBUG
    std::ostringstream oss;
    oss << "[EXCEPTION CAUGHT IN JOB] " << inJobName << " : " << inWhat;
    Debug::Log(oss.str(), DColor::Red);
#endif
}

JPH::JobHandle createGuardedJob(JPH::JobSystem* inJobSys, const char* inJobName, JPH::ColorArg inColor, JPH::JobSystem::JobFunction inFn, uint32 inNumDependencies = 0) {
    JPH::JobSystem::JobFunction guarded = [inJobName, inFn]() {
        try {
            inFn();
        } catch (const std::exception& e) {
            reportJobException(inJobName, e.what());
        } catch (...) {
            reportJobException(inJobName, "non-std::exception thrown");
        }
    };
    return inJobSys->CreateJob(inJobName, inColor, guarded, inNumDependencies);
}

// "aiming_ray_at_target" only applies to an ATTACK: a mere lock while idling/patrolling/following must not draw it.
inline bool isHuntingNpcGoal(const NpcGoal g) {
    return NHuntThenIdle == g || NHuntThenPatrol == g || NHuntThenFollowAlly == g || NIdleIfGoHuntingThenPatrol == g
        || NHuntThenPathPatrol == g || NIdleIfGoHuntingThenPathPatrol == g;
}

const DebuffConfig* findActiveElementalDebuffConfig(const CharacterDownsync& chd) {
    if (chd.debuff_count() <= 0) return nullptr;
    const int arrIdx = globalPrimitiveConsts->debuff_array_idx_elemental();
    if (arrIdx < 0 || arrIdx >= chd.debuff_count() || arrIdx >= chd.debuff_list_size()) return nullptr;
    const Debuff& debuff = chd.debuff_list(arrIdx);
    if (globalPrimitiveConsts->terminating_debuff_species_id() == debuff.species_id() || debuff.stock() <= 0) return nullptr;
    auto cfgIt = globalConfigConsts->debuff_configs().find(debuff.species_id());
    return (cfgIt == globalConfigConsts->debuff_configs().end() ? nullptr : &cfgIt->second);
}

// A victim job can aggregate hits in holder order, so rank incoming debuffs independently of that order.
bool isHigherPriorityIncomingDebuff(uint32_t candSpeciesId, uint32_t currSpeciesId) {
    if (candSpeciesId == currSpeciesId) return false;
    if (globalPrimitiveConsts->terminating_debuff_species_id() == currSpeciesId) return true;
    const auto& configs = globalConfigConsts->debuff_configs();
    auto candIt = configs.find(candSpeciesId);
    if (candIt == configs.end()) return false;
    auto currIt = configs.find(currSpeciesId);
    if (currIt == configs.end()) return true;
    auto priority = [](const DebuffConfig& cfg) {
        if (DebuffType::FrozenPositionLocked == cfg.type()) return 2;
        if (DebuffType::PositionLockedOnly == cfg.type()) return 1;
        return 0;
    };
    const int candPriority = priority(candIt->second);
    const int currPriority = priority(currIt->second);
    if (candPriority != currPriority) return candPriority > currPriority;
    if (candIt->second.stock() != currIt->second.stock()) return candIt->second.stock() > currIt->second.stock();
    return candSpeciesId > currSpeciesId;
}

void assignElementalDebuff(CharacterDownsync* chd, const DebuffConfig& cfg) {
    const int arrIdx = cfg.arr_idx();
    if (arrIdx < 0) return;
    while (chd->debuff_list_size() <= arrIdx) {
        chd->add_debuff_list();
    }
    Debuff* dst = chd->mutable_debuff_list(arrIdx);
    dst->set_species_id(cfg.species_id());
    dst->set_stock(cfg.stock());
    if (chd->debuff_count() <= arrIdx) {
        chd->set_debuff_count(arrIdx + 1);
    }
    if (chd->debuff_count() < chd->debuff_list_size()) {
        chd->mutable_debuff_list(chd->debuff_count())->set_species_id(globalPrimitiveConsts->terminating_debuff_species_id());
    }
}

void tickTimedElementalDebuffs(CharacterDownsync* chd) {
    for (int i = 0; i < chd->debuff_count(); ++i) {
        Debuff* debuff = chd->mutable_debuff_list(i);
        if (globalPrimitiveConsts->terminating_debuff_species_id() == debuff->species_id()) break;
        auto cfgIt = globalConfigConsts->debuff_configs().find(debuff->species_id());
        if (cfgIt == globalConfigConsts->debuff_configs().end()) continue;
        if (BuffStockType::Timed == cfgIt->second.stock_type() && 0 < debuff->stock()) {
            debuff->set_stock(debuff->stock() - 1);
        }
    }
}

} // namespace

BaseBattle::BaseBattle(int renderBufferSize, int inputBufferSize, TempAllocator* inGlobalTempAllocator, ALLOC_T_FUNC<StepResult, google::protobuf::Arena> arenaAllocStepResultFunc) : rdfBuffer(renderBufferSize, &pbSemiPermAllocator, BaseBattle::ArenaAllocRdf, BaseBattle::ArenaFreeRdf), ifdBuffer(inputBufferSize), frameLogBuffer(renderBufferSize, &pbTempAllocator, BaseBattle::ArenaAllocFrameLog, BaseBattle::ArenaFreeFrameLog), stepResultBuffer(renderBufferSize, &pbSemiPermAllocator, arenaAllocStepResultFunc, BaseBattle::ArenaFreeStepResult), globalTempAllocator(inGlobalTempAllocator), defaultBplf(ovbLayerFilter, MyObjectLayers::MOVING), defaultOlf(ovoLayerFilter, MyObjectLayers::MOVING), collisionUdHolderStockCache(512, 32), inputInducedMotionStockCache(256) {

    JPH_ASSERT(nullptr != frameLogBuffer.GetAllocator()); // [WARNING] Otherwise too inefficient in memory usage, e.g. when calling "unsafe_arena_set_allocated_xxx" would "delete" existing field first
    
    JPH_ASSERT(nullptr != stepResultBuffer.GetAllocator()); // [WARNING] Otherwise too inefficient in memory usage, e.g. when calling "unsafe_arena_set_allocated_xxx" would "delete" existing field first

    /*
    [REMINDER]
    
    It's recommended, but NOT NECESSARY for "rdfBuffer" and "ifdBuffer" to use pb-arena allocation, as long as the "DownsyncSnapshot" and "FrameLog" objects (that might hold references to corresponding "RenderFrame" and "InputFrameDownsync" objects) have correct usage of "unsafe_arena_set_allocated_xxx" & "unsafe_arena_release_xxx". 
    */

    ResetPeerInactiveState();
    battleDurationFrames = 0;

    ////////////////////////////////////////////// 2
    bodyIDsToClear.reserve(cMaxBodies);
    bodyIDsToAdd.reserve(cMaxBodies);
    bodyIDsToActivate.reserve(cMaxBodies);

    allConfirmedMask = 0u;
    playersCnt = 0;
    safeDeactiviatedPosition = Vec3::sZero();
    
    phySys = nullptr;
    bi = nullptr;
    biNoLock = nullptr;
    jobSys = nullptr;
}

BaseBattle::~BaseBattle() {
    Clear();
    delete jobSys;
    jobSys = nullptr;
    deallocPhySys();
    // "pbSemiPermAllocator" will be de-scoped and all memory it occupied will be freed automatically
}

// Backend & Frontend shared functions
int BaseBattle::moveForwardLastConsecutivelyAllConfirmedIfdId(int proposedIfdEdFrameId, uint64_t skippableJoinMask) {
    // [WARNING/BACKEND] This function MUST BE called while "inputBufferLock" is locked!

    int oldLcacIfdId = lcacIfdId;
    int proposedIfdStFrameId = lcacIfdId + 1;
    if (proposedIfdStFrameId >= proposedIfdEdFrameId) {
        return oldLcacIfdId;
    }
    if (proposedIfdStFrameId < ifdBuffer.StFrameId) {
        proposedIfdStFrameId = ifdBuffer.StFrameId;
    }
    for (int inputFrameId = proposedIfdStFrameId; inputFrameId < proposedIfdEdFrameId; inputFrameId++) {
        InputFrameDownsync* ifd = ifdBuffer.GetByFrameId(inputFrameId);

        if (allConfirmedMask != (ifd->confirmed_list() | skippableJoinMask)) {
            break;
        }

        ifd->set_confirmed_list(allConfirmedMask);
        if (lcacIfdId < inputFrameId) {
            lcacIfdId = inputFrameId;
        }
    }

    return oldLcacIfdId;
}

CH_COLLIDER_T* BaseBattle::getOrCreateCachedPlayerCollider_NotThreadSafe(const uint64_t ud, const PlayerCharacterDownsync& currPlayer, const CharacterConfig* cc, PlayerCharacterDownsync* nextPlayer) {
    JPH_ASSERT(0 != ud);
    float capsuleRadius = 0, capsuleHalfHeight = 0;
    const CharacterDownsync& chd = currPlayer.chd();
    calcChdShape(&chd, chd.ch_state(), cc, capsuleRadius, capsuleHalfHeight);
    Vec3 newPos(chd.x(), chd.y(), chd.z());
    Quat newRot(chd.q_x(), chd.q_y(), chd.q_z(), chd.q_w());
    auto res = getOrCreateCachedCharacterCollider_NotThreadSafe(ud, cc, capsuleRadius, capsuleHalfHeight, newPos, newRot);
    transientUdToCurrPlayer[ud] = &currPlayer;
    if (nullptr != nextPlayer) {
        transientUdToNextPlayer[ud] = nextPlayer;
    }
    
    return res;
}

CH_COLLIDER_T* BaseBattle::getOrCreateCachedNpcCollider_NotThreadSafe(const uint64_t ud, const NpcCharacterDownsync& currNpc, const CharacterConfig* cc, NpcCharacterDownsync* nextNpc) {
    JPH_ASSERT(0 != ud);
    float capsuleRadius = 0, capsuleHalfHeight = 0;
    const CharacterDownsync& chd = currNpc.chd();
    calcChdShape(&chd, chd.ch_state(), cc, capsuleRadius, capsuleHalfHeight);
    Vec3 newPos(chd.x(), chd.y(), chd.z());
    Quat newRot(chd.q_x(), chd.q_y(), chd.q_z(), chd.q_w());
    auto res = getOrCreateCachedCharacterCollider_NotThreadSafe(ud, cc, capsuleRadius, capsuleHalfHeight, newPos, newRot);
    transientUdToCurrNpc[ud] = &currNpc;
    if (nullptr != nextNpc) {
        transientUdToNextNpc[ud] = nextNpc;
    }

    return res;
}

CH_COLLIDER_T* BaseBattle::getOrCreateCachedCharacterCollider_NotThreadSafe(const uint64_t ud, const CharacterConfig* cc, const float newRadius, const float newHalfHeight, const Vec3Arg& newPos, const QuatArg& newRot) {
    JPH_ASSERT(0 != ud);
    calcChCacheKey(cc, chCacheKeyHolder);
    CH_COLLIDER_T* chCollider = nullptr;
    auto it = cachedChColliders.find(chCacheKeyHolder);
    if (it == cachedChColliders.end() || it->second.empty()) {
        chCollider = createDefaultCharacterCollider(cc, newPos, newRot, ud, biNoLock);
        JPH_ASSERT(nullptr != chCollider);
    } else {
        auto& q = it->second;
        JPH_ASSERT(!q.empty());
        chCollider = q.back();
        q.pop_back();
        JPH_ASSERT(nullptr != chCollider);
    }

    auto chBodyID = chCollider->GetBodyID();

    if (0 < cc->parts_size()) {
        biNoLock->SetPositionAndRotation(chBodyID, newPos, newRot, EActivation::DontActivate);
        transientUdToChCollider[ud] = chCollider;
        activeChColliders.push_back(chCollider);
        biNoLock->SetUserData(chBodyID, ud);
        return chCollider;
    }

    /*
    [WARNING]

    The feasibility of this hack is based on 3 facts.
    1. There's no shared "Shape" instance between "CH_COLLIDER_T" instances (and no shared "RotatedTranslatedShape::mInnerShape" either).
    2. This function "getOrCreateCachedCharacterCollider_NotThreadSafe" is only used in a single-threaded context (i.e. as a preparation before the multi-threaded "PhysicsSystem::Update").
    3. Operator "=" for "RefConst<Shape>" would NOT call "Release()" when the new pointer address is the same as the old one.
    */
    const RotatedTranslatedShape* shape = static_cast<const RotatedTranslatedShape*>(chCollider->GetShape());
    JPH_ASSERT(nullptr != shape);
    const Vec3Arg previousShapeCom = shape->GetCenterOfMass();

    const CapsuleShape* innerShape = static_cast<const CapsuleShape*>(shape->GetInnerShape());
    JPH_ASSERT(nullptr != innerShape);
    const float existingRadius = innerShape->GetRadius();
    const float existingHalfHeight = innerShape->GetHalfHeightOfCylinder();
    const float existingDensity = innerShape->GetDensity();

    float newDensity = cDefaultChDensity;
    if (cc->has_collider_density()) {
        newDensity = (cc->collider_density());
    }

    int oldShapeRefCnt = shape->GetRefCount();
    int oldInnerShapeRefCnt = innerShape->GetRefCount();

    void* newInnerShapeBuffer = (void*)innerShape;
    CapsuleShape* newInnerShape = new (newInnerShapeBuffer) CapsuleShape(newHalfHeight, newRadius);
    newInnerShape->SetDensity(newDensity);

    void* newShapeBuffer = (void*)shape;
    RotatedTranslatedShape* newShape = new (newShapeBuffer) RotatedTranslatedShape(Vec3(0, newHalfHeight + newRadius, 0), Quat::sIdentity(), newInnerShape);

    /* [WARNING] 
    I've read the implementation of "JPH::Character::SetShape(...)" and carefully chosen to replace it with the following calls instead.
    
    Kindly note that the heap-memory of BOTH "chCollider->GetShape()" and "chBody->GetShape()" have already been refreshed by the placement-new of "newShape", hence we've already updated "chCollider->mShape" and "chBody->mShape" by far -- when assigned in [Character::Character](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Character/Character.cpp#L44) -> [BodyManager::AllocateBody(const BodyCreationSettings& settings)](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Body/BodyManager.cpp#L197), the "RefConst<Shape> Character.mShape" is shared to "RefConst<Shape> Body.mShape".
    */

    bool shapeChanged = false;
    if (existingRadius != newRadius || existingHalfHeight != newHalfHeight) {
        shapeChanged = true;
    } else if (existingDensity != newDensity) {
        shapeChanged = true;
    }

    int newInnerShapeRefCnt = (nullptr == newShape->GetInnerShape() ? 0 : newShape->GetInnerShape()->GetRefCount());
    JPH_ASSERT(oldInnerShapeRefCnt == newInnerShapeRefCnt);

    if (shapeChanged) {
        // See comments in "getOrCreateCachedBulletCollider_NotThreadSafe".
        biNoLock->NotifyShapeChanged(chBodyID, previousShapeCom, true, EActivation::DontActivate);  
    }

    while (newShape->GetRefCount() < oldShapeRefCnt) newShape->AddRef();
    while (newShape->GetRefCount() > oldShapeRefCnt) newShape->Release();
    int newShapeRefCnt = newShape->GetRefCount();
    JPH_ASSERT(oldShapeRefCnt == newShapeRefCnt);

    biNoLock->SetPositionAndRotation(chBodyID, newPos, newRot, EActivation::DontActivate);

    // must be active when called by "getOrCreateCachedCharacterCollider_NotThreadSafe"
    transientUdToChCollider[ud] = chCollider;
    activeChColliders.push_back(chCollider);
    biNoLock->SetUserData(chBodyID, ud);

    /*
    [TODO] Handle "getOrCreateCachedHurtboxCollider_NotThreadSafe" and "getOrCreateCachedShieldboxCollider_NotThreadSafe" if "cc" is configured correspondingly.
    */
    return chCollider;
}

BL_COLLIDER_T* BaseBattle::getOrCreateCachedBulletCollider_NotThreadSafe(const uint64_t ud, const BulletType blType, const BulletConfig* blConfig, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const Vec3Arg& newPos, const QuatArg& newRot) {
    EMotionType immediateMotionType = calcBlMotionType(blType);
    bool immediateIsSensor = calcBlIsSensor(blType);
    Vec3 newHalfExtent = Vec3(immediateBoxHalfSizeX, immediateBoxHalfSizeY, globalPrimitiveConsts->default_half_thickness());
    float newConvexRadius = 0;
    BL_COLLIDER_T* blCollider = nullptr;
    calcBlCacheKey(blType, immediateMotionType, immediateIsSensor, MyObjectLayers::MOVING, blCacheKeyHolder);
    auto it = cachedBlColliders.find(blCacheKeyHolder);
    switch (blType) {
        case MechanicalBouncerSpherical: {
            newConvexRadius = immediateBoxHalfSizeX;
            break;
        }
        default: {
            newConvexRadius = (immediateBoxHalfSizeX + immediateBoxHalfSizeY) * 0.5;
            if (globalPrimitiveConsts->default_half_thickness() < newConvexRadius) {
                newConvexRadius = globalPrimitiveConsts->default_half_thickness(); // Required by the underlying body creation 
            }
            break;
        }
    }

    float newDensity = (blConfig->has_collider_density() ? blConfig->collider_density() : cDefaultBlDensity);

    if (it == cachedBlColliders.end() || it->second.empty()) {
        ConvexShapeSettings* shapeSettings = nullptr; 
        switch (blType) {
            case BulletType::MechanicalBouncerSpherical: {
                shapeSettings = new SphereShapeSettings(newConvexRadius); // transient, to be discarded after creating "body"
                break;
            }
            default: {
                Vec3 newBoxHalfExtent(immediateBoxHalfSizeX, immediateBoxHalfSizeY, globalPrimitiveConsts->default_half_thickness());
                shapeSettings = new BoxShapeSettings(newBoxHalfExtent, newConvexRadius); // transient, to be discarded after creating "body"
                break;
            }
        }
        blCollider = createDefaultBulletCollider(blType, shapeSettings, immediateMotionType, immediateIsSensor, newPos, newRot, biNoLock);
        JPH_ASSERT(nullptr != blCollider);
    } else {
        auto& q = it->second;
        JPH_ASSERT(!q.empty());
        blCollider = q.back();
        q.pop_back();
        JPH_ASSERT(nullptr != blCollider);
    }

    const BodyID& bodyID = blCollider->GetID();
    const ConvexShape *existingShape = static_cast<const ConvexShape*>(blCollider->GetShape());
    const float existingDensity = existingShape->GetDensity();
    const Vec3 previousShapeCom = existingShape->GetCenterOfMass();
    const int oldShapeRefCnt = existingShape->GetRefCount();

    ConvexShape *newShape = nullptr;
    bool shapeChanged = false;

    switch (blType) {
        case MechanicalBouncerSpherical: {
            const SphereShape* castedExistingShape = static_cast<const SphereShape*>(existingShape);
            const float existingConvexRadius = castedExistingShape->GetRadius();
            newShape = new ((void*)castedExistingShape) SphereShape(newConvexRadius);
            if (existingConvexRadius != newConvexRadius) {
                shapeChanged = true;
            }
            break;
        }
        default: {
            const BoxShape* castedExistingShape = static_cast<const BoxShape*>(existingShape);
            const Vec3 existingHalfExtent = castedExistingShape->GetHalfExtent();
            newShape = new ((void*)castedExistingShape) BoxShape(newHalfExtent, newConvexRadius);
            if (existingHalfExtent != newHalfExtent) {
                shapeChanged = true;
            }
            break;
        }
    }

    newShape->SetDensity(newDensity);
    if (existingDensity != newDensity) {
        /* 
        This is a compromise, by the time of writing there's no better interface to update "JPH::Body.MotionProperties" after the attached "JPH::Shape.MassProperties" is changed. 

        Moreover, the placement-new of "newShape" will reset "JPH::ConvexShape.mDensity = 1000.0f", hence an invocation of "newShape->SetDensity(...)" is ALWAYS NECESSARY even if "existingDensity == newDensity".
        */
        shapeChanged = true;
    }

    if (shapeChanged) {
        /*
        [WARNING]
        After the placement-new of "newShape" above, "Body::mShape" is effectively updated, now we just have to call
        - "UpdateCenterOfMassInternal", and
        - "CalculateWorldSpaceBoundsInternal", and
        - "BroadPhase::NotifyBodiesAABBChanged" (this is necessary because we're only deactivating/activating cached bodies in "CalcSingleStep", i.e. NOT removing/adding), and
        - "BodyManager::InvalidateContactCache", with a slight loss of performance in "BodyManager::InvalidateContactCache" because of the use of unnecessary "BodyManager.mBodiesCacheInvalidMutex" in my case.

        Moreover, [the only spot "Body::IsCollisionCacheInvalid()" being used in Jolt Physics engine is together with "PhysicsSettings.mUseBodyPairContactCache"](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/PhysicsSystem.cpp#L1016).
        */
        biNoLock->NotifyShapeChanged(bodyID, previousShapeCom, true, EActivation::DontActivate);
        /*
        [REMINDER]

        The following calls are intentionally avoided.
        - "BodyInterface::SetShape(...)"/"Body::SetShapeInternal(...)" because the placement-new of "newShape" has already updated "blCollider->mShape", and "BodyInterface::NotifyShapeChanged" has taken care of the rest.
        */

    }

    while (newShape->GetRefCount() < oldShapeRefCnt) newShape->AddRef();
    while (newShape->GetRefCount() > oldShapeRefCnt) newShape->Release();
    int newShapeRefCnt = newShape->GetRefCount();
    JPH_ASSERT(oldShapeRefCnt == newShapeRefCnt);

    biNoLock->SetPositionAndRotation(bodyID, newPos, newRot, EActivation::DontActivate); // Will call "BroadPhase::NotifyBodiesAABBChanged"

    transientUdToBodyID[ud] = &bodyID;
    blCollider->SetUserData(ud);

    // must be active when called by "getOrCreateCachedBulletCollider_NotThreadSafe"
    activeBlColliders.push_back(blCollider);

    return blCollider;
}

TP_COLLIDER_T* BaseBattle::getOrCreateCachedTrapCollider_NotThreadSafe(uint64_t ud, const TrapConfig* tpConfig, const TrapConfigFromTiled* tpConfigFromTile, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const bool forConstraintHelperBody, const Vec3Arg& newPos, const QuatArg& newRot) {
    // [REMINDER] For a TwoBodyConstraint, "IsActive()" requires at least one of the bodies to be "Dynamic".
    EMotionType immediateMotionType;
    ObjectLayer immediateObjectLayer; 
    if (forConstraintHelperBody) {
        immediateMotionType = EMotionType::Static;
        immediateObjectLayer = MyObjectLayers::TRAP_HELPER; 
    } else {
        if (tpConfig->use_kinematic()) {
            immediateMotionType = EMotionType::Kinematic;
            immediateObjectLayer = MyObjectLayers::MOVING; 
        } else {
            immediateMotionType = EMotionType::Dynamic;
            immediateObjectLayer = MyObjectLayers::MOVING; 
        }
    }

    const bool immediateIsSensor = forConstraintHelperBody;
    const bool hasExtraCollidingSections = (!forConstraintHelperBody && nullptr != tpConfigFromTile && 0 < tpConfigFromTile->extra_colliding_sections_size());
    const uint64_t compoundGeometrySignature = hasExtraCollidingSections ? calcCompoundTrapGeometrySignature(tpConfigFromTile) : 0;
    calcTpCacheKey(tpConfig->tpt(), immediateMotionType, immediateIsSensor, immediateObjectLayer, tpCacheKeyHolder, hasExtraCollidingSections, compoundGeometrySignature);
    float halfThickness = globalPrimitiveConsts->default_barrier_half_thickness();
    if (!forConstraintHelperBody && globalPrimitiveConsts->tpts().rigid_toy() == tpConfig->tpt()) {
        const bool spinTiltsZ = nullptr != tpConfigFromTile
            && (0 != tpConfigFromTile->init_spin_ang_vel_x() || 0 != tpConfigFromTile->init_spin_ang_vel_y());
        if (spinTiltsZ) {
            // A 3D-spinning rigid body can tilt its legacy 2D thickness into X/Y; keep the collider compact there.
            const float minHalf = (immediateBoxHalfSizeX < immediateBoxHalfSizeY) ? immediateBoxHalfSizeX : immediateBoxHalfSizeY;
            if (minHalf > 1.0e-4f) halfThickness = minHalf;
        }
    }
    const Vec3 newHalfExtent = Vec3(immediateBoxHalfSizeX, immediateBoxHalfSizeY, halfThickness);
    float newConvexRadius = (newHalfExtent.GetX() + newHalfExtent.GetY()) * 0.5;
    if (globalPrimitiveConsts->default_barrier_half_thickness() < newConvexRadius) {
        newConvexRadius = globalPrimitiveConsts->default_barrier_half_thickness(); // Required by the underlying body creation 
    }

    float newDensity = forConstraintHelperBody ? 0
        : ((nullptr != tpConfigFromTile && tpConfigFromTile->has_collider_density()) ? tpConfigFromTile->collider_density() : cDefaultTpDensity);

    TP_COLLIDER_T* tpCollider = nullptr;
    auto it = cachedTpColliders.find(tpCacheKeyHolder);
    if (it == cachedTpColliders.end() || it->second.empty()) {
        if (hasExtraCollidingSections) {
            tpCollider = createDefaultCompoundTrapCollider(tpConfigFromTile, immediateBoxHalfSizeX, immediateBoxHalfSizeY, halfThickness, newConvexRadius, newDensity, newPos, newRot, immediateMotionType, immediateIsSensor, immediateObjectLayer);
        } else {
            tpCollider = createDefaultTrapCollider(newHalfExtent, newPos, newRot, newConvexRadius, immediateMotionType, immediateIsSensor, immediateObjectLayer, biNoLock);
        }
        JPH_ASSERT(nullptr != tpCollider);
    } else {
        auto& q = it->second;
        JPH_ASSERT(!q.empty());
        tpCollider = q.back();
        q.pop_back();
        JPH_ASSERT(nullptr != tpCollider);
    }

    const BodyID& bodyID = tpCollider->GetID();
    if (!hasExtraCollidingSections) {
        const BoxShape* shape = static_cast<const BoxShape*>(tpCollider->GetShape());
        const Vec3Arg previousShapeCom = shape->GetCenterOfMass(); 
        const int oldShapeRefCnt = shape->GetRefCount();
        const Vec3 existingHalfExtent = shape->GetHalfExtent();
        const float existingDensity = shape->GetDensity();
        bool shapeChanged = false;

        void* newShapeBuffer = (void*)shape;
        BoxShape *newShape = new (newShapeBuffer) BoxShape(newHalfExtent, newConvexRadius);
        newShape->SetDensity(newDensity);

        if (existingHalfExtent != newHalfExtent) {
            shapeChanged = true;
        } else if (existingDensity != newDensity) {
            shapeChanged = true;
        }
     
        if (shapeChanged) {
            // See comments in "getOrCreateCachedBulletCollider_NotThreadSafe".
            biNoLock->NotifyShapeChanged(bodyID, previousShapeCom, true, EActivation::DontActivate);  
        }

        while (newShape->GetRefCount() < oldShapeRefCnt) newShape->AddRef();
        while (newShape->GetRefCount() > oldShapeRefCnt) newShape->Release();
        int newShapeRefCnt = newShape->GetRefCount();
        JPH_ASSERT(oldShapeRefCnt == newShapeRefCnt);
    }

    biNoLock->SetPositionAndRotation(bodyID, newPos, newRot, EActivation::DontActivate); 

    if (forConstraintHelperBody) {
        transientUdToConstraintHelperBodyID[ud] = &bodyID;
        transientUdToConstraintHelperBody[ud] = tpCollider;
    } else {
        transientUdToBodyID[ud] = &bodyID;
        transientUdToTpCollider[ud] = tpCollider;
    }

    tpCollider->SetUserData(ud);

    // must be active when called by "getOrCreateCachedTrapCollider_NotThreadSafe"
    activeTpColliders.push_back(tpCollider);

    return tpCollider;
}

TR_COLLIDER_T* BaseBattle::getOrCreateCachedTriggerCollider_NotThreadSafe(const uint64_t ud, const uint32_t trt, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const Vec3Arg& newPos, const QuatArg& newRot) {
    calcTrCacheKey(trt, EMotionType::Static, true, MyObjectLayers::NON_MOVING, trCacheKeyHolder);
    Vec3 newHalfExtent = Vec3(immediateBoxHalfSizeX, immediateBoxHalfSizeY, globalPrimitiveConsts->default_half_thickness());
    float newConvexRadius = (immediateBoxHalfSizeX + immediateBoxHalfSizeY) * 0.5;
    if (globalPrimitiveConsts->default_half_thickness() < newConvexRadius) {
        newConvexRadius = globalPrimitiveConsts->default_half_thickness(); // Required by the underlying body creation 
    }
    TR_COLLIDER_T* trCollider = nullptr;
    auto it = cachedTrColliders.find(trCacheKeyHolder);
    if (it == cachedTrColliders.end() || it->second.empty()) {
        trCollider = createDefaultTriggerCollider(immediateBoxHalfSizeX, immediateBoxHalfSizeY, newConvexRadius, newPos, newRot, biNoLock);
        JPH_ASSERT(nullptr != trCollider);
    } else {
        auto& q = it->second;
        JPH_ASSERT(!q.empty());
        trCollider = q.back();
        q.pop_back();
        JPH_ASSERT(nullptr != trCollider);
    }

    const float newDensity = cDefaultBlDensity;

    const BodyID& bodyID = trCollider->GetID();
    const BoxShape* shape = static_cast<const BoxShape*>(trCollider->GetShape());
    const Vec3Arg previousShapeCom = shape->GetCenterOfMass();
    int oldShapeRefCnt = shape->GetRefCount();
    const Vec3 existingHalfExtent = shape->GetHalfExtent();
    auto existingDensity = shape->GetDensity();
    bool shapeChanged = false;

    void* newShapeBuffer = (void*)shape;
    BoxShape* newShape = new (newShapeBuffer) BoxShape(newHalfExtent, newConvexRadius);
    newShape->SetDensity(newDensity);

    if (existingHalfExtent != newHalfExtent) {
        shapeChanged = true; 
    } else if (existingDensity != newDensity) {
        shapeChanged = true; 
    }

    if (shapeChanged) {
        // See comments in "getOrCreateCachedBulletCollider_NotThreadSafe".
        biNoLock->NotifyShapeChanged(bodyID, previousShapeCom, true, EActivation::DontActivate);
    }

    while (newShape->GetRefCount() < oldShapeRefCnt) newShape->AddRef();
    while (newShape->GetRefCount() > oldShapeRefCnt) newShape->Release();
    int newShapeRefCnt = newShape->GetRefCount();
    JPH_ASSERT(oldShapeRefCnt == newShapeRefCnt);

    biNoLock->SetPositionAndRotation(bodyID, newPos, newRot, EActivation::DontActivate); // Will call "BroadPhase::NotifyBodiesAABBChanged"

    transientUdToBodyID[ud] = &bodyID;
    trCollider->SetUserData(ud);

    // must be active when called by "getOrCreateCachedTriggerCollider_NotThreadSafe"
    activeTrColliders.push_back(trCollider);

    return trCollider;
}

PK_COLLIDER_T* BaseBattle::getOrCreateCachedPickableCollider_NotThreadSafe(const uint64_t ud, const uint32_t pType, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const Vec3Arg& newPos, const QuatArg& newRot) {
    calcPkCacheKey(pType, EMotionType::Dynamic, false, MyObjectLayers::MOVING, pkCacheKeyHolder);
    Vec3 newHalfExtent = Vec3(immediateBoxHalfSizeX, immediateBoxHalfSizeY, globalPrimitiveConsts->default_half_thickness());
    float newConvexRadius = (immediateBoxHalfSizeX + immediateBoxHalfSizeY) * 0.5;
    if (globalPrimitiveConsts->default_half_thickness() < newConvexRadius) {
        newConvexRadius = globalPrimitiveConsts->default_half_thickness(); // Required by the underlying body creation 
    }
    PK_COLLIDER_T* pkCollider = nullptr;
    auto it = cachedPickableColliders.find(pkCacheKeyHolder);
    if (it == cachedPickableColliders.end() || it->second.empty()) {
        pkCollider = createDefaultPickableCollider(pType, immediateBoxHalfSizeX, immediateBoxHalfSizeY, newConvexRadius, newPos, newRot, biNoLock);
        JPH_ASSERT(nullptr != pkCollider);
    } else {
        auto& q = it->second;
        JPH_ASSERT(!q.empty());
        pkCollider = q.back();
        q.pop_back();
        JPH_ASSERT(nullptr != pkCollider);
    }

    const float newDensity = cDefaultBlDensity; 

    const BodyID& bodyID = pkCollider->GetID();
    const BoxShape* shape = static_cast<const BoxShape*>(pkCollider->GetShape());
    const Vec3Arg previousShapeCom = shape->GetCenterOfMass();
    int oldShapeRefCnt = shape->GetRefCount();
    const Vec3 existingHalfExtent = shape->GetHalfExtent();
    const float existingDensity = shape->GetDensity();

    void* newShapeBuffer = (void*)shape;
    BoxShape* newShape = new (newShapeBuffer) BoxShape(newHalfExtent, newConvexRadius);
    newShape->SetDensity(newDensity);

    bool shapeChanged = false;
    if (existingHalfExtent != newHalfExtent) {
        shapeChanged = true;
    } else if (existingDensity != newDensity) {
        shapeChanged = true;
    }
    
    if (shapeChanged) {
        // See comments in "getOrCreateCachedBulletCollider_NotThreadSafe".
        biNoLock->NotifyShapeChanged(bodyID, previousShapeCom, true, EActivation::DontActivate);
    }

    while (newShape->GetRefCount() < oldShapeRefCnt) newShape->AddRef();
    while (newShape->GetRefCount() > oldShapeRefCnt) newShape->Release();
    int newShapeRefCnt = newShape->GetRefCount();
    JPH_ASSERT(oldShapeRefCnt == newShapeRefCnt);

    biNoLock->SetPositionAndRotation(bodyID, newPos, newRot, EActivation::DontActivate); // Will call "BroadPhase::NotifyBodiesAABBChanged"

    transientUdToBodyID[ud] = &bodyID;
    pkCollider->SetUserData(ud);

    // must be active when called by "getOrCreateCachedPickableCollider_NotThreadSafe"
    activePickableColliders.push_back(pkCollider);

    return pkCollider;
}

NON_CONTACT_CONSTRAINT_T* BaseBattle::getOrCreateCachedNonContactConstraint_NotThreadSafe(const EConstraintType nonContactConstraintType, const EConstraintSubType nonContactConstraintSubType, Body* body1, Body* body2, JPH::ConstraintSettings* inConstraintSettings) {
    JPH_ASSERT(nullptr != body1);
    uint64_t ud1 = body1->GetUserData();
    uint64_t ud2 = nullptr == body2 ? 0 : body2->GetUserData();
    NON_CONTACT_CONSTRAINT_CACHE_KEY_T k(nonContactConstraintType, nonContactConstraintSubType, ud1, ud2);
    NON_CONTACT_CONSTRAINT_T* nonContactConstraint = nullptr;
    auto it = cachedNonContactConstraints.find(k);
    if (it == cachedNonContactConstraints.end() || it->second.empty()) {
        nonContactConstraint = createDefaultNonContactConstraint(nonContactConstraintType, nonContactConstraintSubType, body1, body2, inConstraintSettings);
        JPH_ASSERT(nullptr != nonContactConstraint);
    } else {
        auto& q = it->second;
        JPH_ASSERT(!q.empty());
        nonContactConstraint = q.back();
        q.pop_back();
        JPH_ASSERT(nullptr != nonContactConstraint);
    }
    
    int oldCRefCnt = nonContactConstraint->c->GetRefCount();
    const BodyID& newBodyID1 = body1->GetID();
    switch (nonContactConstraintType) {
    case EConstraintType::TwoBodyConstraint: {
        JPH_ASSERT(nullptr != body2);
        const BodyID& newBodyID2 = body2->GetID();
        switch (nonContactConstraintSubType) {
        case EConstraintSubType::MvSpin: {
            Constraint* cachedC = nonContactConstraint->c;
            MovementWithSpinConstraintSettings* castedExistingMovementWithSpinSettings = static_cast<MovementWithSpinConstraintSettings*>(inConstraintSettings);
            void* newNonContactConstraintBuffer = (void*)cachedC;
            MovementWithSpinConstraint* newMovementWithSpinConstraint = new (newNonContactConstraintBuffer) MovementWithSpinConstraint(*body1, *body2, *(castedExistingMovementWithSpinSettings));
            // [REMINDER] No need to call ["MovementWithSpinConstraint::NotifyShapeChanged(...)"](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/Constraint.h#L161 ) after this placement-new because "getOrCreateCachedNonContactConstraint_NotThreadSafe" always rebuilds the constraint from the current "Body"s after body creation/update.
            nonContactConstraint->c = newMovementWithSpinConstraint;
            break;
        }
        default:
            break;
        }
        break;
    }
    default:
        break;
    }

    while (nonContactConstraint->c->GetRefCount() < oldCRefCnt) nonContactConstraint->c->AddRef();
    while (nonContactConstraint->c->GetRefCount() > oldCRefCnt) nonContactConstraint->c->Release();

    nonContactConstraint->ud1 = ud1;
    nonContactConstraint->ud2 = ud2;

    // must be active when called by "getOrCreateCachedNonContactConstraint_NotThreadSafe"
    activeNonContactConstraints.push_back(nonContactConstraint);

    return nonContactConstraint;
}

void BaseBattle::processWallGrabbingPostPhysicsUpdate(const int currRdfId, const CharacterDownsync& currChd, CharacterDownsync* nextChd, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, const CH_COLLIDER_T* cv, bool inJumpStartupOrJustEnded) {
    switch (nextChd->ch_state()) {
    case Idle1:
    case Walking:
    case InAirIdle1NoJump:
    case InAirIdle1ByJump:
    case InAirIdle2ByJump:
    case InAirIdle1ByWallJump: {
        bool hasBeenOnWall = onWallSet.count(currChd.ch_state());
        // [WARNING] The "magic_frames_to_be_on_wall()" allows "InAirIdle1ByWallJump" to leave the current wall within a reasonable count of rdf count, instead of always forcing "InAirIdle1ByWallJump" to immediately stick back to the wall!
        bool enoughFramesInChState = InAirIdle2ByJump == currChd.ch_state()
            ?
            globalPrimitiveConsts->magic_frames_to_be_on_wall_air_jump() < currChd.frames_in_ch_state()
            :
            globalPrimitiveConsts->magic_frames_to_be_on_wall() < currChd.frames_in_ch_state();

        if (!inJumpStartupOrJustEnded && enoughFramesInChState) {
            nextChd->set_ch_state(OnWallIdle1);
        } else if (!inJumpStartupOrJustEnded && hasBeenOnWall) {
            nextChd->set_ch_state(currChd.ch_state());
        }

        break;
    }
    }
}

bool BaseBattle::transitToDying(const int currRdfId, const CharacterDownsync& currChd, const bool cvInAir, CharacterDownsync* nextChd) {
    if (CharacterState::Dying == currChd.ch_state()) return false;
    nextChd->set_ch_state(CharacterState::Dying);
    nextChd->set_frames_in_ch_state(0);
    nextChd->set_frames_to_recover(globalPrimitiveConsts->dying_frames_to_recover());
    nextChd->set_frames_invincible(0);
    nextChd->set_def1_broken_rdf_countdown(0);
    nextChd->set_hp(0);
    if (!cvInAir) {
        nextChd->set_vel_x(currChd.ground_vel_x());
        nextChd->set_vel_y(currChd.ground_vel_y());
    }
    return true;
}

bool BaseBattle::transitToDying(const int currRdfId, const PlayerCharacterDownsync& currPlayer, const bool cvInAir, PlayerCharacterDownsync* nextPlayer) {
    auto& currChd = currPlayer.chd();
    auto nextChd = nextPlayer->mutable_chd();
#ifndef NDEBUG
    std::ostringstream oss;
    oss << "@currRdfId=" << currRdfId << ", player joinIndex=" << currPlayer.join_index() << " is dead with nextChd->position=(" << nextChd->x() << "," << nextChd->y() << "), orig next_ch_state=" << nextChd->ch_state() << ", orig next_frames_in_ch_state=" << nextChd->frames_in_ch_state() << ", fallenDeathHeight=" << fallenDeathHeight << ", will transit into Dying";
    Debug::Log(oss.str(), DColor::Orange);
#endif
    bool res = transitToDying(currRdfId, currChd, cvInAir, nextChd);
    return res;
}

bool BaseBattle::transitToDying(const int currRdfId, const NpcCharacterDownsync& currNpc, const bool cvInAir, NpcCharacterDownsync* nextNpc) {
    auto& currChd = currNpc.chd();
    auto nextChd = nextNpc->mutable_chd();
    bool res = transitToDying(currRdfId, currChd, cvInAir, nextChd);
#ifndef NDEBUG
    std::ostringstream oss;
    oss << "@currRdfId=" << currRdfId << ", NPC id=" << currNpc.id() << " is dead with nextChd->position=(" << nextChd->x() << "," << nextChd->y() << "), orig next_ch_state=" << nextChd->ch_state() << ", orig next_frames_in_ch_state=" << nextChd->frames_in_ch_state() << ", fallenDeathHeight=" << fallenDeathHeight << ", will transit into Dying";
    Debug::Log(oss.str(), DColor::Orange);
#endif
    // For NPC should also reset patrol book-keepers
    nextNpc->set_frames_in_patrol_cue(0);
    return res;
}

bool BaseBattle::transitToDying(const int currRdfId, const Trap& currTp, Trap* nextTp) {
    if (TrapState::TpDead == currTp.trap_state()) return false;
    nextTp->set_trap_state(TrapState::TpDead);
    nextTp->set_frames_in_trap_state(0);
    nextTp->set_hp(0);
    return true;
}

uint64_t BaseBattle::calcBeatsCntCreditorUd(const CharacterDownsync& deadChd, const uint64_t deadUd) {
    uint64_t offenderUd = deadChd.last_damaged_by_ud();
    if (0 == offenderUd || offenderUd == deadUd) return 0;
    if (UDT_PLAYER != getUDT(offenderUd)) return 0;
    return offenderUd;
}

void BaseBattle::queueBeatsCntInc(const CharacterDownsync& deadChd, const uint64_t deadUd) {
    uint64_t creditorUd = calcBeatsCntCreditorUd(deadChd, deadUd);
    if (0 == creditorUd) return;

    auto it = transientOffenderUdToBeatsCntInc.find(creditorUd);
    if (it == transientOffenderUdToBeatsCntInc.end()) return;
    it->second.fetch_add(1, std::memory_order_relaxed);
}

void BaseBattle::applyBeatsCntInc(const uint64_t creditorUd, const int inc) {
    if (0 >= inc) return;

    auto it = transientUdToNextPlayer.find(creditorUd);
    if (it == transientUdToNextPlayer.end()) return;
    PlayerCharacterDownsync* creditorNextPlayer = it->second;
    creditorNextPlayer->set_beats_cnt(creditorNextPlayer->beats_cnt() + inc);
}

void BaseBattle::creditKillerOf(const CharacterDownsync& deadChd, const uint64_t deadUd) {
    uint64_t creditorUd = calcBeatsCntCreditorUd(deadChd, deadUd);
    if (0 == creditorUd) return;
    applyBeatsCntInc(creditorUd, 1);
}

void BaseBattle::updateChColliderBeforePhysicsUpdate_ThreadSafe(uint64_t ud, CH_COLLIDER_T* chCollider, const float dt, const CharacterDownsync& currChd, const CharacterConfig* cc, const InputInducedMotion* inInputInducedMotion, const bool inGravityDirty, const bool inFrictionDirty) {
        /*
        From the source codes of [JPH::Body](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Body/Body.h) and [MotionProperties](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Body/MotionProperties.h#L148) it seems like "accelerations" are only calculated during stepping, not cached.
        */
        auto bodyID = chCollider->GetBodyID();
        bool currChdCrouching = isCrouching(currChd.ch_state(), cc);
        
        Vec3 effForceCOM = (currChdCrouching ? Vec3::sZero() : inInputInducedMotion->forceCOM);
        
        if (!inGravityDirty) {
            if (onWallSet.count(currChd.ch_state())) {
                bi->SetGravityFactor(bodyID, 0);
            } else if (currChd.omit_gravity()) {
                bi->SetGravityFactor(bodyID, 0);
            } else if (cc->omit_gravity()) {
                if (InAirIdle1NoJump == currChd.ch_state() && cc->anti_gravity_when_idle()) {
                    bi->SetGravityFactor(bodyID, -1);
                } else {
                    if (Dying == currChd.ch_state()) {
                        bi->SetGravityFactor(bodyID, 1);
                    } else {
                        bi->SetGravityFactor(bodyID, 0);
                    } 
                }
            } else {
                if (currChd.btn_a_holding_rdf_cnt() > globalPrimitiveConsts->jump_holding_rdf_cnt_threshold_1()) {
                    bi->SetGravityFactor(bodyID, 0.75);
                } else {
                    bi->SetGravityFactor(bodyID, 1);
                }
            }
        }
    
        if (!inFrictionDirty) {
            if (atkedSet.count(currChd.ch_state()) || noOpSet.count(currChd.ch_state())) {
                bi->SetFriction(bodyID, globalPrimitiveConsts->walkstopping_ch_friction());
            }
        }

        bi->AddForceAndTorque(bodyID, effForceCOM, inInputInducedMotion->torqueCOM, EActivation::DontActivate);
        bi->SetLinearAndAngularVelocity(bodyID, inInputInducedMotion->velCOM, Vec3::sZero());
/*
#ifndef NDEBUG
        if (Walking == currChd.ch_state()) {
            std::ostringstream oss;
            oss << "updateChColliderBeforePhysicsUpdate_ThreadSafe/character ud=" << ud << " is walking by effForceCOM=(" << effForceCOM.GetX() << "," << effForceCOM.GetY() << "), velCOM=(" << inInputInducedMotion->velCOM.GetX() << ", " << inInputInducedMotion->velCOM.GetY() << ")" << std::endl;
            Debug::Log(oss.str(), DColor::Orange);
        } else if (CrouchIdle1 == currChd.ch_state()) {
            std::ostringstream oss;
            const TransformedShape& lhsTs = bi->GetTransformedShape(bodyID);
            const AABox& lhsAABB = lhsTs.GetWorldSpaceBounds();
            oss << "lhs player crouching idle1 at lhsAABB=(minY:" << lhsAABB.mMin.GetY() << ", maxY:" << lhsAABB.mMax.GetY() << ")";
            Debug::Log(oss.str(), DColor::Yellow);
        }
#endif
*/
        // [REMINDER] "CharacterVirtual" maintains its own "mLinearVelocity" (https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Character/CharacterVirtual.h#L709) -- and experimentally setting velocity of its "mInnerBodyID" doesn't work (if "mInnerBodyID" was even set).
}

RenderFrame* BaseBattle::CalcSingleStep(const int currRdfId, int delayedIfdId, InputFrameDownsync* delayedIfd) {
    const RenderFrame* currRdf = rdfBuffer.GetByFrameId(currRdfId);
    if (nullptr == currRdf) return nullptr;
    RenderFrame* nextRdf = rdfBuffer.GetByFrameId(currRdfId + 1);
    if (!nextRdf) {
        nextRdf = rdfBuffer.DryPut();
    }
    preallocateRdfArrays(nextRdf);

    CopyRdf(currRdf, nextRdf);
    nextRdf->set_id(currRdfId + 1);
    elapse1RdfForRdf(currRdfId, nextRdf);

    float dt = globalPrimitiveConsts->estimated_seconds_per_rdf();

    mNextRdfBulletIdCounter = nextRdf->bullet_id_counter();
    mNextRdfBulletCount = nextRdf->bullet_count();

    mNextRdfNpcIdCounter = nextRdf->npc_id_counter();
    mNextRdfNpcCount = nextRdf->npc_count();


    mNextRdfPickableIdCounter = nextRdf->pickable_id_counter();
    mNextRdfPickableCount = nextRdf->pickable_count();

    mNextRdfTrapIdCounter = nextRdf->trap_id_counter();
    mNextRdfTriggerCount = nextRdf->trigger_count();

    mNextRdfDynamicTrapCount = nextRdf->dynamic_trap_count();

    // Resolve the battle-scope drop tables here, outside the step's jobs: the only consumer is the single-threaded
    // death loop below, so building them at step start keeps that loop free of lazy-build branching and allocation.
    ensureResolvedDropOptions();

    batchPutIntoPhySysFromCache(currRdfId, currRdf, nextRdf, dt);

    StepResult* stepResult = stepResultBuffer.GetByFrameId(currRdfId + 1);
    if (!stepResult) {
        stepResult = stepResultBuffer.DryPut();
    }
    ResetStepResult(stepResult);
    mNextRdfAimingRayCount = 0;
    mNextRdfFulfilledTriggerCount = 0;
    mNextRdfPreparedTriggerUdCnt = 0;

    for (int i = 0; i < currRdf->trigger_count(); i++) {
        const Trigger& currTrigger = currRdf->triggers(i);
        uint32_t triggerId = currTrigger.id();
        if (globalPrimitiveConsts->terminating_trigger_id() == triggerId) break;
        const uint32_t trt = currTrigger.trt();

        Trigger* nextTrigger = nextRdf->mutable_triggers(i);

        auto ud = calcUserData(currTrigger);
        if (globalPrimitiveConsts->trts().indi_wave_pickable_spawner() == trt) {
            stepSingleIndiWavePickableSpawner(currRdfId, currTrigger, nextTrigger, nextRdf, stepResult);
        } else if (globalPrimitiveConsts->trts().indi_wave_npc_spawner() == trt) {
            stepSingleIndiWaveNpcSpawner(currRdfId, currTrigger, nextTrigger, nextRdf, stepResult, currRdf->npc_count());
        } else if (TRT_REFLECTING_POOL == trt) {
            stepReflectingPoolTriggerState(currRdfId, currTrigger, nextTrigger, nextRdf, stepResult);
        } else {
            stepOtherSingleTriggerState(currRdfId, currTrigger, nextTrigger, nextRdf, stepResult);
        }

        // [WARNING] Recover "magic_quota_infinite" after "stepOtherSingleTriggerState", NOT BEFORE.
        if (0 >= currTrigger.quota()) {
            TriggerConfigFromTiled* triggerConfigFromTiled = nullptr;
            uint32_t steppingTriggerId = currTrigger.id();
            auto itTriggerCfg = triggerConfigFromTileDict.find(steppingTriggerId);
            if (itTriggerCfg != triggerConfigFromTileDict.end()) {
                triggerConfigFromTiled = itTriggerCfg->second;
                if (globalPrimitiveConsts->magic_quota_infinite() == triggerConfigFromTiled->quota()) {
                    nextTrigger->set_quota(globalPrimitiveConsts->magic_quota_infinite());
                }
            }
        }
    }

    JobSystem::Barrier* prePhysicsUpdateMTBarrier = jobSys->CreateBarrier();
    for (int i = 0; i < playersCnt; i++) {
        uint64_t singleInput = delayedIfd->input_list(i);
        auto handle = createGuardedJob(jobSys, "player-pre-physics-update", JPH::Color::sBlack, [currRdfId, i, currRdf, nextRdf, this, singleInput, dt]() {
            const PlayerCharacterDownsync& currPlayer = currRdf->players(i);
            auto ud = calcUserData(currPlayer);
            auto itChCollider = transientUdToChCollider.find(ud);
            if (itChCollider == transientUdToChCollider.end()) return;
            auto itInputInducedMotion = transientUdToInputInducedMotion.find(ud);
            if (itInputInducedMotion == transientUdToInputInducedMotion.end()) return;
            InputInducedMotion* inputInducedMotion = itInputInducedMotion->second;
            CH_COLLIDER_T* chCollider = itChCollider->second;
            PlayerCharacterDownsync* nextPlayer = nextRdf->mutable_players(i); // [WARNING] The indices of "currRdf->players" and "nextRdf->players" are ALWAYS FULLY ALIGNED.
            const CharacterDownsync& currChd = currPlayer.chd();
            CharacterDownsync* nextChd = nextPlayer->mutable_chd();
            inputInducedMotion->velCOM.Set(currChd.vel_x(), currChd.vel_y(), currChd.vel_z());
            bool gravityDirty = false, frictionDirty = false;
            const CharacterConfig* cc = getCc(currChd.species_id());
            if (!noOpSet.count(currChd.ch_state())) {
                const CharacterBattleSpecificConfig* chOverride = getChOverride(ud);
                if (onWallSet.count(currChd.ch_state())) {
                    inputInducedMotion->velCOM.SetY(cc->wall_slide_vel_y());
                }
                auto currChState = currChd.ch_state();
                bool currNotDashing = BaseBattleCollisionFilter::chIsNotDashing(currChd);
                bool currDashing = !currNotDashing;
                bool currWalking = walkingSet.count(currChState);
                bool currEffInAir = isEffInAir(currChd, currNotDashing);
                bool currOnWall = onWallSet.count(currChState);
                bool currCrouching = isCrouching(currChState, cc);
                bool currAtked = atkedSet.count(currChState);
                bool currInBlockStun = isInBlockStun(currChd);
                const DebuffConfig* currDebuffConfig = findActiveElementalDebuffConfig(currChd);
                bool currParalyzed = (nullptr != currDebuffConfig && DebuffType::PositionLockedOnly == currDebuffConfig->type());

                int patternId = globalPrimitiveConsts->pattern_id_no_op();
                int effDx = 0, effDy = 0;
                InputFrameDecoded ifDecodedHolder;
                decodeInput(singleInput, &ifDecodedHolder);
                Quat currChdQ;
                Vec3 currChdFacing;
                BaseBattleCollisionFilter::calcChdFacing(currChd, currChdQ, currChdFacing);
                deriveCharacterOpPattern(currRdfId, currChd, currChdFacing, cc, chOverride, nextChd, currEffInAir, currNotDashing, ifDecodedHolder, patternId, effDx, effDy);
                bool slowDownToAvoidOverlap = false;
                bool usedSkill = false;
                const MassProperties massProps = chCollider->GetShape()->GetMassProperties();

                const bool currIsFlying = (currChd.omit_gravity() || cc->omit_gravity());

                processSingleCharacterInput(currRdfId, dt, patternId, effDx, effDy, slowDownToAvoidOverlap, currChd, massProps, currChdFacing, ud, currEffInAir, currCrouching, currOnWall, currDashing, currWalking, currInBlockStun, currAtked, currParalyzed, currIsFlying, cc, chOverride, nextChd, nextRdf, usedSkill, chCollider, inputInducedMotion, gravityDirty, frictionDirty);
            }

             updateChColliderBeforePhysicsUpdate_ThreadSafe(ud, chCollider, dt, currChd, cc, inputInducedMotion, gravityDirty, frictionDirty); 
        }, 0);
        prePhysicsUpdateMTBarrier->AddJob(handle);
    }

    for (int i = 0; i < currRdf->npc_count(); i++) {
        if (globalPrimitiveConsts->terminating_character_id() == currRdf->npcs(i).id()) break;
        auto handle = createGuardedJob(jobSys, "npc-pre-physics-update", JPH::Color::sBlack, [currRdfId, i, currRdf, nextRdf, this, dt]() {
            const NpcCharacterDownsync& currNpc = currRdf->npcs(i);
            auto ud = calcUserData(currNpc);
            auto itChCollider = transientUdToChCollider.find(ud);
            if (itChCollider == transientUdToChCollider.end()) return;
            auto itInputInducedMotion = transientUdToInputInducedMotion.find(ud);
            if (itInputInducedMotion == transientUdToInputInducedMotion.end()) return;
            InputInducedMotion* inputInducedMotion = itInputInducedMotion->second;
            CH_COLLIDER_T* chCollider = itChCollider->second;
            NpcCharacterDownsync* nextNpc = nextRdf->mutable_npcs(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadNpcs", hence the indices of "currRdf->npcs" and "nextRdf->npcs" are FULLY ALIGNED.
            const CharacterDownsync& currChd = currNpc.chd();
            CharacterDownsync* nextChd = nextNpc->mutable_chd();
            inputInducedMotion->velCOM.Set(currChd.vel_x(), currChd.vel_y(), currChd.vel_z());
            bool gravityDirty = false, frictionDirty = false;
            const CharacterConfig* cc = getCc(currChd.species_id());
            if (!noOpSet.count(currChd.ch_state()) || Awaking == currChd.ch_state()) {
                const CharacterBattleSpecificConfig* chOverride = getChOverride(ud);
                auto currChState = currChd.ch_state();
                bool currNotDashing = BaseBattleCollisionFilter::chIsNotDashing(currChd);
                bool currDashing = !currNotDashing;
                bool currWalking = walkingSet.count(currChState);
                bool currEffInAir = isEffInAir(currChd, currNotDashing);
                bool currOnWall = onWallSet.count(currChState);
                bool currCrouching = isCrouching(currChState, cc);
                bool currAtked = atkedSet.count(currChState);
                bool currInBlockStun = isInBlockStun(currChd);
                const DebuffConfig* currDebuffConfig = findActiveElementalDebuffConfig(currChd);
                bool currParalyzed = (nullptr != currDebuffConfig && DebuffType::PositionLockedOnly == currDebuffConfig->type());

                int patternId = globalPrimitiveConsts->pattern_id_no_op();
                int effDx = 0, effDy = 0;
                InputFrameDecoded ifDecodedHolder;
                uint64_t singleInput = nextNpc->cached_cue_cmd();
                decodeInput(singleInput, &ifDecodedHolder); 
                Quat currChdQ;
                Vec3 currChdFacing;
                BaseBattleCollisionFilter::calcChdFacing(currChd, currChdQ, currChdFacing);
                deriveCharacterOpPattern(currRdfId, currChd, currChdFacing, cc, chOverride, nextChd, currEffInAir, currNotDashing, ifDecodedHolder, patternId, effDx, effDy);

                bool slowDownToAvoidOverlap = false; // TODO
                bool usedSkill = false;

                const MassProperties massProps = chCollider->GetShape()->GetMassProperties();

                const bool currIsFlying = (currChd.omit_gravity() || cc->omit_gravity());

                processSingleCharacterInput(currRdfId, dt, patternId, effDx, effDy, slowDownToAvoidOverlap, currChd, massProps, currChdFacing, ud, currEffInAir, currCrouching, currOnWall, currDashing, currWalking, currInBlockStun, currAtked, currParalyzed, currIsFlying, cc, chOverride, nextChd, nextRdf, usedSkill, chCollider, inputInducedMotion, gravityDirty, frictionDirty);
                
                if (usedSkill) {
                    nextNpc->set_cached_cue_cmd(0);
                }
            } else if (Dimmed == currChd.ch_state()) {
                const uint64_t subscribingToTriggerUd = calcTriggerUserData(currNpc.subscribes_to_trigger_id());;
                const Trigger* currSubscribingToTrigger = transientUdToCurrTrigger.at(subscribingToTriggerUd);
                const Trigger* nextSubscribingToTrigger = transientUdToNextTrigger.at(subscribingToTriggerUd);
                const bool subscribingToTriggerMainCycleTicked = (nextSubscribingToTrigger->quota() < currSubscribingToTrigger->quota());

                if (subscribingToTriggerMainCycleTicked) {
                    nextNpc->set_activated_rdf_id(currRdfId);
                    if (cc->omit_gravity() && cc->anti_gravity_when_idle()) {
                        // Anti-gravity flyers (Bat1) wake directly into their resting InAirIdle1NoJump state instead of
                        // going Awaking -> Idle1. With gravity factor 0 in that state they stay on their perch bar
                        // until the normal Bat1 reaction spots the player. Other species keep the Awaking path below.
                        nextChd->set_ch_state(InAirIdle1NoJump);
                        nextChd->set_frames_in_ch_state(0);
                        nextChd->set_frames_invincible(0);
                        nextChd->set_frames_to_recover(0);
                    } else {
                        nextChd->set_ch_state(Awaking);
                        nextChd->set_frames_in_ch_state(0);
                        nextChd->set_frames_invincible(0 >= cc->awaking_frames_invincible() ? globalPrimitiveConsts->default_awaking_frames() : cc->awaking_frames_invincible());
                        nextChd->set_frames_to_recover(0 >= cc->awaking_frames_to_recover() ? globalPrimitiveConsts->default_awaking_frames() : cc->awaking_frames_to_recover());
                    }
                }
            }

            updateChColliderBeforePhysicsUpdate_ThreadSafe(ud, chCollider, dt, currChd, cc, inputInducedMotion, gravityDirty, frictionDirty);
        }, 0);
        prePhysicsUpdateMTBarrier->AddJob(handle);
    }

    // Update positions and velocities of active bullets
    for (int i = 0; i < currRdf->bullet_count(); i++) {
        const Bullet& currBl = currRdf->bullets(i);
        if (globalPrimitiveConsts->terminating_bullet_id() == currBl.id()) break;
        auto handle = createGuardedJob(jobSys, "bullet-pre-physics-update", JPH::Color::sBlack, [currRdfId, i, currRdf, nextRdf, this, dt]() {
            const Bullet& currBl = currRdf->bullets(i);
            Bullet* nextBl = nextRdf->mutable_bullets(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadBullets", hence the indices of "currRdf->bullets" and "nextRdf->bullets" are FULLY ALIGNED.
            auto ud = calcUserData(currBl);
            auto itBodyID = transientUdToBodyID.find(ud);
            if (itBodyID == transientUdToBodyID.end()) return;
            const BodyID bodyID = *(itBodyID->second);

            bi->SetLinearAndAngularVelocity(bodyID, Vec3(nextBl->vel_x(), nextBl->vel_y(), nextBl->vel_z()), Vec3::sZero());
            const Skill* skill = nullptr;
            const BulletConfig* blConfig = nullptr;
            FindBulletConfig(currBl.skill_id(), currBl.active_skill_hit(), skill, blConfig, globalConfigConsts->skill_configs());
            switch (blConfig->b_type()) {
            case BulletType::Melee:
                bi->SetMotionQuality(bodyID, EMotionQuality::Discrete);
                break;
            default:
                bi->SetMotionQuality(bodyID, EMotionQuality::LinearCast);
                break;
            }

            if (blConfig->has_gravity_factor()) {
                bi->SetGravityFactor(bodyID, blConfig->gravity_factor());
/*
#ifndef NDEBUG
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", bullet id=" << currBl.id() << " has gFactory=" << blConfig->gravity_factor() << ", frames_in_bl_state=" << currBl.frames_in_bl_state() << ", set vel=(" << nextBl->vel_x() << "," << nextBl->vel_y() << ")";
                Debug::Log(oss.str(), DColor::Orange);
#endif
*/
            } else {
                bi->SetGravityFactor(bodyID, 0);
            }

            if (blConfig->has_friction()) {
                bi->SetFriction(bodyID, blConfig->friction());
            } else {
                bi->SetFriction(bodyID, globalPrimitiveConsts->default_bullet_friction());
            }

            if (BulletType::GroundWave == blConfig->b_type()) {
                bi->SetRestitution(bodyID, 0);
            } else if (blConfig->has_restitution()) {
                bi->SetRestitution(bodyID, blConfig->restitution());
            } else {
                bi->SetRestitution(bodyID, globalPrimitiveConsts->default_bullet_restitution());
            }
        }, 0);
        prePhysicsUpdateMTBarrier->AddJob(handle);
    }

    for (int i = 0; i < currRdf->dynamic_trap_count(); i++) {
        const Trap& currTp = currRdf->dynamic_traps(i);
        if (globalPrimitiveConsts->terminating_trap_id() == currTp.id()) break;
        auto handle = createGuardedJob(jobSys, "dynamic-trap-pre-physics-update", JPH::Color::sBlack, [currRdfId, i, currRdf, nextRdf, this, dt]() {
            /*
            [REMINDER]

            W.r.t. the phySys, position and rotation setup was done earlier in "batchPutIntoPhySysFromCache", and velocity setup will be done later in "batchNonContactConstraintsSetupFromCache", both single-threaded.
            */ 
            const Trap& currTp = currRdf->dynamic_traps(i);
            Trap* nextTp = nextRdf->mutable_dynamic_traps(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadDynamicTraps", hence the indices of "currRdf->dynamic_traps" and "nextRdf->dynamic_traps" are FULLY ALIGNED.
            auto ud = calcUserData(currTp);
            auto itTrapBodyID = transientUdToBodyID.find(ud);
            if (itTrapBodyID == transientUdToBodyID.end()) return;

            const uint32_t tpt = currTp.tpt();
            const BodyID bodyID = *(itTrapBodyID->second);

            const TrapConfig* tpConfig = nullptr;
            const TrapConfigFromTiled* tpConfigFromTile = nullptr;
            FindTrapConfig(tpt, currTp.id(), trapConfigFromTileDict, tpConfig, tpConfigFromTile, globalConfigConsts->trap_configs());

            if (tpConfigFromTile->has_gravity_factor()) {
                biNoLock->SetGravityFactor(bodyID, tpConfigFromTile->gravity_factor()); 
            } else {
                biNoLock->SetGravityFactor(bodyID, 0); 
            }

            if (tpConfigFromTile->has_friction()) {
                biNoLock->SetFriction(bodyID, tpConfigFromTile->friction()); 
            } else {
                biNoLock->SetFriction(bodyID, globalPrimitiveConsts->default_trap_friction()); 
            } 

            if (tpConfigFromTile->has_restitution()) {
                biNoLock->SetRestitution(bodyID, tpConfigFromTile->restitution()); 
            } else {
                biNoLock->SetRestitution(bodyID, globalPrimitiveConsts->default_trap_restitution()); 
            }

            if (tpConfigFromTile->has_barrier_attr()) {
                const BarrierColliderAttr& barrierAttr = tpConfigFromTile->barrier_attr();
                if (barrierAttr.provides_damage()) {
                    auto itTrapTerrainSpikeShapes = transientUdToTrapTerrainSpikeShapes.find(ud);
                    if (terrainSpikeAllowedTrapStateSet.count(currTp.trap_state())
                        && itTrapTerrainSpikeShapes != transientUdToTrapTerrainSpikeShapes.end()
                        && !itTrapTerrainSpikeShapes->second.empty()) {
                        const Vec3 pos(currTp.x(), currTp.y(), currTp.z());
                        const Quat rot(currTp.q_x(), currTp.q_y(), currTp.q_z(), currTp.q_w());
                        const uint64_t trapIdPart = (ud & UD_PAYLOAD_STRIPPER);
                        const uint64_t sectionCnt = itTrapTerrainSpikeShapes->second.size();
                        for (uint32_t sectionIndex = 0; sectionIndex < sectionCnt; ++sectionIndex) {
                            const uint64_t bulletKey = (static_cast<uint64_t>(sectionIndex) << 32) | trapIdPart;
                            if (transientTrapTerrainSpikeBulletKeys.count(bulletKey)) continue;
                            addNewTerrainSpikeToNextFrame(currRdfId, pos, rot, nextRdf, ud, resolveTrapBulletTeamId(currTp, tpConfigFromTile), sectionIndex);
                        }
                    }
                }
            }
        }, 0);
        prePhysicsUpdateMTBarrier->AddJob(handle);
    }

    for (int i = 0; i < currRdf->pickable_count(); i++) {
        const Pickable& currPk = currRdf->pickables(i);
        if (globalPrimitiveConsts->terminating_pickable_id() == currPk.id()) break;
        if (PickableState::PConsumed == currPk.pk_state() && 0 != currPk.picker_ud()) {
            Pickable* nextPk = nextRdf->mutable_pickables(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadPickables", hence the indices of "currRdf->pickables" and "nextRdf->pickables" are FULLY ALIGNED.
            const CharacterDownsync& pickerChd = immutableCurrChdFromUd(currPk.picker_ud());
            const CharacterConfig* cc = getCc(pickerChd.species_id());
            float capsuleRadius = 0, capsuleHalfHeight = 0;
            calcChdShape(&pickerChd, pickerChd.ch_state(), cc, capsuleRadius, capsuleHalfHeight);
            nextPk->set_x(pickerChd.x());
            nextPk->set_y(pickerChd.y() + capsuleHalfHeight);
            nextPk->set_z(pickerChd.z());
            continue;
        }
        if (PickableState::PIdle != currPk.pk_state()) {
            continue;
        }
        auto handle = createGuardedJob(jobSys, "pk-pre-physics-update", JPH::Color::sBlack, [currRdfId, i, currRdf, nextRdf, this, dt]() {
            const Pickable& currPk = currRdf->pickables(i);
            Pickable* nextPk = nextRdf->mutable_pickables(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadPickables", hence the indices of "currRdf->pickables" and "nextRdf->pickables" are FULLY ALIGNED.
            auto ud = calcUserData(currPk);
            auto itBodyID = transientUdToBodyID.find(ud);
            if (itBodyID == transientUdToBodyID.end()) return;
            const BodyID bodyID = *(itBodyID->second);

            bi->SetLinearAndAngularVelocity(bodyID, Vec3(nextPk->vel_x(), nextPk->vel_y(), nextPk->vel_z()), Vec3::sZero());
        }, 0);
        prePhysicsUpdateMTBarrier->AddJob(handle);
    }

    jobSys->WaitForJobs(prePhysicsUpdateMTBarrier);
    jobSys->DestroyBarrier(prePhysicsUpdateMTBarrier);

    /*
    [WARNING] Upon constructors of NON_CONTACT_CONSTRAINT_T classes, lots of member variable setups are done based on Body position, rotation and motion properties -- therefore it's best to setup NON_CONTACT_CONSTRAINT_T instances AFTER all the "bi->SetPositionAndRotation/SetLinearAndAngularVelocity" invocations within "prePhysicsUpdateMTBarrier". 
    */
    batchNonContactConstraintsSetupFromCache(currRdfId, currRdf, nextRdf);

    // [REMINDER] The "class CharacterVirtual" instances WOULDN'T participate in "phySys->Update(...)" IF they were NOT filled with valid "mInnerBodyID". See "RuleOfThumb.md" for details.
    phySys->Update(dt, globalPrimitiveConsts->default_phy_sys_substep_cnt(), globalTempAllocator, jobSys);

    // [REMINDER] From now on, we can safely use "biNoLock" because there'd be NO USE of "bi->SetXxx(...)"!
    JobSystem::Barrier* postPhysicsUpdateMTBarrier1 = jobSys->CreateBarrier();
    const BaseBattle* battle = this;
    for (int i = 0; i < playersCnt; i++) {
        auto handle = createGuardedJob(jobSys, "player-post-physics-update", JPH::Color::sBlack, [currRdfId, i, currRdf, nextRdf, this, dt, stepResult]() {
            auto currPlayer = currRdf->players(i);
            auto nextPlayer = nextRdf->mutable_players(i); // [WARNING] The indices of "currRdf->players" and "nextRdf->players" are ALWAYS FULLY ALIGNED.
            const CharacterDownsync& currChd = currPlayer.chd();
            auto nextChd = nextPlayer->mutable_chd();

            auto ud = calcUserData(currPlayer);
            JPH_ASSERT(transientUdToChCollider.count(ud));

            const CharacterConfig* cc = getCc(currChd.species_id());
            const CharacterBattleSpecificConfig* chOverride = getChOverride(ud);
            bool groundBodyIsChCollider = false, isDead = false; 
            CH_COLLIDER_T* single = transientUdToChCollider.at(ud);

            bool currNotDashing = BaseBattleCollisionFilter::chIsNotDashing(currChd);
            bool currEffInAir = isEffInAir(currChd, currNotDashing);
            bool oldNextNotDashing = BaseBattleCollisionFilter::chIsNotDashing(*nextChd);
            bool oldNextEffInAir = isEffInAir(*nextChd, oldNextNotDashing);
            //bool isProactivelyJumping = proactiveJumpingSet.count(nextChd->ch_state());

            bool cvOnWall = false, cvSupported = false, cvInAir = true, inJumpStartupOrJustEnded = false; 
            CharacterBase::EGroundState cvGroundState = CharacterBase::EGroundState::InAir;
            InputInducedMotion* inputInducedMotion = transientUdToInputInducedMotion.at(ud);
            uint64_t closestOffenderUd = 0;
            int closestOffenderBulletTeamId = 0;
            float closestOffenderScore = FLT_MAX;
            Vec3 closestOffenderPosDiff = Vec3::sZero();

            const bool currIsFlying = (currChd.omit_gravity() || cc->omit_gravity());

            Quat nextChdQ;
            Vec3 nextChdFacing;
            stepSingleChdState(currRdfId, currRdf, nextRdf, stepResult, dt, ud, UDT_PLAYER, cc, chOverride, single, currChd, currIsFlying, nextChd, groundBodyIsChCollider, isDead, cvOnWall, cvSupported, cvInAir, inJumpStartupOrJustEnded, cvGroundState, inputInducedMotion, closestOffenderUd, closestOffenderBulletTeamId, closestOffenderScore, closestOffenderPosDiff, nextChdQ, nextChdFacing);

            postStepSingleChdStateCorrection(currRdfId, UDT_PLAYER, ud, single, currChd, currIsFlying, nextChd, nextChdQ, nextChdFacing, cc, chOverride, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, inputInducedMotion, stepResult);

            if (isDead) {
                if (CharacterState::Dying != nextChd->ch_state()) {
                    if (transitToDying(currRdfId, currPlayer, cvInAir, nextPlayer)) {
                        nextPlayer->set_beaten_cnt(nextPlayer->beaten_cnt() + 1);
                        queueBeatsCntInc(*nextChd, ud);
                    }
                } else if (globalPrimitiveConsts->dying_frames_to_recover() < nextChd->frames_in_ch_state()) {
        #ifndef NDEBUG
                    std::ostringstream oss;
                    oss << "@currRdfId=" << currRdfId << ", player joinIndex=" << currPlayer.join_index() << " reviving to nextChd->position=(" << currPlayer.revival_x() << "," << currPlayer.revival_y() << "), orig next_ch_state=" << nextChd->ch_state() << ", orig next_frames_in_ch_state=" << nextChd->frames_in_ch_state();
                    Debug::Log(oss.str(), DColor::Orange);
        #endif
                    nextChd->set_hp(calcEffectiveMaxHp(cc, *nextChd));
                    nextChd->set_mp(cc->mp());
                    // Status effects end with the life that carried them; never revive while still paralyzed/frozen or under any other buff/debuff.
                    ClearBuffList(nextChd);
                    ClearDebuffList(nextChd);
                    if (cc->always_def1()) {
                        nextChd->set_remaining_def1_quota(cc->default_def1_quota());
                    }
                    nextChd->set_ch_state(CharacterState::Idle1);
                    nextChd->set_frames_in_ch_state(0);

                    nextChd->set_x(currPlayer.revival_x());
                    nextChd->set_y(currPlayer.revival_y());
                    nextChd->set_z(currPlayer.revival_z());

                    nextChd->set_q_x(currPlayer.revival_q_x());
                    nextChd->set_q_y(currPlayer.revival_q_y());
                    nextChd->set_q_z(currPlayer.revival_q_z());
                    nextChd->set_q_w(currPlayer.revival_q_w());

                    nextChd->set_aiming_q_x(0);
                    nextChd->set_aiming_q_y(0);
                    nextChd->set_aiming_q_z(0);
                    nextChd->set_aiming_q_w(1);

                    nextChd->set_new_birth_rdf_countdown(5);
                    nextChd->set_last_damaged_by_ud(0);
                    nextChd->set_vel_x(currChd.ground_vel_x());
                    nextChd->set_vel_y(currChd.ground_vel_y());
                    nextChd->set_vel_z(currChd.ground_vel_z());

                    nextChd->set_ground_vel_x(currChd.ground_vel_x());
                    nextChd->set_ground_vel_y(currChd.ground_vel_y());
                    nextChd->set_ground_vel_z(currChd.ground_vel_z());

                    nextChd->set_ground_norm_x(currChd.ground_norm_x());
                    nextChd->set_ground_norm_y(currChd.ground_norm_y());
                    nextChd->set_ground_norm_z(currChd.ground_norm_z());

                    bool ivOverriddenByBattleSpecificConfigs = false; 
                    auto* ccOverride = getChOverride(ud);
                    // Picked-up adhoc inventory (Bomb/FreezerBomb) is run-scoped progress: rebuild the configured
                    // slots/magazines/gauges as before, then put the adhoc stacks back so death does not erase them.
                    refillInventoryFromConfigPreservingAdhoc(cc, nextChd, ccOverride);
                    fillKinematicKnobsFromConfig(cc, nextChd);
                    // A run-scoped "super charge +1" seed survives death/revive: the inventory refill above
                    // resets the gauge, so re-apply the purchased start bonus from the surviving attr state.
                    if (0 != (nextChd->attr_powerup_state() & ATTR_POWERUP_SUPER_CHARGE_PLUS1) && nextChd->has_super_atk_gauge()) {
                        const InventorySlotConfig* sg = resolveSuperAtkGaugeConfig(cc, nextChd->skill_tree_state());
                        const int cap = (nullptr == sg ? 0 : sg->quota());
                        const int cur = nextChd->super_atk_gauge().quota();
                        if (cur < cap) nextChd->mutable_super_atk_gauge()->set_quota(cur + 1);
                    }
                }
            }
        }, 0);
        postPhysicsUpdateMTBarrier1->AddJob(handle);
    }

    for (int i = 0; i < currRdf->npc_count(); i++) {
        if (globalPrimitiveConsts->terminating_character_id() == currRdf->npcs(i).id()) break;
        auto handle = createGuardedJob(jobSys, "npc-post-physics-update", JPH::Color::sBlack, [currRdfId, i, currRdf, nextRdf, this, dt, stepResult]() {
            const NpcCharacterDownsync& currNpc = currRdf->npcs(i);
            NpcCharacterDownsync* nextNpc = nextRdf->mutable_npcs(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadNpcs", hence the indices of "currRdf->npcs" and "nextRdf->npcs" are FULLY ALIGNED.

            const CharacterDownsync& currChd = currNpc.chd();
            auto nextChd = nextNpc->mutable_chd();
            auto ud = calcUserData(currNpc);

            JPH_ASSERT(transientUdToChCollider.count(ud));
            const CharacterConfig* cc = getCc(currChd.species_id());
            const CharacterBattleSpecificConfig* chOverride = getChOverride(ud);
            bool groundBodyIsChCollider = false, isDead = false; 
            CH_COLLIDER_T* single = transientUdToChCollider.at(ud);
            const BodyID& selfNpcBodyID = single->GetBodyID();

            bool currNotDashing = BaseBattleCollisionFilter::chIsNotDashing(currChd);
            bool currEffInAir = isEffInAir(currChd, currNotDashing);
            bool oldNextNotDashing = BaseBattleCollisionFilter::chIsNotDashing(*nextChd);
            bool oldNextEffInAir = isEffInAir(*nextChd, oldNextNotDashing);

            bool cvOnWall = false, cvSupported = false, cvInAir = true, inJumpStartupOrJustEnded = false; 
            CharacterBase::EGroundState cvGroundState = CharacterBase::EGroundState::InAir;
            InputInducedMotion* inputInducedMotion = transientUdToInputInducedMotion.at(ud);
            uint64_t closestOffenderUd = 0;
            int closestOffenderBulletTeamId = 0;
            float closestOffenderScore = FLT_MAX;
            Vec3 closestOffenderPosDiff = Vec3::sZero();

            const bool currIsFlying = (currChd.omit_gravity() || cc->omit_gravity());

            Quat nextChdQ;
            Vec3 nextChdFacing;
            stepSingleChdState(currRdfId, currRdf, nextRdf, stepResult, dt, ud, UDT_NPC, cc, chOverride, single, currChd, currIsFlying, nextChd, groundBodyIsChCollider, isDead, cvOnWall, cvSupported, cvInAir, inJumpStartupOrJustEnded, cvGroundState, inputInducedMotion, closestOffenderUd, closestOffenderBulletTeamId, closestOffenderScore, closestOffenderPosDiff, nextChdQ, nextChdFacing);

            postStepSingleChdStateCorrection(currRdfId, UDT_NPC, ud, single, currChd, currIsFlying, nextChd, nextChdQ, nextChdFacing, cc, chOverride, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, inputInducedMotion, stepResult);

            if (isDead) {
                if (CharacterState::Dying != nextChd->ch_state()) {
                    if (transitToDying(currRdfId, currNpc, cvInAir, nextNpc)) {
                        queueBeatsCntInc(*nextChd, ud);
                        /*
                        Drops are intentionally spawned from this parallel NPC job (as before 3cad0f41). The pickable
                        top-level array is preallocated and the spawner claims each slot with atomic count/ID counters,
                        so the writes are disjoint; job completion order may reorder pickables/IDs, which is accepted
                        out-of-order rollback behavior.
                        */
                        const uint32_t dropPkt = calcDeterministicExhaustedDropPkt(ud, currChd.species_id(), currRdfId);
                        if (globalPrimitiveConsts->pkts().none() != dropPkt) {
                            const Vec3 dropPos(currChd.x(), currChd.y() + cc->capsule_half_height(), currChd.z());
                            const Vec3 dropVel(0, globalPrimitiveConsts->default_pickable_rising_vel_y(), 0); // TODO
                            addNewPickableToNextFrame(currRdfId, nextRdf, dropPkt, dropPos, dropVel, 1 /* TODO quota */, globalPrimitiveConsts->default_pickable_lifetime_rdf_cnt());
                        }
                    }
                }
            } else {
                if (0 != closestOffenderUd) {
                    nextNpc->set_to_revenge_ud(closestOffenderUd);
                    nextNpc->set_revenge_rdf_countdown(globalPrimitiveConsts->default_revenge_rdf_countdown());
                /*
#ifndef  NDEBUG
                    std::ostringstream oss;
                    oss << "@currRdfId=" << currRdfId << ", NPC id=" << currNpc.id() << " updated to_revenge_ud=" << closestOffenderUd << ".";
                    Debug::Log(oss.str(), DColor::Yellow);
#endif // ! NDEBUG
                */
                }

                if (!noOpSet.count(nextChd->ch_state()) || BlownUp1 == nextChd->ch_state()) {
                    bool notTurningAround = (currChd.q_x() == nextChd->q_x() && currChd.q_y() == nextChd->q_y() && currChd.q_z() == nextChd->q_z() && currChd.q_w() == nextChd->q_w());
                    if (cc->has_vision_reaction() && notTurningAround && (0 == (cc->vision_search_interval_pow2_minus_1() & currChd.frames_in_ch_state()))) {
                        auto npcReactionIt = globalNpcReactionMap.find(cc->species_id());
                        BaseNpcReaction* npcReaction = (globalNpcReactionMap.end() == npcReactionIt ? nullptr : npcReactionIt->second);
#ifndef NDEBUG
                        if (nullptr == npcReaction) {
                            std::ostringstream oss;
                            oss << "@currRdfId=" << currRdfId << ", NPC id=" << currNpc.id() << " species_id=" << cc->species_id() << " has_vision_reaction but no BaseNpcReaction registered, skipping vision reaction.";
                            Debug::Log(oss.str(), DColor::Red);
                        }
#endif
                        if (nullptr != npcReaction) {
                            NpcGoal currNpcGoal = currNpc.goal_as_npc();
                            uint64_t currNpcCachedCueCmd = currNpc.cached_cue_cmd();
                            NpcGoal newGoal = currNpcGoal;
                            uint64_t newCmd = 0;
                            const MassProperties massProps = single->GetShape()->GetMassProperties();

                            int newLastFledRdfId = nextNpc->last_fled_rdf_id();
                            if (0 >= newLastFledRdfId) {
                                // [WARNING] To workaround the edge case when an NPC is born right at a "movement blocker".
                                newLastFledRdfId = INT_MIN;
                            }
                            Vec3 mvIntentionNorm = antiGravityNorm;
                            if (currIsFlying) {
                                if (!inputInducedMotion->velCOM.IsNearZero()) {
                                    mvIntentionNorm = inputInducedMotion->velCOM.Normalized();
                                } else {
                                    mvIntentionNorm = nextChdFacing;
                                }
                            }
                            const uint64_t prevLockingOnUd = currChd.locking_on_ud();
                            npcReaction->postStepDeriveNpcVisionReaction(currRdfId, mvIntentionNorm, antiGravityNorm, gravityMagnitude, transientUdToCurrBl, biNoLock, narrowPhaseQueryNoLock, this, defaultBplf, defaultOlf, nextNpc, single, selfNpcBodyID, ud, currNpcGoal, currNpcCachedCueCmd, currChd, massProps, nextChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, newGoal, newCmd, newLastFledRdfId);
                            if (nextChd->locking_on_ud() != prevLockingOnUd) {
                                // Timestamp the reaction layer's target switch; "applyLockChangeGrace" holds it for
                                // a short window. Stored in the RDF so it rolls back and copies with the NPC.
                                nextNpc->set_last_lock_changed_rdf_id(currRdfId);
                            }
                            nextNpc->set_goal_as_npc(newGoal);
                            nextNpc->set_cached_cue_cmd(newCmd);
                            nextNpc->set_last_fled_rdf_id(newLastFledRdfId);
                            if (0 != nextNpc->to_revenge_ud() && 0 == nextChd->locking_on_ud()) {
                                // i.e. "shouldHunt" was set to false in "postStepDeriveNpcVisionReaction"
                                nextNpc->set_to_revenge_ud(0);
                                nextNpc->set_revenge_rdf_countdown(0);
                            }
                            // A species reaction that just committed to countering a hostile bullet can name the
                            // bullet's offender as the revenge target. Applied after the clear above so the fresh
                            // request survives the frame the base pass ran without a target; next frame's base pass
                            // re-acquires the offender from "to_revenge_ud" even when it is out of the vision cone.
                            const NpcVisionBulletResult* postStepVisionBulletResult = mutableNpcVisionBulletResult(ud);
                            if (nullptr != postStepVisionBulletResult && 0 != postStepVisionBulletResult->counterRevengeOppoUd) {
                                nextNpc->set_to_revenge_ud(postStepVisionBulletResult->counterRevengeOppoUd);
                                nextNpc->set_revenge_rdf_countdown(globalPrimitiveConsts->default_revenge_rdf_countdown());
                            }
                        }
                    }
                }
            }
        }, 0);
        postPhysicsUpdateMTBarrier1->AddJob(handle);
    }

    jobSys->WaitForJobs(postPhysicsUpdateMTBarrier1);
    jobSys->DestroyBarrier(postPhysicsUpdateMTBarrier1);

    /*
    The "blVerdictUds" array/count pattern with a reusable member buffer: jobs append one request per qualifying melee
    bullet, and the single-threaded tail after "postPhysicsUpdateMTBarrier2" visits each request once, applying it
    only when the offender still has the same active skill/hit and is not in "nonAttackingSet". Only this per-step atomic
    count is on the stack; the request buffer is sized in "ResetStartRdf".
    */
    const int pendingMeleeSelfStunCapacity = static_cast<int>(pendingMeleeSelfStuns.size());
    std::atomic<int> pendingMeleeSelfStunCnt{0};

    JobSystem::Barrier* postPhysicsUpdateMTBarrier2 = jobSys->CreateBarrier();
    for (int i = 0; i < currRdf->bullet_count(); i++) { 
        if (globalPrimitiveConsts->terminating_bullet_id() == currRdf->bullets(i).id()) break;
        auto handle = createGuardedJob(jobSys, "bullet-post-physics-update", JPH::Color::sBlack, [currRdfId, i, currRdf, nextRdf, this, dt, &pendingMeleeSelfStunCnt, pendingMeleeSelfStunCapacity]() {
            const Bullet& currBl = currRdf->bullets(i);
            Bullet* nextBl = nextRdf->mutable_bullets(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadBullets", hence the indices of "currRdf->bullets" and "nextRdf->bullets" are FULLY ALIGNED.

            const Skill* lhsSkill = nullptr;
            const BulletConfig* lhsBlConfig = nullptr;
            FindBulletConfig(currBl.skill_id(), currBl.active_skill_hit(), lhsSkill, lhsBlConfig, globalConfigConsts->skill_configs());

            JPH_ASSERT(nullptr != lhsSkill);
            JPH_ASSERT(nullptr != lhsBlConfig);

            if (BulletType::Summon == lhsBlConfig->b_type()) {
                if (BulletState::Active == currBl.bl_state() && 0 == currBl.frames_in_bl_state()) {
                    if (globalPrimitiveConsts->ch_species().none() != lhsBlConfig->summonee_species_id()) {
                        summonNpc(currRdfId, currBl, lhsBlConfig->summonee_species_id(), lhsBlConfig->vanishing_anim_rdf_cnt(), nextRdf, currRdf->npc_count());
                    }

                    // Vanish once active
                    nextBl->set_bl_state(BulletState::Vanishing);
                    nextBl->set_frames_in_bl_state(0);
                }

                // Summon is a special type of bullet that has its own handling all wrapped up
                return;
            }

            auto ud = calcUserData(currBl);
            bool shouldVanish = false;
            bool groundImpactEmit = false;
            Vec3 vanishingPos(nextBl->x(), nextBl->y(), nextBl->z());
            Vec3 vanishingPosAdds(0, 0, 0);
            int vanishingPosAddsCnt = 0;

            bool hitOnCharacter = false;
            bool hitOnHarderBullet = false;
            bool hitOnHopperVictim = false;
            uint64_t hopperHitVictimUd = 0;
            constexpr int32_t cMaxGaugeVictimCnt = 64;
            uint64_t gaugeVictimUds[cMaxGaugeVictimCnt];
            int32_t gaugeVictimCnt = 0;
            constexpr float cGroundWaveMinSupportNy = 0.5f;
            // Jolt's GroundWave is a sensor: keep a tiny overlap so the next step still reports the contact.
            constexpr float cGroundWaveSupportOverlap = 0.005f;
            bool groundWaveHasSupport = false;
            float groundWaveSupportNy = -1.0f;
            Vec3 groundWaveSupportNormal = Vec3::sZero();
            float groundWaveSupportPenetration = 0.0f;
            uint64_t groundWaveSupportUd = 0;

            uint64_t offenderUd = currBl.offender_ud();
            uint64_t offenderUdt = getUDT(offenderUd);
            bool hitFromCharacter = (UDT_PLAYER == offenderUdt || UDT_NPC == offenderUdt);
            CharacterDownsync* offenderNextChd = nullptr;
            bool qualifiesMeleeSelfStun = false;
            if (hitFromCharacter) {
                offenderNextChd = mutableNextChdFromUd(offenderUd);
                if (Melee == lhsBlConfig->b_type() && nullptr != nextBl && Hit != nextBl->bl_state() && Vanishing != nextBl->bl_state()) {
                    if (nullptr == offenderNextChd) {
                        shouldVanish = true;
                    } else {
                        if (offenderNextChd->active_skill_id() != currBl.skill_id() 
                        || (offenderNextChd->active_skill_hit() != currBl.active_skill_hit() && !lhsBlConfig->emission_induced())) {
                            shouldVanish = true;
                        }
                    }
                }
            }
            if (hitFromCharacter && nullptr != offenderNextChd
                && MultiHitType::FromGroundImpact == lhsBlConfig->mh_type()
                && BulletState::Active == currBl.bl_state()
                && offenderNextChd->active_skill_id() == currBl.skill_id()
                && offenderNextChd->active_skill_hit() == currBl.active_skill_hit()
                && offenderNextChd->frames_in_ch_state() >= globalPrimitiveConsts->magic_rdf_cnt_infinite()) {
                const CharacterDownsync* currOffenderChd = immutableCurrChdPtrFromUd(offenderUd);
                // A landing always retires hit 1. A character-top landing still stamps the cooldown, but must not
                // emit the next hit.
                if (nullptr != currOffenderChd && currOffenderChd->frames_in_ch_state() < globalPrimitiveConsts->magic_rdf_cnt_infinite()) {
                    shouldVanish = true;
                    if (!isCharacterGroundUd(offenderNextChd->ground_ud())) groundImpactEmit = true;
                }
            }

            const bool isVisionSeekStarter = (MultiHitType::FromVisionSeekOrDefault == lhsBlConfig->mh_type() && BulletState::StartUp == currBl.bl_state());
            // The seeker picks and locks its target point once; its renderer is disabled on the client.
            if (isVisionSeekStarter && 0 == currBl.frames_in_bl_state()) {
                BodyID noBulletBodyID; // The wind-up has no Jolt body, i.e. nothing to exclude from its own vision.
                /*
                The seek rectangle is anchored at the reference emit point (caster + hitbox offset at capsule-center
                height), not at the locked target point above a head; this keeps the vision geometry identical to
                DelayNoMoreUnity's "ThunderBoltStarterHit" while the seeker itself stays invisible on the client.
                */
                float seekAnchorX = currBl.x();
                float seekAnchorY = currBl.y();
                float facingSign = 1.0f;
                if (nullptr != offenderNextChd) {
                    const CharacterConfig* selfCc = getCc(offenderNextChd->species_id());
                    const Quat selfQ(offenderNextChd->q_x(), offenderNextChd->q_y(), offenderNextChd->q_z(), offenderNextChd->q_w());
                    facingSign = (0.0f < (selfQ * cXAxis).GetX() ? 1.0f : -1.0f);
                    seekAnchorX = offenderNextChd->x() + facingSign * lhsBlConfig->hitbox_offset_x();
                    seekAnchorY = offenderNextChd->y() + selfCc->capsule_half_height() + lhsBlConfig->hitbox_offset_y();
                }
                const Vec3 selfBlPos(seekAnchorX, seekAnchorY, currBl.z());
                const uint64_t visionTargetUd = searchBulletTargetInVision(currBl, lhsBlConfig, currBl.target_ud(), true, selfBlPos, offenderUd, noBulletBodyID);
                nextBl->set_target_ud(visionTargetUd);
                const CharacterDownsync* targetChd = (0 != visionTargetUd ? mutableNextChdFromUd(visionTargetUd) : nullptr);
                if (nullptr != targetChd) {
                    // With an opponent in bullet vision the wind-up hovers over that opponent's x with no x-offset.
                    const CharacterConfig* targetCc = getCc(targetChd->species_id());
                    const float windupX = targetChd->x();
                    const float windupY = targetChd->y() + 2.0f * targetCc->capsule_half_height() + lhsBlConfig->hitbox_offset_y();
                    nextBl->set_x(windupX);
                    nextBl->set_y(windupY);
                    nextBl->set_originated_x(windupX);
                    nextBl->set_originated_y(windupY);
                } else if (nullptr != offenderNextChd) {
                    const CharacterConfig* selfCc = getCc(offenderNextChd->species_id());
                    const float windupX = offenderNextChd->x() + facingSign * lhsBlConfig->hitbox_offset_x();
                    const float windupY = offenderNextChd->y() + 2.0f * selfCc->capsule_half_height() + lhsBlConfig->hitbox_offset_y();
                    nextBl->set_x(windupX);
                    nextBl->set_y(windupY);
                    nextBl->set_originated_x(windupX);
                    nextBl->set_originated_y(windupY);
                }
            }

            /*
            [REMINDER] "elapse1RdfForRdf" above has already turned a startup-ending bullet into "Active(0)" in
            "nextRdf", while its collider is only re-anchored one step later in "batchPutIntoPhySysFromCache". Apply the
            same carried muzzle pose to this nextRdf bullet now, so the first Active frame (the first frame the
            animator shows for a sprite with no StartUp clip) already matches where the hitbox becomes active.
            */
            if (BulletState::StartUp == currBl.bl_state()
                && BulletState::Active == nextBl->bl_state()
                && 0 == nextBl->frames_in_bl_state()
                && true == lhsBlConfig->startup_carries_hitbox_offset()
                && nullptr != offenderNextChd) {
                Vec3 carriedPos(nextBl->x(), nextBl->y(), nextBl->z());
                Quat carriedRot(nextBl->q_x(), nextBl->q_y(), nextBl->q_z(), nextBl->q_w());
                calcStartupCarryBulletPose(*offenderNextChd, lhsSkill, lhsBlConfig, carriedPos, carriedRot);
                nextBl->set_x(carriedPos.GetX());
                nextBl->set_y(carriedPos.GetY());
                nextBl->set_q_x(carriedRot.GetX());
                nextBl->set_q_y(carriedRot.GetY());
                nextBl->set_q_z(carriedRot.GetZ());
                nextBl->set_q_w(carriedRot.GetW());
            }

            auto itCollisionHolder = transientUdToCollisionUdHolder.find(ud);
            if (itCollisionHolder != transientUdToCollisionUdHolder.end()) {
                CollisionUdHolder_ThreadSafe* holder = itCollisionHolder->second;
                uint64_t udRhs;
                ContactPoints contactPointsLhs;
                Vec3 worldSpaceNormIntoPeer;
                BodyID peerBodyID; 
                SubShapeID peerSubShapeID;
                SubShapeID selfSubShapeID;
                int holderCnt = holder->GetCnt_Realtime();
                for (int j = 0; j < holderCnt; ++j) {
                    if (!holder->GetUd_NotThreadSafe(j, udRhs, contactPointsLhs, worldSpaceNormIntoPeer, peerBodyID, peerSubShapeID, selfSubShapeID)) continue;
                    uint64_t udtRhs = getUDT(udRhs);
                    const bool hitCharacterThisRecord = (UDT_PLAYER == udtRhs || UDT_NPC == udtRhs);
                    hitOnCharacter = hitOnCharacter || hitCharacterThisRecord;
                    if (hitCharacterThisRecord && lhsBlConfig->hopper_missile() && lhsBlConfig->remains_upon_hit() && 0 < lhsBlConfig->repeat_quota()) {
                        // The current-frame records only: the victim's next-frame record for this very rdf may
                        // already have been added by the parallel character job, which must not mask this hit.
                        const CharacterDownsync* victimCurrChd = immutableCurrChdPtrFromUd(udRhs);
                        bool victimImmuneToThisBullet = false;
                        if (nullptr != victimCurrChd) {
                            for (int k = 0; k < victimCurrChd->bir_count(); ++k) {
                                if (victimCurrChd->bullet_immune_records(k).bullet_id() == currBl.id()) { victimImmuneToThisBullet = true; break; }
                            }
                        }
                        if (!victimImmuneToThisBullet) {
                            hitOnHopperVictim = true;
                            hopperHitVictimUd = udRhs;
                        }
                    }

                    switch (udtRhs) {
                    case UDT_PLAYER:
                    case UDT_NPC:
                    case UDT_TRAP:
                    case UDT_OBSTACLE:
                    case UDT_TRIGGER:
                        switch (lhsBlConfig->b_type()) {
                        case BulletType::Melee:
                            if (!lhsBlConfig->remains_upon_hit()) {
                                shouldVanish = true;
                            }

                            if (0 < lhsBlConfig->melee_hit_self_stun_frames() && nullptr != offenderNextChd && (hitCharacterThisRecord || UDT_TRAP == udtRhs)) {
                                // [REMINDER] Multiple melee bullets for one offender can run concurrently in this barrier.
                                // Defer the cross-character write; the post-barrier pass visits each request once.
                                qualifiesMeleeSelfStun = true;
                            }
                            break;
                        case BulletType::MechanicalBouncerSpherical:
                            if (UDT_OBSTACLE == udtRhs || UDT_TRAP == udtRhs) {
                                // Terrain does not undo an earlier character hit in the same step.
                            } else if (!lhsBlConfig->remains_upon_hit()) {
                                shouldVanish = true;
                            }
                            break;
                        case BulletType::MechanicalCartridge: 
                            if (!lhsBlConfig->remains_upon_hit()) {
                                shouldVanish = true;
                            }
                            break;
                        case BulletType::MagicalFireball:
                            if (!lhsBlConfig->remains_upon_hit()) {
                                shouldVanish = true;
                            }
                            break;
                        case BulletType::GroundWave:
                            if (hitCharacterThisRecord && !lhsBlConfig->remains_upon_hit()) {
                                shouldVanish = true;
                            }
                            if (hitCharacterThisRecord || UDT_OBSTACLE == udtRhs || UDT_TRAP == udtRhs) {
                                const Vec3 supportOutward = -worldSpaceNormIntoPeer;
                                const float penetrationDepth = holder->GetPenetrationDepth_NotThreadSafe(j);
                                if (supportOutward.GetY() >= cGroundWaveMinSupportNy) {
                                    // Pick by a total order, not holder traversal: equal-Y supports on opposing slopes
                                    // otherwise flip vel_y and ground_ud with job completion order.
                                    bool betterSupport = !groundWaveHasSupport || supportOutward.GetY() > groundWaveSupportNy;
                                    if (groundWaveHasSupport && supportOutward.GetY() == groundWaveSupportNy) {
                                        if (supportOutward.GetX() != groundWaveSupportNormal.GetX()) {
                                            betterSupport = supportOutward.GetX() < groundWaveSupportNormal.GetX();
                                        } else if (supportOutward.GetZ() != groundWaveSupportNormal.GetZ()) {
                                            betterSupport = supportOutward.GetZ() < groundWaveSupportNormal.GetZ();
                                        } else if (udRhs != groundWaveSupportUd) {
                                            betterSupport = udRhs < groundWaveSupportUd;
                                        } else {
                                            betterSupport = penetrationDepth > groundWaveSupportPenetration;
                                        }
                                    }
                                    if (betterSupport) {
                                        groundWaveHasSupport = true;
                                        groundWaveSupportNy = supportOutward.GetY();
                                        groundWaveSupportNormal = supportOutward;
                                        groundWaveSupportPenetration = penetrationDepth;
                                        groundWaveSupportUd = udRhs;
                                    }
                                } else {
                                    shouldVanish = true;
                                }
                            }
                            break;
                        default:
                            break;
                        }

                        if (hitCharacterThisRecord && hitFromCharacter) {
                            bool alreadySeen = false;
                            for (int32_t k = 0; k < gaugeVictimCnt; ++k) {
                                if (gaugeVictimUds[k] == udRhs) { alreadySeen = true; break; }
                            }
                            if (!alreadySeen && gaugeVictimCnt < cMaxGaugeVictimCnt) {
                                gaugeVictimUds[gaugeVictimCnt++] = udRhs;
                            }
                        } else if (UDT_TRIGGER == udtRhs) {
                            // [REMINDER] "BaseBattle::validateLhsBulletContact" has helped filter out unnecessary collisions.
                            if (UDT_PLAYER != offenderUdt) {
                                break;
                            }
                            auto itCurrTrigger = transientUdToCurrTrigger.find(udRhs);
                            if (itCurrTrigger == transientUdToCurrTrigger.end()) {
                                break;
                            }
                            const Trigger* rhsCurrTr = itCurrTrigger->second;
                            if (globalPrimitiveConsts->trts().by_attack() != rhsCurrTr->trt()) {
                                break;
                            }
                            auto itNextTrigger = transientUdToNextTrigger.find(udRhs);
                            if (itNextTrigger == transientUdToNextTrigger.end()) {
                                break;
                            }
                            Trigger* rhsNextTr = itNextTrigger->second;
                            rhsNextTr->set_main_cycle_mask_to_fulfill(0);
#ifndef NDEBUG
                            std::ostringstream oss;
                            oss << "@currRdfId=" << currRdfId << ", bullet ud=" << ud << ", offenderUd=" << currBl.offender_ud() << " pre-fulfilled by_attack trigger id=" << rhsCurrTr->id() << std::endl;
                            Debug::Log(oss.str(), DColor::Orange);
#endif
                        }
                        break;
                    case UDT_BL: {
                        auto itCurrBl = transientUdToCurrBl.find(udRhs);
                        if (itCurrBl == transientUdToCurrBl.end()) {
                            break;
                        }
                        const Bullet* rhsCurrBl = itCurrBl->second;
                        const Skill* rhsSkill = nullptr;
                        const BulletConfig* rhsBlConfig = nullptr;
                        FindBulletConfig(rhsCurrBl->skill_id(), rhsCurrBl->active_skill_hit(), rhsSkill, rhsBlConfig, globalConfigConsts->skill_configs());
                        if (rhsBlConfig->hardness() >= lhsBlConfig->hardness()) {
                            hitOnHarderBullet = true;
                            shouldVanish = true;
                        }
                        break;
                    }
                    default:
                        break;
                    }
                    if (shouldVanish) {
                        for (int k = 0; k < contactPointsLhs.size(); ++k) {
                            vanishingPosAdds += contactPointsLhs.at(k);
                            vanishingPosAddsCnt += 1;
                        }
                    }
                }
            }

            bool emitNextHitOnActualHit = false;
            if (MultiHitType::FromPrevHitActual == lhsBlConfig->mh_type() && (hitOnCharacter || hitOnHarderBullet)) {
                // "FromPrevHitActual" chains only when this hit spent itself on a contact (character or harder
                // bullet), not when its Active window simply ran out.
                shouldVanish = true;
                emitNextHitOnActualHit = true;
            }

            if (isVisionSeekStarter
                && BulletState::Active == nextBl->bl_state()
                && 0 == nextBl->frames_in_bl_state()
                && !shouldVanish) {
                // The seek wind-up never deals damage itself: on its first Active frame it silently retires
                // and emits the next hit, positioned by the target_ud/target position it just resolved.
                addNewCharacterBulletToNextFrame(currRdfId, nullptr, Vec3::sZero(), nullptr, false, false, lhsSkill, currBl.active_skill_hit() + 1, currBl.skill_id(), nextRdf, nextBl, lhsBlConfig, currBl.offender_ud(), currBl.team_id());
                nextBl->set_bl_state(BulletState::Vanishing);
                nextBl->set_frames_in_bl_state(lhsBlConfig->vanishing_anim_rdf_cnt());
                nextBl->set_vel_x(0);
                nextBl->set_vel_y(0);
                nextBl->set_vel_z(0);
                return;
            }

            if (hitFromCharacter && transientOffenderUdToSuperAtkGaugeInc.count(offenderUd)) {
                for (int32_t k = 0; k < gaugeVictimCnt; ++k) {
                    const uint64_t victimUd = gaugeVictimUds[k];
                    // A compound victim can produce one manifold per part. Credit gauge once per victim per bullet.
                    int effPerHitGaugeInc = (1.0f - lhsBlConfig->gauge_inc_reduction_ratio()) * globalPrimitiveConsts->default_gauge_inc_by_hit();
                    if (0 < effPerHitGaugeInc) {
                        transientOffenderUdToSuperAtkGaugeInc[offenderUd] += effPerHitGaugeInc;
                    }
                    const CharacterDownsync& victimCurrChd = immutableCurrChdFromUd(victimUd);
                    const CharacterDownsync* victimNextChd = mutableNextChdFromUd(victimUd);
                    if (0 < victimCurrChd.hp() && 0 >= victimNextChd->hp()) {
                        const CharacterConfig* victimCurrCc = getCc(victimNextChd->species_id());
                        int effGaugeInc = (1.0f - lhsBlConfig->gauge_inc_reduction_ratio()) * victimCurrCc->gauge_inc_when_exhausted();
                        transientOffenderUdToSuperAtkGaugeInc[offenderUd] += effGaugeInc;
                    }
                }
            }

            auto itBodyID = transientUdToBodyID.find(ud);
            if (itBodyID != transientUdToBodyID.end()) {
                const BodyID bodyID = *(itBodyID->second);
                RVec3 newPos;
                Quat newRotFromPhySys;
                biNoLock->GetPositionAndRotation(bodyID, newPos, newRotFromPhySys);
                Vec3 newVel(currBl.vel_x(), currBl.vel_y(), currBl.vel_z());
                Vec3 newVelFromPhySys = biNoLock->GetLinearVelocity(bodyID);
                const bool currAirLinearDamped = isAirLinearDampingApplicable(lhsBlConfig);

                if (MultiHitType::FromPrevHitActualOrActiveTimeUp == lhsBlConfig->mh_type() || currAirLinearDamped) {
                    newVel.SetX(newVelFromPhySys.GetX());
                }
                if (lhsBlConfig->has_gravity_factor() || currAirLinearDamped) {
                    newVel.SetY(newVelFromPhySys.GetY());
                }

                nextBl->set_x(newPos.GetX());
                nextBl->set_y(newPos.GetY());
                nextBl->set_z(0);

                clampRotatedXAxisToXOYPlane(newRotFromPhySys);
                nextBl->set_q_x(newRotFromPhySys.GetX());
                nextBl->set_q_y(newRotFromPhySys.GetY());
                nextBl->set_q_z(newRotFromPhySys.GetZ());
                nextBl->set_q_w(newRotFromPhySys.GetW());
                nextBl->set_vel_x(IsLengthNearZero(newVel.GetX() * dt) ? 0 : newVel.GetX());
                nextBl->set_vel_y(IsLengthNearZero(newVel.GetY() * dt) ? 0 : newVel.GetY());
                nextBl->set_vel_z(0);
            }

            if (BulletType::GroundWave == lhsBlConfig->b_type()
                && BulletState::Active == currBl.bl_state()
                && BulletState::Active == nextBl->bl_state()) {
                if (shouldVanish) {
                    // A blocking contact or an expired active phase already decided the outcome.
                } else if (!groundWaveHasSupport) {
                    // Before the first support is acquired the wave is still falling under gravity.
                    if (0 != currBl.ground_ud()) shouldVanish = true;
                } else {
                    nextBl->set_ground_ud(groundWaveSupportUd);
                    const Vec3 n = groundWaveSupportNormal;
                    const Vec3 center(nextBl->x(), nextBl->y(), nextBl->z());
                    // Jolt reports the pre-step penetration; keep the new tangential position but restore the normal coordinate to the pre-step contact plane plus its depth.
                    const Vec3 preStepCenter(currBl.x(), currBl.y(), currBl.z());
                    const Vec3 planeCenter = preStepCenter + n * std::max(0.0f, groundWaveSupportPenetration);
                    const Vec3 snappedCenter = center + n * (n.Dot(planeCenter) - n.Dot(center) - cGroundWaveSupportOverlap);
                    nextBl->set_x(snappedCenter.GetX());
                    nextBl->set_y(snappedCenter.GetY());

                    const float speed = lhsBlConfig->speed();
                    const float dirX = (0 <= nextBl->vel_x() ? 1.0f : -1.0f);
                    nextBl->set_vel_x(dirX * speed * n.GetY());
                    nextBl->set_vel_y(dirX * speed * (-n.GetX()));
                }
            }

            /*
            A straight-line Hopper (no positive MissileAngularSpeed) has no in-flight target bookkeeping: it aims
            once when a hop begins and re-aims only on its next character hit. Tracking missiles (DefenseTower1 /
            BlackShooter2Cannon) keep MissileAngularSpeed > 0 and take the separate "stepHopperMissileHoming" path.
            */
            const bool straightLineHopper = lhsBlConfig->hopper_missile()
                && lhsBlConfig->remains_upon_hit()
                && 0 < lhsBlConfig->repeat_quota()
                && !isHopperMissileHomingSteerable(lhsBlConfig)
                && isBulletVisionConfigured(lhsBlConfig);
            bool hopperHoppedThisStep = false;
            if (BulletState::Active == nextBl->bl_state()
                && lhsBlConfig->hopper_missile()
                && lhsBlConfig->remains_upon_hit()
                && 0 < lhsBlConfig->repeat_quota()
                && (hitOnHopperVictim || hitOnHarderBullet)) {
                if (hitOnHopperVictim) {
                    /*
                    A Hopper that lands on a non-immune character stops at the hit pose, spends one hop of its
                    "repeat_quota" and immediately acquires the closest other target in its bullet vision. The just-hit
                    victim is explicitly excluded (its immune record is committed by the character job in this same
                    rdf); with no next target the Hopper vanishes instead of lingering on the old victim.
                    */
                    nextBl->set_originated_x(nextBl->x());
                    nextBl->set_originated_y(nextBl->y());
                    const int oldQuota = nextBl->repeat_quota_left();
                    const int newQuota = (0 < oldQuota ? oldQuota - 1 : 0);
                    nextBl->set_repeat_quota_left(newQuota);
                    const uint64_t excludedVictimUd = (0 != hopperHitVictimUd ? hopperHitVictimUd : currBl.target_ud());
                    uint64_t nextTargetUd = 0;
                    if (0 < newQuota) {
                        BodyID selfBlBodyID;
                        auto itBodyIDForVision = transientUdToBodyID.find(ud);
                        if (itBodyIDForVision != transientUdToBodyID.end()) selfBlBodyID = *(itBodyIDForVision->second);
                        const Vec3 hopPos(nextBl->x(), nextBl->y(), nextBl->z());
                        nextTargetUd = searchBulletTargetInVision(currBl, lhsBlConfig, 0, true, hopPos, currBl.offender_ud(), selfBlBodyID, excludedVictimUd);
                    }
                    bool hopped = false;
                    if (0 != nextTargetUd) {
                        const RVec3 targetPos = getColliderPositionByUd(nextTargetUd, biNoLock);
                        if (!targetPos.IsNaN()) {
                            float dirX = static_cast<float>(targetPos.GetX() - nextBl->x());
                            float dirY = static_cast<float>(targetPos.GetY() - nextBl->y());
                            const float lenSq = dirX*dirX + dirY*dirY;
                            if (lenSq > 1e-8f) {
                                const float invLen = 1.0f / std::sqrt(lenSq);
                                dirX *= invLen;
                                dirY *= invLen;
                                const float speed = lhsBlConfig->speed();
                                nextBl->set_vel_x(speed * dirX);
                                nextBl->set_vel_y(speed * dirY);
                                nextBl->set_vel_z(0);
                                const Quat dirQ = Quat::sFromTo(Vec3::sAxisX(), Vec3(dirX, dirY, 0));
                                nextBl->set_q_x(dirQ.GetX());
                                nextBl->set_q_y(dirQ.GetY());
                                nextBl->set_q_z(dirQ.GetZ());
                                nextBl->set_q_w(dirQ.GetW());
                                // A straight-line Hopper keeps "target_ud" only as bookkeeping/trace visibility; it never
                                // steers toward it during flight.
                                nextBl->set_target_ud(nextTargetUd);
                                hopped = true;
                                hopperHoppedThisStep = true;
                            }
                        }
                    }
                    if (!hopped) {
                        nextBl->set_target_ud(0);
                        nextBl->set_vel_x(0);
                        nextBl->set_vel_y(0);
                        nextBl->set_vel_z(0);
                        shouldVanish = true;
                    }
                } else {
                    nextBl->set_target_ud(0);
                    shouldVanish = true;
                }
            }

            if (BulletState::Active == nextBl->bl_state()
                && 0 == nextBl->frames_in_bl_state()
                && !hopperHoppedThisStep
                && !shouldVanish
                && straightLineHopper) {
                /*
                The first turn of a straight-line Hopper starts at the position of the hit that emitted it. Its next
                victim was selected on that Hit; just launch toward it. The velocity and facing stay fixed until
                another character hit restarts the search above.
                */
                bool aimed = false;
                // The next victim was already selected on the previous actual Hit; do not search again here.
                const uint64_t targetUd = currBl.target_ud();
                if (0 != targetUd && isHopperMissileTargetEligible(targetUd, currBl.team_id())) {
                    const RVec3 targetPos = getColliderPositionByUd(targetUd, biNoLock);
                    if (!targetPos.IsNaN()) {
                        float dirX = static_cast<float>(targetPos.GetX() - nextBl->x());
                        float dirY = static_cast<float>(targetPos.GetY() - nextBl->y());
                        const float lenSq = dirX*dirX + dirY*dirY;
                        if (lenSq > 1e-8f) {
                            const float invLen = 1.0f / std::sqrt(lenSq);
                            dirX *= invLen;
                            dirY *= invLen;
                            const float speed = lhsBlConfig->speed();
                            nextBl->set_vel_x(speed * dirX);
                            nextBl->set_vel_y(speed * dirY);
                            nextBl->set_vel_z(0);
                            const Quat dirQ = Quat::sFromTo(Vec3::sAxisX(), Vec3(dirX, dirY, 0));
                            nextBl->set_q_x(dirQ.GetX());
                            nextBl->set_q_y(dirQ.GetY());
                            nextBl->set_q_z(dirQ.GetZ());
                            nextBl->set_q_w(dirQ.GetW());
                            nextBl->set_target_ud(targetUd);
                            aimed = true;
                        }
                    }
                }
                if (!aimed) {
                    nextBl->set_target_ud(0);
                    nextBl->set_vel_x(0);
                    nextBl->set_vel_y(0);
                    nextBl->set_vel_z(0);
                    shouldVanish = true;
                }
            }

            if (BulletState::Active == nextBl->bl_state() && !hopperHoppedThisStep) {
                // [REMINDER] Homing only applies to bullets having "BulletConfig.hopper_missile" & a positive "missile_angular_speed", see "isHopperMissileHomingSteerable".
                stepHopperMissileHoming(currRdfId, currBl, nextBl, lhsBlConfig, dt);
            }

            if (MultiHitType::FromPrevHitActualOrActiveTimeUp == lhsBlConfig->mh_type()) {
                bool shouldEmitCombo1 = (BulletState::Vanishing == nextBl->bl_state() && 0 == nextBl->frames_in_bl_state());
                bool shouldEmitCombo2 = (hitOnCharacter || hitOnHarderBullet);
                if (shouldEmitCombo1 || shouldEmitCombo2) {
                    shouldVanish = true;
                }
            }

            if (shouldVanish) {
                if (0 < vanishingPosAddsCnt) {
                    vanishingPos += (vanishingPosAdds / vanishingPosAddsCnt);
                }

                Quat blEffQ(nextBl->q_x(), nextBl->q_y(), nextBl->q_z(), nextBl->q_w());
                if (!lhsBlConfig->render_rotation_along_velocity()) {
                    Vec3 blFacing;
                    BaseBattleCollisionFilter::calcQFacing(*nextBl, blEffQ, blFacing);
                    blEffQ = (0 < blFacing.GetX() ? cIdentityQ : cTurnbackAroundYAxis);
                }

                nextBl->set_bl_state(BulletState::Vanishing);
                if (!lhsBlConfig->vanishing_inherits_frames_in_bl_state()) nextBl->set_frames_in_bl_state(0);
                nextBl->set_x(vanishingPos.GetX());
                nextBl->set_y(vanishingPos.GetY());
                nextBl->set_z(vanishingPos.GetZ());

                nextBl->set_q_x(blEffQ.GetX());
                nextBl->set_q_y(blEffQ.GetY());
                nextBl->set_q_z(blEffQ.GetZ());
                nextBl->set_q_w(blEffQ.GetW());

                nextBl->set_vel_x(0);
                nextBl->set_vel_y(0);
                nextBl->set_vel_z(0);

                if (MultiHitType::FromPrevHitAnyway == lhsBlConfig->mh_type()
                    || 
                    MultiHitType::FromPrevHitActualOrActiveTimeUp == lhsBlConfig->mh_type()
                    ||
                    (MultiHitType::FromPrevHitActual == lhsBlConfig->mh_type() && emitNextHitOnActualHit)
                    ||
                    (MultiHitType::FromGroundImpact == lhsBlConfig->mh_type() && groundImpactEmit)
                   ) {
                    // Moving GroundWave chains use the offender's feet as their spawn anchor. A zero-speed
                    // GroundWave is a stationary burst (the tornado successor) and must inherit the
                    // reference bullet's final pose instead, or it teleports back onto the caster.
                    const int nextHitIndex = currBl.active_skill_hit();
                    const bool nextIsGroundWave = 0 <= nextHitIndex && nextHitIndex < lhsSkill->hits_size() && BulletType::GroundWave == lhsSkill->hits(nextHitIndex).b_type();
                    const bool nextGroundWaveUsesOffenderAnchor = nextIsGroundWave && 0 < lhsSkill->hits(nextHitIndex).speed();
                    const CharacterDownsync* groundWaveAnchorChd = nextGroundWaveUsesOffenderAnchor ? offenderNextChd : nullptr;
                    bool shouldSpawnNextHit = true;
                    uint64_t selectedNextTargetUd = 0;
                    const uint64_t currentVictimUd = (0 < gaugeVictimCnt ? gaugeVictimUds[0] : currBl.target_ud());
                    if (0 <= nextHitIndex && nextHitIndex < lhsSkill->hits_size() && lhsSkill->hits(nextHitIndex).hopper_missile()) {
                        // A Hopper exists only when it has a different victim to fire at; with just the current
                        // victim it must not consume a bullet id or produce a startup/vanishing arc. The victim is
                        // selected here, on this actual Hit, and stored on the Hopper so its first Active does not search.
                        BodyID noBulletBodyID;
                        const Vec3 nextSearchPos(currBl.x(), currBl.y(), currBl.z());
                        selectedNextTargetUd = searchBulletTargetInVision(currBl, &lhsSkill->hits(nextHitIndex), 0, true, nextSearchPos, currBl.offender_ud(), noBulletBodyID, currentVictimUd);
                        shouldSpawnNextHit = (0 != selectedNextTargetUd);
                    }
                    if (shouldSpawnNextHit) {
                        addNewCharacterBulletToNextFrame(currRdfId, groundWaveAnchorChd, Vec3::sZero(), nullptr, false, false, lhsSkill, currBl.active_skill_hit() + 1, currBl.skill_id(), nextRdf, &currBl, lhsBlConfig, currBl.offender_ud(), currBl.team_id(), nullptr, nullptr, selectedNextTargetUd, currentVictimUd);
                    }
                }
            }

            if (qualifiesMeleeSelfStun) {
                const int slotIdx = pendingMeleeSelfStunCnt.fetch_add(1, std::memory_order_relaxed);
                if (slotIdx >= pendingMeleeSelfStunCapacity) {
                    reportPreallocationOverflow("MeleeSelfStun");
                    --pendingMeleeSelfStunCnt;
                } else {
                    PendingMeleeSelfStun& request = pendingMeleeSelfStuns[slotIdx];
                    request.offenderUd = offenderUd;
                    request.activeSkillId = currBl.skill_id();
                    request.activeSkillHit = currBl.active_skill_hit();
                    request.stunFrames = lhsBlConfig->melee_hit_self_stun_frames();
                }
            }
        }, 0);
        postPhysicsUpdateMTBarrier2->AddJob(handle);
    }

    for (int i = 0; i < currRdf->dynamic_trap_count(); i++) {
        if (globalPrimitiveConsts->terminating_trap_id() == currRdf->dynamic_traps(i).id()) break;
        auto handle = createGuardedJob(jobSys, "dynamic-trap-post-physics-update", JPH::Color::sBlack, [currRdfId, i, currRdf, nextRdf, this, dt]() {
                const Trap& currTp = currRdf->dynamic_traps(i);
                Trap* nextTp = nextRdf->mutable_dynamic_traps(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadDynamicTraps", hence the indices of "currRdf->dynamic_traps" and "nextRdf->dynamic_traps" are FULLY ALIGNED.
                auto ud = calcUserData(currTp);
                auto udt = getUDT(ud);
                const uint32_t tpt = currTp.tpt();
                TrapState currTpState = currTp.trap_state();
                if (globalPrimitiveConsts->tpts().boss_door() == tpt) {
                    if (TrapState::TpIdle != currTpState && TrapState::TpActivated != currTpState) {
                        return;
                    }
                }

                const TrapConfig* tpConfig = nullptr;
                const TrapConfigFromTiled* tpConfigFromTile = nullptr;
                FindTrapConfig(tpt, currTp.id(), trapConfigFromTileDict, tpConfig, tpConfigFromTile, globalConfigConsts->trap_configs());
                auto itBodyID2 = transientUdToBodyID.find(ud);
                if (itBodyID2 != transientUdToBodyID.end()) {
                    const BodyID effBodyID = *(itBodyID2->second);
                    if (!effBodyID.IsInvalid()) {
                        RVec3 newPos;
                        Quat newRotFromPhySys;
                        biNoLock->GetPositionAndRotation(effBodyID, newPos, newRotFromPhySys);
                        Vec3 newVel, newAngVel;
                        biNoLock->GetLinearAndAngularVelocity(effBodyID, newVel, newAngVel);
/*
#ifndef NDEBUG
                        std::ostringstream oss;
                        oss << "@currRdfId=" << currRdfId << ", trap ud=" << ud << " after phySys collision, newPos=(" << newPos.GetX() << "," << newPos.GetY() << "), newVel=(" << newVel.GetX() << "," << newVel.GetY() << ")" << std::endl;
                        Debug::Log(oss.str(), DColor::Orange);
#endif
*/
                        JPH_ASSERT(transientUdToNextTrap.count(ud));
                        Trap* nextTp = transientUdToNextTrap.at(ud);

                        int                     newEffDamage = 0;
                        float                   newEffPushbackVelX = globalPrimitiveConsts->no_lock_vel();
                        float                   newEffPushbackVelY = globalPrimitiveConsts->no_lock_vel();

                        auto itCollisionHolder2 = transientUdToCollisionUdHolder.find(ud);
                        if (itCollisionHolder2 != transientUdToCollisionUdHolder.end()) {
                            CollisionUdHolder_ThreadSafe* holder = itCollisionHolder2->second;
                            uint64_t udRhs;
                            ContactPoints contactPointsLhs;
                            Vec3 worldSpaceNormIntoPeer;
                            BodyID peerBodyID;
                            SubShapeID peerSubShapeID;
                            SubShapeID selfSubShapeID;
                                        int holderCnt = holder->GetCnt_Realtime();
                            for (int j = 0; j < holderCnt; ++j) {
                                if (!holder->GetUd_NotThreadSafe(j, udRhs, contactPointsLhs, worldSpaceNormIntoPeer, peerBodyID, peerSubShapeID, selfSubShapeID)) continue;
                                uint64_t udtRhs = getUDT(udRhs);
                                if (UDT_BL == udtRhs) {
                                    handleLhsTrapCollisionWithRhsBullet(currRdfId, nextRdf, ud, udt, &currTp, tpConfig, tpConfigFromTile, nextTp,
                                        udRhs, udtRhs, contactPointsLhs,
                                        newEffDamage, newEffPushbackVelX, newEffPushbackVelY);
                                }
                            }

                            if (0 < newEffDamage) {
                                nextTp->set_hp(nextTp->hp() - newEffDamage);
                                nextTp->set_damaged_hint_rdf_countdown(globalPrimitiveConsts->default_frames_to_show_damaged());
                            }
                            if (globalPrimitiveConsts->no_lock_vel() != newEffPushbackVelX) {
                                newVel.SetX(newEffPushbackVelX);
                            }
                            if (globalPrimitiveConsts->no_lock_vel() != newEffPushbackVelY) {
                                newVel.SetY(newEffPushbackVelY);
                            }
                        }

                        bool emitDeathExplosion = false;
                        if (tpConfigFromTile->destructible()
                            && 0 >= nextTp->hp()
                            && TrapState::TpDead != currTpState
                            && transitToDying(currRdfId, currTp, nextTp)) {
                            emitDeathExplosion = tpConfig->blow_up();
                        }

                        if (tpConfigFromTile->has_colliding_section_override()) {
                            const SerializableConvexPolygon& collidingSection = tpConfigFromTile->colliding_section_override(); 
                            if (collidingSection.is_box()) {
                                auto itShapeOverride = transientUdToColliderShapeOverrides.find(ud);
                                if (itShapeOverride != transientUdToColliderShapeOverrides.end()) {
                                    const Shape* shape = itShapeOverride->second;
                                    const RotatedTranslatedShape* castedShape = static_cast<const RotatedTranslatedShape*>(shape);
/*
#ifndef NDEBUG
                                    std::ostringstream oss;
                                    oss << "@currRdfId=" << currRdfId << ", trap ud=" << ud << " after phySys collision, subtracting newTrapPos=(" << newPos.GetX() << "," << newPos.GetY() << ") by (" << castedShape->GetPosition().GetX() << "," << castedShape->GetPosition().GetY() << ")" << std::endl;
                                    Debug::Log(oss.str(), DColor::Orange);
#endif
*/
                                    newPos -= castedShape->GetPosition();
                                    newRotFromPhySys = newRotFromPhySys*(castedShape->GetRotation().Conjugated());
                                }
                            }
                        }

                        nextTp->set_x(newPos.GetX());
                        nextTp->set_y(newPos.GetY());
                        const bool preserve3D = globalPrimitiveConsts->tpts().rigid_toy() == tpt;
                        nextTp->set_z(preserve3D ? newPos.GetZ() : 0);
                        bool adoptPhysRotation = tpConfigFromTile->allows_rotation_from_phy_sys();
                        if (globalPrimitiveConsts->tpts().rigid_toy() == tpt) {
                            adoptPhysRotation = adoptPhysRotation
                                && (0 != tpConfigFromTile->init_spin_ang_vel_x() || 0 != tpConfigFromTile->init_spin_ang_vel_y() || 0 != tpConfigFromTile->init_spin_ang_vel_z());
                        }
                        if (adoptPhysRotation) {
                            if (globalPrimitiveConsts->tpts().rigid_toy() != currTp.tpt()) {
                                // [REMINDER] RigidToy is allowed to rotate by other axis in 3D.
                                clampRotatedXAxisToXOYPlane(newRotFromPhySys);
                            }

                            nextTp->set_q_x(newRotFromPhySys.GetX());
                            nextTp->set_q_y(newRotFromPhySys.GetY());
                            nextTp->set_q_z(newRotFromPhySys.GetZ());
                            nextTp->set_q_w(newRotFromPhySys.GetW());
                        }

                        nextTp->set_vel_x(IsLengthNearZero(newVel.GetX() * dt) ? 0 : newVel.GetX());
                        nextTp->set_vel_y(IsLengthNearZero(newVel.GetY() * dt) ? 0 : newVel.GetY());
                        nextTp->set_vel_z(IsLengthNearZero(newVel.GetZ() * dt) || !preserve3D ? 0 : newVel.GetZ());

                        nextTp->set_ang_vel_x(IsAngleNearZero(newAngVel.GetX() * dt) ? 0 : newAngVel.GetX());
                        nextTp->set_ang_vel_y(IsAngleNearZero(newAngVel.GetY() * dt) ? 0 : newAngVel.GetY());
                        nextTp->set_ang_vel_z(IsAngleNearZero(newAngVel.GetZ() * dt) ? 0 : newAngVel.GetZ());

                        // Emit once from the post-physics pose on the alive->dead transition.
                        if (emitDeathExplosion) {
                            const uint32_t blowUpSkillId = tpConfig->death_explosion_skill_id();
                            const uint32_t blowUpSkillHit = tpConfig->death_explosion_skill_hit();
                            const Skill* blowUpSkill = nullptr;
                            const BulletConfig* blowUpBlConfig = nullptr;
                            if (globalPrimitiveConsts->no_skill() != blowUpSkillId
                                && globalPrimitiveConsts->no_skill_hit() != blowUpSkillHit
                                && 0 < globalConfigConsts->skill_configs().count(blowUpSkillId)) {
                                FindBulletConfig(blowUpSkillId, blowUpSkillHit, blowUpSkill, blowUpBlConfig, globalConfigConsts->skill_configs());
                            }
                            if (nullptr != blowUpSkill && nullptr != blowUpBlConfig) {
                                Vec3 spawnOrigin(nextTp->x(), nextTp->y(), nextTp->z());
                                Quat spawnRotation(nextTp->q_x(), nextTp->q_y(), nextTp->q_z(), nextTp->q_w());
                                addNewCharacterBulletToNextFrame(
                                    currRdfId, nullptr, Vec3::sZero(), nullptr, false, false,
                                    blowUpSkill, static_cast<int>(blowUpSkillHit), blowUpSkillId,
                                    nextRdf, nullptr, nullptr, ud,
                                    resolveTrapBulletTeamId(currTp, tpConfigFromTile),
                                    &spawnOrigin, &spawnRotation);
                            }
                        }

                    }
                }
            }, 0);
        postPhysicsUpdateMTBarrier2->AddJob(handle);
    }

    for (int i = 0; i < currRdf->trigger_count(); i++) {
        if (globalPrimitiveConsts->terminating_trigger_id() == currRdf->triggers(i).id()) break;
        
    }

    for (int i = 0; i < currRdf->pickable_count(); i++) {
        const Pickable& currPk = currRdf->pickables(i);
        if (globalPrimitiveConsts->terminating_pickable_id() == currPk.id()) break;
        if (PickableState::PIdle != currPk.pk_state()) {
            continue;
        }
        auto handle = createGuardedJob(jobSys, "pk-post-physics-update", JPH::Color::sBlack, [currRdfId, i, currRdf, nextRdf, this, dt]() {
            const Pickable& currPk = currRdf->pickables(i);
            Pickable* nextPk = nextRdf->mutable_pickables(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadPickables", hence the indices of "currRdf->pickables" and "nextRdf->pickables" are FULLY ALIGNED.

            auto ud = calcUserData(currPk);
            Vec3 vanishingPos(nextPk->x(), nextPk->y(), nextPk->z());
            int nextRemainingRecurQuota = nextPk->remaining_recur_quota();
            int oldNextRemainingRecurrQuota = nextRemainingRecurQuota;
            auto itCollisionHolder3 = transientUdToCollisionUdHolder.find(ud);
            if (itCollisionHolder3 != transientUdToCollisionUdHolder.end()) {
                CollisionUdHolder_ThreadSafe* holder = itCollisionHolder3->second;
                uint64_t udRhs;
                ContactPoints contactPointsLhs;
                Vec3 worldSpaceNormIntoPeer;
                BodyID peerBodyID; 
                SubShapeID peerSubShapeID;
                SubShapeID selfSubShapeID;
                int holderCnt = holder->GetCnt_Realtime();
                for (int j = 0; j < holderCnt; ++j) {
                    if (!holder->GetUd_NotThreadSafe(j, udRhs, contactPointsLhs, worldSpaceNormIntoPeer, peerBodyID, peerSubShapeID, selfSubShapeID)) continue;
                    uint64_t udtRhs = getUDT(udRhs);
                    switch (udtRhs) {
                    case UDT_PLAYER: {
                        // [REMINDER] One decrement per player per rdf, not per contact manifold: a compound player's parts all
                        // produce a record against the same pickable, and the slot was cleared for this rdf in the batch phase.
                        // The bounds check only guards against a pickable list longer than the preallocated slot array, in which
                        // case the old per-record behaviour is kept rather than indexing out of range.
                        bool isFirstPlayerTouchThisRdf = true;
                        if ((int32_t)transientSeenPlayerUdsPerPkSlot.size() > i) {
                            isFirstPlayerTouchThisRdf = transientSeenPlayerUdsPerPkSlot[i].insert(udRhs).second;
                        }
                        if (isFirstPlayerTouchThisRdf) {
                            --nextRemainingRecurQuota;
                        }
                        break;
                    }
                    default:
                        break;
                    }
                }
            }

            if (PickableState::PIdle == nextPk->pk_state() && 0 < oldNextRemainingRecurrQuota && 0 >= nextRemainingRecurQuota) {
                nextPk->set_pk_state(PickableState::PDisappearing);
                nextPk->set_frames_in_pk_state(0);
                nextPk->set_remaining_lifetime_rdf_count(0); // Picked up, no need to show explicit disappearing anim, because there'd be dedicated "PConsumed" anim nodes.
                nextPk->set_remaining_recur_quota(0); // Picked up, no need to show explicit disappearing anim, because there'd be dedicated "PConsumed" anim nodes.
                nextPk->set_x(vanishingPos.GetX());
                nextPk->set_y(vanishingPos.GetY());
                nextPk->set_z(0);

                nextPk->set_vel_x(0);
                nextPk->set_vel_y(0);
                nextPk->set_vel_z(0);

#ifndef  NDEBUG
                if (globalPrimitiveConsts->terminating_pickable_id() != nextPk->id()) {
                    std::ostringstream oss;
                    oss << "pickable-post-physics-update/@currRdfId=" << currRdfId << ", pickable id=" << nextPk->id() << ", orig pk_state=" << (int)currPk.pk_state() << " will disappear soon, now mNextRdfPickableCount=" << mNextRdfPickableCount.load() << ".";
                    Debug::Log(oss.str(), DColor::Orange);
                }
#endif // ! NDEBUG
            } else {
                auto itBodyID3 = transientUdToBodyID.find(ud);
                if (itBodyID3 != transientUdToBodyID.end()) {
                    const BodyID bodyID = *(itBodyID3->second);
                    RVec3 newPos;
                    Quat newRotFromPhySys;
                    biNoLock->GetPositionAndRotation(bodyID, newPos, newRotFromPhySys);
                    Vec3 newVelFromPhySys = biNoLock->GetLinearVelocity(bodyID);
                    nextPk->set_x(newPos.GetX());
                    nextPk->set_y(newPos.GetY());
                    nextPk->set_z(0);
                    nextPk->set_vel_x(IsLengthNearZero(newVelFromPhySys.GetX() * dt) ? 0 : newVelFromPhySys.GetX());
                    nextPk->set_vel_y(IsLengthNearZero(newVelFromPhySys.GetY() * dt) ? 0 : newVelFromPhySys.GetY());
                    nextPk->set_vel_z(0);
                }
            }
        }, 0);
        postPhysicsUpdateMTBarrier2->AddJob(handle);
    }

    jobSys->WaitForJobs(postPhysicsUpdateMTBarrier2);
    jobSys->DestroyBarrier(postPhysicsUpdateMTBarrier2);
    {
        const int cnt = std::min(pendingMeleeSelfStunCnt.load(std::memory_order_relaxed), pendingMeleeSelfStunCapacity);
        for (int i = 0; i < cnt; ++i) {
            const PendingMeleeSelfStun& request = pendingMeleeSelfStuns[i];
            CharacterDownsync* offenderNextChd = mutableNextChdFromUd(request.offenderUd);
            if (nullptr == offenderNextChd) continue;
            const bool stillSameActiveSkillHit = (offenderNextChd->active_skill_id() == request.activeSkillId
                && offenderNextChd->active_skill_hit() == request.activeSkillHit);
            if (!stillSameActiveSkillHit || nonAttackingSet.count(offenderNextChd->ch_state())) continue;
            if (offenderNextChd->hit_self_stun_frames() >= request.stunFrames) continue;
            offenderNextChd->set_hit_self_stun_frames(request.stunFrames);
            if (offenderNextChd->frames_to_recover() < request.stunFrames) {
                // [REMINDER] Extend "frames_to_recover" by "hit_self_stun_frames" if needed.
                offenderNextChd->set_frames_to_recover(request.stunFrames);
            }
        }
    }

    for (auto& [offenderUd, superAtkGaugeInc] : transientOffenderUdToSuperAtkGaugeInc) {
        if (0 >= superAtkGaugeInc) continue;
        CharacterDownsync* offenderNextChd = mutableNextChdFromUd(offenderUd);
        const CharacterConfig* offenderCc = getCc(offenderNextChd->species_id());
        const InventorySlotConfig* superAtkGaugeConfig = resolveSuperAtkGaugeConfig(offenderCc, offenderNextChd->skill_tree_state());
        if (nullptr == superAtkGaugeConfig) continue;
        InventorySlot* offenderNextSuperAtkGauge = offenderNextChd->mutable_super_atk_gauge();
        const InventorySlotConfig& ivsConfig = *superAtkGaugeConfig;
        int newGaugeCharged = offenderNextSuperAtkGauge->gauge_charged() + superAtkGaugeInc;
        int newQuota = offenderNextSuperAtkGauge->quota();

        if (newGaugeCharged >= ivsConfig.gauge_required()) {
            int quotaInc = newGaugeCharged / ivsConfig.gauge_required();
            newQuota = newQuota + quotaInc;
            newGaugeCharged = newGaugeCharged - quotaInc * ivsConfig.gauge_required();
        }

        // ">=" both drops the remainder on the step that fills the cap and keeps the bar empty while the quota is
        // already capped, instead of letting hits charge toward an overflow that would be discarded.
        if (newQuota >= ivsConfig.quota()) {
            newQuota = ivsConfig.quota();
            newGaugeCharged = 0;
        }

        offenderNextSuperAtkGauge->set_gauge_charged(newGaugeCharged);
        offenderNextSuperAtkGauge->set_quota(newQuota);
    }

    for (auto& [creditorUd, beatsCntInc] : transientOffenderUdToBeatsCntInc) {
        applyBeatsCntInc(creditorUd, beatsCntInc.load(std::memory_order_relaxed));
    }

    transientFulfilledTriggerIds.clear();
    const uint32_t fulfilledTrCnt = std::min(mNextRdfFulfilledTriggerCount.load(), (uint32_t)stepResult->fulfilled_triggers_size());
    for (uint32_t j = 0; j < fulfilledTrCnt; ++j) {
        transientFulfilledTriggerIds.insert(stepResult->fulfilled_triggers(j).id());
    }

    // Special handling for triggers that MUST subscribe to its own "publishing_to_trigger_id_upon_exhausted"
    for (int i = 0; i < currRdf->trigger_count(); i++) {
        const Trigger& currTrigger = currRdf->triggers(i);
        if (globalPrimitiveConsts->terminating_trigger_id() == currTrigger.id()) break;
        if (0 >= currTrigger.quota()) {
            continue;
        }
        if (!trActiveMainCycleStates.count(currTrigger.state())) {
            continue;
        }
        auto itTriggerCfg2 = triggerConfigFromTileDict.find(currTrigger.id());
        if (itTriggerCfg2 == triggerConfigFromTileDict.end()) {
            continue;
        }
        auto* triggerConfigFromTiled = itTriggerCfg2->second;
        if (!triggerConfigFromTiled->spawnable()) {
            continue;
        }
        if (globalPrimitiveConsts->terminating_trigger_id() == triggerConfigFromTiled->publishing_to_trigger_id_upon_exhausted()) {
            continue;
        }
        if (!transientFulfilledTriggerIds.contains(triggerConfigFromTiled->publishing_to_trigger_id_upon_exhausted())) {
            continue;
        }

        Trigger* nextTrigger = nextRdf->mutable_triggers(i);
        nextTrigger->set_main_cycle_mask_to_fulfill(0);
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << ", trigger id=" << currTrigger.id() << " is pre-fulfilled because it subscribed to anotherTriggerId=" << triggerConfigFromTiled->publishing_to_trigger_id_upon_exhausted() << " being fulfilled" << std::endl;
        Debug::Log(oss.str(), DColor::Orange);
#endif
    }

    calcFallenDeath(currRdf, nextRdf);
    settleReflectingPoolInteractions(currRdfId, nextRdf, delayedIfd, playersCnt);
    leftShiftDeadNpcs(currRdfId, nextRdf); // Might change "mNextRdfBulletIdCounter" and "mNextRdfBulletCount", thus put before setting them in "nextRdf"

    nextRdf->set_npc_count(mNextRdfNpcCount.load());
    nextRdf->set_npc_id_counter(mNextRdfNpcIdCounter.load());

    leftShiftDeadBullets(currRdfId, nextRdf); // Might change "mNextRdfBulletCount"
    nextRdf->set_bullet_count(mNextRdfBulletCount.load());
    nextRdf->set_bullet_id_counter(mNextRdfBulletIdCounter.load());

    leftShiftDeadPickables(currRdfId, nextRdf);
    nextRdf->set_pickable_count(mNextRdfPickableCount.load());
    nextRdf->set_pickable_id_counter(mNextRdfPickableIdCounter.load());

    leftShiftDeadDynamicTraps(currRdfId, nextRdf);
    nextRdf->set_dynamic_trap_count(mNextRdfDynamicTrapCount.load());
    nextRdf->set_trap_id_counter(mNextRdfTrapIdCounter.load());

    leftShiftDeadTriggers(currRdfId, nextRdf);
    nextRdf->set_trigger_count(mNextRdfTriggerCount.load());

    stepResult->set_aiming_ray_count(mNextRdfAimingRayCount.load());
    stepResult->set_fulfilled_triggers_cnt(mNextRdfFulfilledTriggerCount.load());
    stepResult->set_prepared_trigger_uds_cnt(mNextRdfPreparedTriggerUdCnt.load());

    batchRemoveFromPhySysAndCache(currRdfId, currRdf);

    return nextRdf;
}

void BaseBattle::Clear() {
    // Cleared before the early return below so a battle without physics objects cannot retain stale
    // inactive bits/reasons for the next reuse.
    ResetPeerInactiveState();
    // Reset BEFORE the early return below: these tables derive from "globalConfigConsts" and the previous level's "BattleSpecificConfig", both of which may differ for the next battle reusing this instance.
    resolvedDropOptionsReady = false;
    resolvedDropBySpecies.clear();
    resolvedDropByUd.clear();

    if (nullptr == phySys || nullptr == bi) {
        return;
    }

    while (!activeNonContactConstraints.empty()) { 
        NON_CONTACT_CONSTRAINT_T* single = activeNonContactConstraints.back();
        activeNonContactConstraints.pop_back();
        JPH::Constraint* singleC = single->c;
        phySys->RemoveConstraint(singleC);
        delete single;
    }

    while (!cachedNonContactConstraints.empty()) {
        for (auto it = cachedNonContactConstraints.begin(); it != cachedNonContactConstraints.end(); ) {
            auto& q = it->second;
            while (!q.empty()) {
                NON_CONTACT_CONSTRAINT_T* single = q.back();
                q.pop_back();
                delete single;
            }
            it = cachedNonContactConstraints.erase(it);
        }
    }

#ifndef NDEBUG
    std::ostringstream oss;
    oss << "BaseBattle::Clear, staticColliderBodyIDs.size()=" << staticColliderBodyIDs.size();
    Debug::Log(oss.str(), DColor::Orange);
#endif
    if (!staticColliderBodyIDs.empty()) {
        biNoLock->RemoveBodies(staticColliderBodyIDs.data(), staticColliderBodyIDs.size());
        biNoLock->DestroyBodies(staticColliderBodyIDs.data(), staticColliderBodyIDs.size());
        staticColliderBodyIDs.clear();
    }
    
    /*
    [WARNING] 
    
    - No need to explicitly remove "CharacterVirtual.mInnerBodyID"s, the destructor "~CharacterVirtual" will take care of it.

    - No need to explicitly remove "Character.mBodyID"s, the destructor "~Character" will take care of it.
    */ 

    while (!activeChColliders.empty()) {
        CH_COLLIDER_T* single = activeChColliders.back();
        activeChColliders.pop_back();
        single->RemoveFromPhysicsSystem();
        delete single;
    }

    while (!cachedChColliders.empty()) {
        for (auto it = cachedChColliders.begin(); it != cachedChColliders.end(); ) {
            auto& q = it->second;
            while (!q.empty()) {
                CH_COLLIDER_T* single = q.back();
                q.pop_back();
                single->RemoveFromPhysicsSystem();
                delete single;
            }
            it = cachedChColliders.erase(it);
        }
    }

    bodyIDsToClear.clear();
    while (!activeBlColliders.empty()) { 
        BL_COLLIDER_T* single = activeBlColliders.back();
        activeBlColliders.pop_back();
        auto bodyID = single->GetID();
        bodyIDsToClear.push_back(bodyID);
    }

    while (!cachedBlColliders.empty()) {
        for (auto it = cachedBlColliders.begin(); it != cachedBlColliders.end(); ) {
            auto& q = it->second;
            while (!q.empty()) {
                BL_COLLIDER_T* single = q.back();
                q.pop_back();
                auto bodyID = single->GetID();
                bodyIDsToClear.push_back(bodyID);
            }
            it = cachedBlColliders.erase(it);
        }
    }

    while (!activeTpColliders.empty()) { 
        TP_COLLIDER_T* single = activeTpColliders.back();
        activeTpColliders.pop_back();
        auto bodyID = single->GetID();
        bodyIDsToClear.push_back(bodyID);
    }

    while (!cachedTpColliders.empty()) {
        for (auto it = cachedTpColliders.begin(); it != cachedTpColliders.end(); ) {
            auto& q = it->second;
            while (!q.empty()) {
                TP_COLLIDER_T* single = q.back();
                q.pop_back();
                auto bodyID = single->GetID();
                bodyIDsToClear.push_back(bodyID);
            }
            it = cachedTpColliders.erase(it);
        }
    }

    while (!activeTrColliders.empty()) {
        TR_COLLIDER_T* single = activeTrColliders.back();
        activeTrColliders.pop_back();
        auto bodyID = single->GetID();
        bodyIDsToClear.push_back(bodyID);
    }

    while (!cachedTrColliders.empty()) {
        for (auto it = cachedTrColliders.begin(); it != cachedTrColliders.end(); ) {
            auto& q = it->second;
            while (!q.empty()) {
                TR_COLLIDER_T* single = q.back();
                q.pop_back();
                auto bodyID = single->GetID();
                bodyIDsToClear.push_back(bodyID);
            }
            it = cachedTrColliders.erase(it);
        }
    }

    while (!activePickableColliders.empty()) {
        PK_COLLIDER_T* single = activePickableColliders.back();
        activePickableColliders.pop_back();
        auto bodyID = single->GetID();
        bodyIDsToClear.push_back(bodyID);
    }

    while (!cachedPickableColliders.empty()) {
        for (auto it = cachedPickableColliders.begin(); it != cachedPickableColliders.end(); ) {
            auto& q = it->second;
            while (!q.empty()) {
                PK_COLLIDER_T* single = q.back();
                q.pop_back();
                auto bodyID = single->GetID();
                bodyIDsToClear.push_back(bodyID);
            }
            it = cachedPickableColliders.erase(it);
        }
    }

    while (!activeHbSbColliders.empty()) {
        HB_SB_COLLIDER_T* single = activeHbSbColliders.back();
        activeHbSbColliders.pop_back();
        auto bodyID = single->GetID();
        bodyIDsToClear.push_back(bodyID);
    }

    while (!cachedHbSbColliders.empty()) {
        for (auto it = cachedHbSbColliders.begin(); it != cachedHbSbColliders.end(); ) {
            auto& q = it->second;
            while (!q.empty()) {
                HB_SB_COLLIDER_T* single = q.back();
                q.pop_back();
                auto bodyID = single->GetID();
                bodyIDsToClear.push_back(bodyID);
            }
            it = cachedHbSbColliders.erase(it);
        }
    }

    if (!bodyIDsToClear.empty()) {
        biNoLock->RemoveBodies(bodyIDsToClear.data(), bodyIDsToClear.size());
        biNoLock->DestroyBodies(bodyIDsToClear.data(), bodyIDsToClear.size());
        bodyIDsToClear.clear();
    }

    battleSpecificConfig = nullptr;
    characterOverrides = nullptr;

    trapConfigFromTileDict.clear();
    triggerConfigFromTileDict.clear();
    transientTrapTerrainSpikeBulletKeys.clear();
    transientSpringUds.clear();
    transientSlipJumpableUds.clear();
    transientTrapPassableObstacleUds.clear();
    transientUdToNpcVisionBulletResult.clear();
    transientUdToSlope.clear();
    transientUdToStairsP.clear();
    transientUdToStairsN.clear();
    transientWallGrabProhibitingUds.clear();

    staticColliderUdToBodyID.clear();

    // The map values are "RefConst<Shape>", so clearing releases each shape exactly once.
    transientUdToTerrainSpikeShape.clear();
    transientUdToTrapTerrainSpikeShapes.clear();
    transientUdToColliderShapeOverrides.clear();

    lcacIfdId = -1;
    rdfBuffer.Clear();
    ifdBuffer.Clear();

    /*
    StepResult rows on "pbSemiPermAllocator" survive between battles, so reset every retained physical row, not
    only the current active window. A later frontend snapshot rebase can pad back over rows outside that window.
    */
    for (int arrIdx = 0; arrIdx < stepResultBuffer.N; ++arrIdx) {
        StepResult* single = stepResultBuffer.Eles[arrIdx];
        if (nullptr == single) continue;
        ResetStepResult(single);
        if (stepResultBuffer.GetAllocator() == &pbTempAllocator) {
            ArenaFreeStepResult(single, &pbTempAllocator);
            stepResultBuffer.Eles[arrIdx] = nullptr; // Making sure that next time "stepResultBuffer.DryPut()" is called, "ArenaAllocStepResult" will be called too -- after "pbTempAllocator.Reset()" within "BaseBattle::Clear()".
        }
    }
    stepResultBuffer.Clear();

    if (frameLogBuffer.GetAllocator() == &pbTempAllocator) {
        for (int fid = frameLogBuffer.StFrameId; fid < frameLogBuffer.EdFrameId; fid++) {
            int arrIdx = frameLogBuffer.GetArrIdxByOffset(fid - frameLogBuffer.StFrameId);
            if (-1 == arrIdx) continue;
            ArenaFreeFrameLog(frameLogBuffer.Eles[arrIdx], &pbTempAllocator);
            frameLogBuffer.Eles[arrIdx] = nullptr; // Making sure that next time "frameLogBuffer.DryPut()" is called, "ArenaAllocFrameLog" will be called too -- after "pbTempAllocator.Reset()" within "BaseBattle::Clear()".
        }
    }
    frameLogBuffer.Clear();

    playersCnt = 0;
    phySys->ClearBodyManagerFreeList();
    phySys->ValidateBodyManagerContactCacheForAllBodies();

    frameLogEnabled = false;

    // Deallocate temp variables in pb-arena
    pbTempAllocator.Reset();
}

bool BaseBattle::ResetStartRdf(char* inBytes, int inBytesCnt) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(&pbTempAllocator);
    initializerMapData->ParseFromArray(inBytes, inBytesCnt);
    return ResetStartRdf(initializerMapData);
}

typedef std::list<TriggerConfigFromTiled*> TR_ADJ_ELE;
typedef std::unordered_map<uint32_t, TR_ADJ_ELE> TR_ADJ_LIST;
void BaseBattle::topoSortTriggerConfigFromTiledList(WsReq* initializerMapData) {
    auto& triggerConfigs = globalConfigConsts->trigger_configs();
    for (int i = 0; i < initializerMapData->trigger_config_from_tile_list_size(); i++) {
        const TriggerConfigFromTiled& c = initializerMapData->trigger_config_from_tile_list(i);
        TriggerConfigFromTiled* mutableTriggerConfigFromTiled = google::protobuf::Arena::Create<TriggerConfigFromTiled>(&pbTempAllocator);
        auto& triggerConfig = triggerConfigs.at(c.trt());
        mutableTriggerConfigFromTiled->CopyFrom(c);
        if (triggerConfig.collidable()) {
            if (0 == c.init_q_x() && 0 == c.init_q_y() && 0 == c.init_q_z() && 0 == c.init_q_w()) {
                mutableTriggerConfigFromTiled->set_init_q_x(0);
                mutableTriggerConfigFromTiled->set_init_q_y(0);
                mutableTriggerConfigFromTiled->set_init_q_z(0);
                mutableTriggerConfigFromTiled->set_init_q_w(1);
            }
        }
        if (globalPrimitiveConsts->trts().indi_wave_pickable_spawner() == c.trt()) {
            mutableTriggerConfigFromTiled->set_quota(c.pickable_spawner_time_seq_size()); // [REMINDER] This overwrite takes highest priority over whatever else is parsed from UI/Story Editor
        } else if (globalPrimitiveConsts->trts().indi_wave_npc_spawner() == c.trt()) {
            mutableTriggerConfigFromTiled->set_quota(c.character_spawner_time_seq_size()); // [REMINDER] This overwrite takes highest priority over whatever else is parsed from UI/Story Editor
        } else {
            if (0 >= c.recovery_frames()) {
                mutableTriggerConfigFromTiled->set_recovery_frames(globalPrimitiveConsts->default_tr_recovery_frames());
            } 
            if (0 >= c.quota()) {
                if (triggerConfig.mixed_cycle() || triggerConfig.collidable()) {
                    mutableTriggerConfigFromTiled->set_quota(1);
                }
            }
        }

        // [WARNING] Zero quota is meaningless
        JPH_ASSERT(0 < mutableTriggerConfigFromTiled->quota());
        triggerConfigFromTileDict[c.id()] = mutableTriggerConfigFromTiled;
    }

    TR_ADJ_LIST trAdjListForTopoSort;
    std::unordered_map<uint32_t, uint32_t> inDegrees;
    for (int i = 0; i < initializerMapData->trigger_config_from_tile_list_size(); i++) {
        const TriggerConfigFromTiled& c = initializerMapData->trigger_config_from_tile_list(i);
        uint32_t targetTriggerId = c.publishing_to_trigger_id_upon_exhausted();
        if (globalPrimitiveConsts->terminating_trigger_id() == targetTriggerId) continue;
        JPH_ASSERT(triggerConfigFromTileDict.count(c.id()));
        JPH_ASSERT(triggerConfigFromTileDict.count(targetTriggerId));
        TriggerConfigFromTiled* mutableC = triggerConfigFromTileDict[c.id()];
        trAdjListForTopoSort[targetTriggerId].push_back(mutableC); // Build a reverse link for later convenience
        ++inDegrees[c.id()];
    }

    std::queue<uint32_t> q;
    for (int i = 0; i < initializerMapData->trigger_config_from_tile_list_size(); i++) {
        const TriggerConfigFromTiled& c = initializerMapData->trigger_config_from_tile_list(i);
        auto itInDegrees = inDegrees.find(c.id());
        if (itInDegrees != inDegrees.end() && 0 < itInDegrees->second) continue;
        q.push(c.id());
    }
    
    uint32_t currTopoLv = 1; 
    while (!q.empty()) {
        int sz = q.size();
        while (sz--) {
            uint32_t frontId = q.front(); q.pop();
            TriggerConfigFromTiled* mutableC = triggerConfigFromTileDict[frontId];
            mutableC->set_topo_lv(currTopoLv);
            if (!trAdjListForTopoSort.count(frontId)) continue;
            for (auto descendant : trAdjListForTopoSort[frontId]) {
                q.push(descendant->id());
            }
        }
        ++currTopoLv;
    }
}

bool BaseBattle::ResetStartRdf(WsReq* initializerMapData) {
    if (nullptr != initializerMapData->GetArena() && initializerMapData->GetArena() != &pbTempAllocator) {
        WsReq* copyWriter = google::protobuf::Arena::Create<WsReq>(&pbTempAllocator);
        copyWriter->CopyFrom(*initializerMapData);
        initializerMapData = copyWriter; 
    }
    transientUdToTrapTerrainSpikeShapes.clear();
    transientTrapTerrainSpikeBulletKeys.clear();
    transientTrapPassableObstacleUds.clear();
    transientUdToNpcVisionBulletResult.clear();
    /* [WARNING] 

    When running unit tests to compare a "reference battle" with a "reused battle" for "rollback-chasing determinism", any mismatch of "BodyID" (i.e. managed by "BodyManager.mBodyIDFreeListStart" in "BodyManager::AddBody" and "BodyManager::RemoveBodyInternal" if the "PhysicsSystem" instance is not re-allocated) impacts the comparison by 
    - [ContactConstraintManager::TemplatedAddContactConstraint](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/ContactConstraintManager.cpp#L1044)
    - [PhysicsSystem::JobSolveVelocityConstraints -> ContactConstraintManager::SortContacts](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/PhysicsSystem.cpp#L1421)

    , therefore the reference battle must be created with the same "BodyManager.mBodyIDFreeListStart" for fair comparison.

    Per experimental results, executing the following code snippet at the end of "BaseBattle::Clear()" fixes "FrontendTest/runTestCase6", "FrontendTest/runTestCase7" and "FrontendTest/runTestCase11", which are dedicated to testing "rollback-chasing determinism".
    
    ```
    class JPH::BodyManager {
        void BodyManager::ClearFreeList() {
	        JPH_ASSERT(0 == mNumBodies);
	        JPH_ASSERT(0 == mNumActiveBodies[(int)EBodyType::SoftBody]);
	        JPH_ASSERT(0 == mNumActiveBodies[(int)EBodyType::RigidBody]);
	        JPH_ASSERT(0 == mNumActiveCCDBodies);
	        mBodyIDFreeListStart = cBodyIDFreeListEnd;
	        int origSize = mBodySequenceNumbers.size();
	        for (int i = 0; i < origSize; i++) {
		        mBodySequenceNumbers[i] = 0;
	        }
	        mBodies.clear();
        }
    }
    ```

    Also per experimental results, "PhysicsSystem::SaveState" and "PhysicsSystem::RestoreState" would NOT help reset or align "PhysicsSystem.mBodyInterfaceLocking.mBodyManager.mBodyIDFreeListStart".
    */
    fallenDeathHeight = initializerMapData->fallen_death_height();
    if (initializerMapData->has_battle_specific_config()) {
        const BattleSpecificConfig& c = initializerMapData->battle_specific_config();
        auto* copyWriter = google::protobuf::Arena::Create<BattleSpecificConfig>(&pbTempAllocator);
        copyWriter->CopyFrom(c);
        battleSpecificConfig = copyWriter;
        characterOverrides = 0 < battleSpecificConfig->character_overrides_size() ? &battleSpecificConfig->character_overrides() : nullptr;
    }

    // The drop tables derive from "battleSpecificConfig" just parsed above, so they must be rebuilt for this
    // battle; "ensureResolvedDropOptions" is lazy because it is also reachable from the death path.
    resolvedDropOptionsReady = false;
    ensureResolvedDropOptions();

    RenderFrame* startRdf = initializerMapData->mutable_self_parsed_rdf(); // [REMINDER] Allocated in pb-arena "pbTempAllocator", because "initializerMapData" was allocated by the same arena in "void ResetStartRdf(char* inBytes, int inBytesCnt)".

    for (int i = 0; i < startRdf->players_size(); i++) {
        auto* mutablePlayer = startRdf->mutable_players(i); 
        auto ud = calcUserData(*mutablePlayer);
        auto* mutableChd = mutablePlayer->mutable_chd(); 
        auto* chConfig = getCc(mutableChd->species_id());
        mutableChd->set_mp(chConfig->mp());
        auto* ccOverride = getChOverride(ud);
        if (nullptr != ccOverride) {
            mutableChd->set_skill_tree_state(ccOverride->skill_tree_state());
            mutableChd->set_attr_powerup_state(ccOverride->attr_powerup_state());
        }
        FillInventoryFromConfig(chConfig, mutableChd, ccOverride);
        fillKinematicKnobsFromConfig(chConfig, mutableChd);
        if (0 != (mutableChd->attr_powerup_state() & ATTR_POWERUP_MAX_HP_PLUS20)) {
            if (mutableChd->hp() == chConfig->hp()) {
                mutableChd->set_hp(calcEffectiveMaxHp(chConfig, *mutableChd));
            }
        }
        if (0 != (mutableChd->attr_powerup_state() & ATTR_POWERUP_SUPER_CHARGE_PLUS1) && mutableChd->has_super_atk_gauge()) {
            const InventorySlotConfig* sg = resolveSuperAtkGaugeConfig(chConfig, mutableChd->skill_tree_state());
            const int cap = (nullptr == sg ? 0 : sg->quota());
            const int cur = mutableChd->super_atk_gauge().quota();
            if (cur < cap) mutableChd->mutable_super_atk_gauge()->set_quota(cur + 1);
        }

        if (chConfig->always_def1()) {
            mutableChd->set_remaining_def1_quota(chConfig->default_def1_quota());
        }
    }

    for (int i = 0; i < startRdf->npc_count(); i++) {
        auto* mutableNpc = startRdf->mutable_npcs(i); 
        if (globalPrimitiveConsts->terminating_character_id() == mutableNpc->id()) break;
        auto ud = calcUserData(*mutableNpc);
        auto* mutableChd = mutableNpc->mutable_chd(); 
        auto* chConfig = getCc(mutableChd->species_id());
        mutableChd->set_mp(chConfig->mp());
        auto* ccOverride = getChOverride(ud);
        if (nullptr != ccOverride) {
            mutableChd->set_skill_tree_state(ccOverride->skill_tree_state());
            mutableChd->set_attr_powerup_state(ccOverride->attr_powerup_state());
        }
        FillInventoryFromConfig(chConfig, mutableChd, ccOverride);
        fillKinematicKnobsFromConfig(chConfig, mutableChd);
        if (0 != (mutableChd->attr_powerup_state() & ATTR_POWERUP_MAX_HP_PLUS20)) {
            if (mutableChd->hp() == chConfig->hp()) {
                mutableChd->set_hp(calcEffectiveMaxHp(chConfig, *mutableChd));
            }
        }
        if (0 != (mutableChd->attr_powerup_state() & ATTR_POWERUP_SUPER_CHARGE_PLUS1) && mutableChd->has_super_atk_gauge()) {
            const InventorySlotConfig* sg = resolveSuperAtkGaugeConfig(chConfig, mutableChd->skill_tree_state());
            const int cap = (nullptr == sg ? 0 : sg->quota());
            const int cur = mutableChd->super_atk_gauge().quota();
            if (cur < cap) mutableChd->mutable_super_atk_gauge()->set_quota(cur + 1);
        }

        if (chConfig->always_def1()) {
            mutableChd->set_remaining_def1_quota(chConfig->default_def1_quota());
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "ResetStartRdf/NPC ud=" << ud << " (always_def1) initialized remaining_def1_quota=" << mutableChd->remaining_def1_quota() << std::endl;
            Debug::Log(oss.str(), DColor::Yellow);
#endif
        }
    }

    auto& trapConfigs = globalConfigConsts->trap_configs();
    for (int i = 0; i < initializerMapData->trap_config_from_tile_list_size(); i++) {
        const TrapConfigFromTiled& c = initializerMapData->trap_config_from_tile_list(i);
        const TrapConfig& tpConfig = trapConfigs.at(c.tpt());
        auto* effTrapConfigFromTiled = google::protobuf::Arena::Create<TrapConfigFromTiled>(&pbTempAllocator);
        effTrapConfigFromTiled->CopyFrom(c);

        int effCooldownRdfCount = (0 >= c.cooldown_rdf_count() ? tpConfig.default_cooldown_rdf_count() : c.cooldown_rdf_count());
        effTrapConfigFromTiled->set_cooldown_rdf_count(effCooldownRdfCount);
        uint64_t ud = calcTrapUserData(c.id());

        if (!c.has_hp()) {
            effTrapConfigFromTiled->set_hp(tpConfig.hp());
        }

        if (!c.has_gravity_factor()) {
            effTrapConfigFromTiled->set_gravity_factor(tpConfig.gravity_factor());
        }

        if (!c.has_destructible()) {
            effTrapConfigFromTiled->set_destructible(tpConfig.destructible());
        }

        if (!c.has_allows_rotation_from_phy_sys()) {
            effTrapConfigFromTiled->set_allows_rotation_from_phy_sys(tpConfig.allows_rotation_from_phy_sys());
        }

        if (!c.has_friction()) {
            if (!tpConfig.has_friction()) {
                effTrapConfigFromTiled->set_friction(globalPrimitiveConsts->default_trap_friction());
            } else {
                effTrapConfigFromTiled->set_friction(tpConfig.friction());
            }
        }

        if (!c.has_restitution()) {
            if (!tpConfig.has_restitution()) {
                effTrapConfigFromTiled->set_restitution(globalPrimitiveConsts->default_trap_restitution());
            } else {
                effTrapConfigFromTiled->set_restitution(tpConfig.restitution());
            }
        }

        if (!c.has_collider_density()) {
            if (!tpConfig.has_collider_density()) {
                effTrapConfigFromTiled->set_collider_density(cDefaultTpDensity);
            } else {
                effTrapConfigFromTiled->set_collider_density(tpConfig.collider_density());
            }
        }

        if (!c.has_bullet_team_id()) {
            if (tpConfig.has_bullet_team_id()) {
                effTrapConfigFromTiled->set_bullet_team_id(tpConfig.bullet_team_id());
            } else {
                effTrapConfigFromTiled->set_bullet_team_id(globalPrimitiveConsts->default_trap_bullet_team_id());
            }
        }

        if (globalPrimitiveConsts->tpts().conveyor_belt() == c.tpt()) {
            effTrapConfigFromTiled->set_init_not_moving(true);
        } else if (globalPrimitiveConsts->tpts().rigid_toy() == c.tpt()) {
            const Vec3 linearVel(c.init_linear_vel_x(), c.init_linear_vel_y(), c.init_linear_vel_z());
            const Vec3 precessionVel(c.init_precession_ang_vel_x(), c.init_precession_ang_vel_y(), c.init_precession_ang_vel_z());
            const bool hasPrecessionCenter = c.has_precession_center_x() && c.has_precession_center_y() && c.has_precession_center_z();
            const bool hasPrecession = hasPrecessionCenter && (0 != precessionVel.Length());
            if ((hasPrecessionCenter != (0 != precessionVel.Length()))) {
            JPH_ASSERT(false, "RigidToy requires precession_center_x/y/z and init_precession_ang_vel together");
                if (!hasPrecessionCenter) {
                    effTrapConfigFromTiled->set_init_precession_ang_vel_x(0);
                    effTrapConfigFromTiled->set_init_precession_ang_vel_y(0);
                    effTrapConfigFromTiled->set_init_precession_ang_vel_z(0);
                }
            }
            if (hasPrecession && 0 != linearVel.Length()) {
            JPH_ASSERT(false, "RigidToy init_linear_vel and precession are mutually exclusive");
                effTrapConfigFromTiled->set_init_precession_ang_vel_x(0);
                effTrapConfigFromTiled->set_init_precession_ang_vel_y(0);
                effTrapConfigFromTiled->set_init_precession_ang_vel_z(0);
            }
            if (c.has_limit_1() && c.has_limit_2()) {
                JPH_ASSERT(c.limit_1() <= c.limit_2());
                effTrapConfigFromTiled->set_limit_1(DegreesToRadians(c.limit_1()));
                effTrapConfigFromTiled->set_limit_2(DegreesToRadians(c.limit_2()));
            }
            if (c.has_precession_limit_1() && c.has_precession_limit_2()) {
                JPH_ASSERT(c.precession_limit_1() <= c.precession_limit_2());
                effTrapConfigFromTiled->set_precession_limit_1(DegreesToRadians(c.precession_limit_1()));
                effTrapConfigFromTiled->set_precession_limit_2(DegreesToRadians(c.precession_limit_2()));
            } else {
                effTrapConfigFromTiled->clear_precession_limit_1();
                effTrapConfigFromTiled->clear_precession_limit_2();
            }
            if (c.has_linear_limit_1() && c.has_linear_limit_2()) {
                JPH_ASSERT(c.linear_limit_1() <= c.linear_limit_2());
            } else {
                effTrapConfigFromTiled->clear_linear_limit_1();
                effTrapConfigFromTiled->clear_linear_limit_2();
            }
        }
        trapConfigFromTileDict[c.id()] = effTrapConfigFromTiled;
        
        if (effTrapConfigFromTiled->has_barrier_attr() && 0 < effTrapConfigFromTiled->damage_providing_sections_size()) {
            const BarrierColliderAttr& barrierAttr = effTrapConfigFromTiled->barrier_attr();
            if (0 < barrierAttr.provides_damage()) {
                auto& trapSpikeShapes = transientUdToTrapTerrainSpikeShapes[ud];
                trapSpikeShapes.clear();
                for (int sectionIndex = 0; sectionIndex < effTrapConfigFromTiled->damage_providing_sections_size(); ++sectionIndex) {
                    const SerializableConvexPolygon& convexPolygon = effTrapConfigFromTiled->damage_providing_sections(sectionIndex);
                    Vec3 slopeEdgeNorm(0, 0, 0);
                    Vec3 anchorPos;
                    Quat anchorQ;
                    Shape::ShapeResult shapeResult;
                    const Shape* bodyShape = calcBodyShapeFromSerializedInput(&convexPolygon, anchorPos, anchorQ, slopeEdgeNorm, shapeResult);
                    if (shapeResult.IsValid()) {
                        trapSpikeShapes.emplace_back(new RotatedTranslatedShape(anchorPos, anchorQ, bodyShape));
                    } else {
                        JPH_ASSERT(false, "calcBodyShapeFromSerializedInput failed for a trap's damage-providing section");
                        // Bullet section indices index this vector directly, so keep it a valid prefix.
                        break;
                    }
                }
            }
        }
    }

    topoSortTriggerConfigFromTiledList(initializerMapData);

    for (int i = 0; i < startRdf->dynamic_trap_count(); i++) {
        Trap* tp = startRdf->mutable_dynamic_traps(i);
        if (globalPrimitiveConsts->terminating_trap_id() == tp->id()) break;
        JPH_ASSERT(trapConfigs.count(tp->tpt()));
        auto& defaultC = trapConfigs.at(tp->tpt());
        tp->set_q_x(0);
        tp->set_q_y(0);
        tp->set_q_z(0);
        tp->set_q_w(1);
        Vec3 initVel(defaultC.default_linear_speed(), 0, 0);
        
        auto itTrapCfg = trapConfigFromTileDict.find(tp->id());
        if (itTrapCfg == trapConfigFromTileDict.end()) continue;
        const TrapConfigFromTiled* c = itTrapCfg->second;
        tp->set_hp(c->hp());
        tp->set_team_id(c->bullet_team_id());
        tp->set_x(c->init_x());
        tp->set_y(c->init_y());
        tp->set_z(c->init_z());
        if (!(0 == c->init_q_x() && 0 == c->init_q_y() && 0 == c->init_q_z() && 0 == c->init_q_w())) {
            Quat initQ(c->init_q_x(), c->init_q_y(), c->init_q_z(), c->init_q_w());
            tp->set_q_x(initQ.GetX());
            tp->set_q_y(initQ.GetY());
            tp->set_q_z(initQ.GetZ());
            tp->set_q_w(initQ.GetW());
        }
        
        if (!c->init_not_moving()) {
            if (0 != c->init_linear_vel_x() || 0 != c->init_linear_vel_y() || 0 != c->init_linear_vel_z()) {
                initVel.Set(c->init_linear_vel_x(), c->init_linear_vel_y(), c->init_linear_vel_z());
                tp->set_vel_x(initVel.GetX());
                tp->set_vel_y(initVel.GetY());
                tp->set_vel_z(initVel.GetZ());
            }
        } else {
            tp->set_trap_state(TrapState::TpIdle);
            tp->set_vel_x(0);
            tp->set_vel_y(0);
            tp->set_vel_z(0);
        }

        if (globalPrimitiveConsts->tpts().rigid_toy() == tp->tpt()) {
            tp->set_vel_x(0);
            tp->set_vel_y(0);
            tp->set_vel_z(0);
            tp->set_ang_vel_x(0);
            tp->set_ang_vel_y(0);
            tp->set_ang_vel_z(0);
            tp->set_trap_state((c->init_not_spin() && c->init_not_com_move()) ? TrapState::TpIdle : TrapState::TpWalking);
            tp->set_frames_in_trap_state(0);
        }
    }

    playersCnt = startRdf->players_size();
    startingTriggerCnt = startRdf->trigger_count();
    startingTrapCnt = startRdf->dynamic_trap_count();
    uint32_t maxAuthoredTrapId = 0;
    for (int i = 0; i < startingTrapCnt; i++) {
        maxAuthoredTrapId = std::max(maxAuthoredTrapId, startRdf->dynamic_traps(i).id());
    }
    startRdf->set_trap_id_counter(std::max(startRdf->trap_id_counter(), maxAuthoredTrapId + 1));
    startingTrapCapacity = startingTrapCnt;
    allConfirmedMask = (U64_1 << playersCnt) - 1;

    auto stRdfId = startRdf->id();
    while (rdfBuffer.EdFrameId <= stRdfId) {
        int gapRdfId = rdfBuffer.EdFrameId;
        RenderFrame* holder = rdfBuffer.DryPut();
        preallocateRdfArrays(holder);
        CopyRdf(startRdf, holder);
        holder->set_id(gapRdfId);
        initTriggerMainAndSubCycles(holder);
    }

    while (stepResultBuffer.EdFrameId <= stRdfId) {
        StepResult* stepResult = stepResultBuffer.DryPut();
        ResetStepResult(stepResult);
    }

    RenderFrame* effStartRdf = rdfBuffer.GetByFrameId(stRdfId);
#ifndef NDEBUG
    if (nullptr == effStartRdf) {
        std::ostringstream oss;
        oss << "The effStartRdf is NULL for stRdfId=" << stRdfId << ", rdfBuffer bounds [StFrameId=" << rdfBuffer.StFrameId << ", EdFrameId=" << rdfBuffer.EdFrameId << ")";
        Debug::Log(oss.str(), DColor::Orange);
    }
#endif
    if (frameLogEnabled) {
        while (frameLogBuffer.EdFrameId <= stRdfId) {
            int gapRdfId = frameLogBuffer.EdFrameId;
            FrameLog* holder = frameLogBuffer.DryPut();
            holder->unsafe_arena_set_allocated_rdf(effStartRdf);
        }
    }

    mNextRdfBulletIdCounter = effStartRdf->bullet_id_counter();
    mNextRdfBulletCount = effStartRdf->bullet_count();

    mNextRdfNpcIdCounter = effStartRdf->npc_id_counter();
    mNextRdfNpcCount = effStartRdf->npc_count();

    mNextRdfPickableIdCounter = effStartRdf->pickable_id_counter();
    mNextRdfPickableCount = effStartRdf->pickable_count();

    mNextRdfTrapIdCounter = effStartRdf->trap_id_counter();
    mNextRdfTriggerCount = effStartRdf->trigger_count();

    mNextRdfDynamicTrapCount = effStartRdf->dynamic_trap_count();

    ResetPeerInactiveState();
    prefabbedInputList.assign(playersCnt, 0);
    playerInputFrontIds.assign(playersCnt, 0);
    playerInputFronts.assign(playersCnt, 0);
    playerInputFrontIdsSorted.clear();

    int staticColliderId = 1;
    staticColliderBodyIDs.clear();
    staticColliderUdToBodyID.clear();
    for (int i = 0; i < initializerMapData->serialized_barriers_size(); i++) {
        SerializedBarrierCollider* barrier = initializerMapData->mutable_serialized_barriers(i);
        const BarrierColliderAttr& barrierAttr = barrier->attr(); 
        SerializableConvexPolygon* convexPolygon = barrier->mutable_polygon();
        const uint64_t staticColliderUd = calcStaticColliderUserData(staticColliderId); // As [BodyManager::AddBody](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Body/BodyManager.cpp#L285) maintains "BodyID" counting by , in rollback netcode with a reused "BaseBattle" instance, even the same "static collider" might NOT get the same "BodyID" at different battles, we MUST use custom ids to distinguish "Body" instances!

        if (barrierAttr.provides_slip_jump()) {
            transientSlipJumpableUds.insert(staticColliderUd);
        }
        if (barrierAttr.prohibits_wall_grabbing()) {
            transientWallGrabProhibitingUds.insert(staticColliderUd);
        }
        if (barrierAttr.provides_hard_pushback()) {
            // The map parser sets this bit for "Obstacle" layer shapes: characters and bullets
            // still collide, whereas dynamic traps are rejected in OnContactValidate.
            transientTrapPassableObstacleUds.insert(staticColliderUd);
        }
        const BodyID* newBodyID = nullptr;
        Vec3 anchorPos;
        Quat anchorQ;
        Vec3 slopeEdgeNorm(0, 0, 0), slopeOutwardNorm(0, 0, 0);
        Shape::ShapeResult shapeResult;
        const Shape* bodyShape = calcBodyShapeFromSerializedInput(convexPolygon, anchorPos, anchorQ, slopeEdgeNorm, shapeResult);
        if (!shapeResult.IsValid()) {
            JPH_ASSERT(false, "calcBodyShapeFromSerializedInput failed for a barrier");
            continue;
        }

        if (convexPolygon->is_box()) {
            if (0 < barrierAttr.provides_damage()) {
                transientUdToTerrainSpikeShape[staticColliderUd] = bodyShape;
                addNewTerrainSpikeToNextFrame(effStartRdf->id(), anchorPos, anchorQ, effStartRdf, staticColliderUd, globalPrimitiveConsts->default_trap_bullet_team_id());
            } else {
                /*
                    "Body" and "BodyCreationSettings" will handle lifecycle of the following "bodyShape", i.e.
                    - by "RefConst<Shape> Body::mShape" (note that "Body" does NOT hold a member variable "BodyCreationSettings") or
                    - by "RefConst<ShapeSettings> BodyCreationSettings::mShape".

                    See "<proj-root>/JoltBindings/RefConst_destructor_trick.md" for details.
                */
                const BoxShape* boxShape = static_cast<const BoxShape*>(bodyShape);
                BodyCreationSettings bodyCreationSettings(boxShape, anchorPos, anchorQ, EMotionType::Static, MyObjectLayers::NON_MOVING);
                bodyCreationSettings.mUserData = staticColliderUd;
                bodyCreationSettings.mFriction = globalPrimitiveConsts->default_barrier_friction();
                bodyCreationSettings.mRestitution = globalPrimitiveConsts->default_barrier_restitution();
                if (barrierAttr.provides_stairs_n()) {
                    transientUdToStairsN[staticColliderUd] = anchorQ * cYAxis;
                }
                Body* body = biNoLock->CreateBody(bodyCreationSettings);
                newBodyID = &(body->GetID());
                staticColliderBodyIDs.push_back(*newBodyID);
                const AABox& bodyAABB = body->GetWorldSpaceBounds();
                if (bodyAABB.mMin.GetY() < fallenDeathHeight) {
                    fallenDeathHeight = bodyAABB.mMin.GetY(); 
                }
            }
        } else {
            slopeOutwardNorm = (cTurn90DegsAroundZAxis * slopeEdgeNorm);
            if (0 > slopeOutwardNorm.GetY()) {
                slopeOutwardNorm = -slopeOutwardNorm;
            }
            BodyCreationSettings bodyCreationSettings(bodyShape, anchorPos, Quat::sIdentity(), EMotionType::Static, MyObjectLayers::NON_MOVING);
            bodyCreationSettings.mUserData = staticColliderUd;
            bodyCreationSettings.mRestitution = globalPrimitiveConsts->default_barrier_restitution();
            bodyCreationSettings.mFriction = 5.0f*globalPrimitiveConsts->default_barrier_friction();
            
            if (barrierAttr.provides_stairs_p()) {
                transientUdToStairsP[staticColliderUd] = slopeOutwardNorm;
            } else {
                transientUdToSlope[staticColliderUd] = slopeOutwardNorm;
            }

            Body* body = biNoLock->CreateBody(bodyCreationSettings);
            newBodyID = &(body->GetID());
            staticColliderBodyIDs.push_back(*newBodyID);
            const AABox& bodyAABB = body->GetWorldSpaceBounds();
            if (bodyAABB.mMin.GetY() < fallenDeathHeight) {
                fallenDeathHeight = bodyAABB.mMin.GetY(); 
            }
        }

        if (nullptr != newBodyID) {
            staticColliderUdToBodyID[staticColliderUd] = newBodyID;
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "The " << i + 1 << "-th static collider with ud=" << staticColliderUd << ", isBox=" << convexPolygon->is_box() << ", anchorPos=(" << anchorPos.GetX() << ", " << anchorPos.GetY() << "), slopeOutwardNorm=(" << slopeOutwardNorm.GetX() << ", " << slopeOutwardNorm.GetY() << "), bodyID=" << newBodyID->GetIndexAndSequenceNumber() << ", isStairsP=" << transientUdToStairsP.count(staticColliderUd) << ", isStairsN=" << transientUdToStairsN.count(staticColliderUd) << ", isSlipJumpable=" << transientSlipJumpableUds.count(staticColliderUd) << ":\n\t";
            for (int pi = 0; pi < convexPolygon->points_size(); pi++) {
                auto& p = convexPolygon->points(pi);
                auto x = p.x();
                auto y = p.y();
                oss << "(" << x << "," << y << ") ";
            }
            Debug::Log(oss.str(), DColor::Orange);
#endif
            staticColliderId++;
        }
    }

    auto layerState = biNoLock->AddBodiesPrepare(staticColliderBodyIDs.data(), staticColliderBodyIDs.size());
    biNoLock->AddBodiesFinalize(staticColliderBodyIDs.data(), staticColliderBodyIDs.size(), layerState, EActivation::DontActivate);

    phySys->OptimizeBroadPhase();

    transientUdToCurrPlayer.reserve(playersCnt);
    transientUdToNextPlayer.reserve(playersCnt);
    transientUdToCurrNpc.reserve(globalPrimitiveConsts->default_prealloc_npc_capacity());
    transientUdToNextNpc.reserve(globalPrimitiveConsts->default_prealloc_npc_capacity());
    transientUdToNpcVisionBulletResult.reserve(globalPrimitiveConsts->default_prealloc_npc_capacity());
    transientUdToCurrBl.reserve(globalPrimitiveConsts->default_prealloc_bullet_capacity());
    transientUdToNextBl.reserve(globalPrimitiveConsts->default_prealloc_bullet_capacity());
    pendingMeleeSelfStuns.resize(globalPrimitiveConsts->default_prealloc_bullet_capacity());
    pendingShopOpens.resize(REFLECTING_POOL_OPEN_REQUEST_CAPACITY);
    transientUdToCurrTrap.reserve(globalPrimitiveConsts->default_prealloc_trap_capacity());
    transientUdToNextTrap.reserve(globalPrimitiveConsts->default_prealloc_trap_capacity());
    transientUdToCurrTrigger.reserve(globalPrimitiveConsts->default_prealloc_trigger_capacity());
    transientUdToNextTrigger.reserve(globalPrimitiveConsts->default_prealloc_trigger_capacity());
    transientUdToCurrPickable.reserve(globalPrimitiveConsts->default_prealloc_pickable_capacity());
    transientUdToNextPickable.reserve(globalPrimitiveConsts->default_prealloc_pickable_capacity());
    transientUdToChCollider.reserve(playersCnt + globalPrimitiveConsts->default_prealloc_npc_capacity());
    transientUdToBodyID.reserve(cMaxBodies);
    transientUdToTpCollider.reserve(globalPrimitiveConsts->default_prealloc_trap_capacity());
    transientUdToConstraintHelperBodyID.reserve(globalPrimitiveConsts->default_prealloc_trap_capacity());
    transientUdToConstraintHelperBody.reserve(globalPrimitiveConsts->default_prealloc_trap_capacity());
    transientUdToCollisionUdHolder.reserve(cMaxBodies);
    transientUdToInputInducedMotion.reserve(playersCnt + globalPrimitiveConsts->default_prealloc_npc_capacity());
    transientOffenderUdToSuperAtkGaugeInc.reserve(playersCnt + globalPrimitiveConsts->default_prealloc_npc_capacity());
    transientOffenderUdToBeatsCntInc.reserve(playersCnt + globalPrimitiveConsts->default_prealloc_npc_capacity());
    transientTrapTerrainSpikeBulletKeys.reserve(globalPrimitiveConsts->default_prealloc_bullet_capacity());
    transientSpringUds.reserve(cMaxBodies);
    transientSlipJumpableUds.reserve(cMaxBodies);
    transientTrapPassableObstacleUds.reserve(cMaxBodies);
    transientWallGrabProhibitingUds.reserve(cMaxBodies);
    transientUdToSlope.reserve(cMaxBodies);
    transientUdToStairsP.reserve(cMaxBodies);
    transientUdToStairsN.reserve(cMaxBodies);
    if (transientSeenPlayerUdsPerPkSlot.size() < (size_t)globalPrimitiveConsts->default_prealloc_pickable_capacity()) {
        transientSeenPlayerUdsPerPkSlot.resize((size_t)globalPrimitiveConsts->default_prealloc_pickable_capacity());
        for (auto& oneSlotSeenPlayerUds : transientSeenPlayerUdsPerPkSlot) oneSlotSeenPlayerUds.reserve(8); // one entry per player at most
    }
    transientFulfilledTriggerIds.clear();
    transientFulfilledTriggerIds.reserve(cPreallocFulfilledTriggerCnt);

    safeDeactiviatedPosition = Vec3(65535.0, -65535.0, 0);

    effStartRdf->set_bullet_id_counter(mNextRdfBulletIdCounter.load());
    effStartRdf->set_bullet_count(mNextRdfBulletCount.load());

    return true;
}

bool BaseBattle::initTriggerMainAndSubCycles(RenderFrame* startRdf) {
    std::unordered_map<uint32_t, uint64_t> collectedPublishingMaskUponExhausted;
    std::unordered_map<uint32_t, uint64_t> collectedDemandedMask;

    for (int i = 0; i < startRdf->npc_count(); ++i) {
        NpcCharacterDownsync* npc = startRdf->mutable_npcs(i);
        if (globalPrimitiveConsts->terminating_character_id() == npc->id()) break;
        auto targetTriggerId = npc->publishing_to_trigger_id_upon_exhausted();
        if (globalPrimitiveConsts->terminating_trigger_id() == targetTriggerId) continue;
        JPH_ASSERT(triggerConfigFromTileDict.count(targetTriggerId));
        auto* targetTriggerConfigFromTile = triggerConfigFromTileDict.at(targetTriggerId);
        if (!collectedPublishingMaskUponExhausted.count(targetTriggerId)) {
            collectedPublishingMaskUponExhausted[targetTriggerId] = 1;
        } else {
            if (globalPrimitiveConsts->trts().flip_flop() == targetTriggerConfigFromTile->trt()) {
                collectedPublishingMaskUponExhausted[targetTriggerId] = 1;
            } else {
                collectedPublishingMaskUponExhausted[targetTriggerId] <<= 1;
            }
        }

        npc->set_publishing_mask_upon_exhausted(collectedPublishingMaskUponExhausted[targetTriggerId]);
        collectedDemandedMask[targetTriggerId] |= collectedPublishingMaskUponExhausted[targetTriggerId];
    }

    auto& triggerConfigs = globalConfigConsts->trigger_configs();
    for (auto& [triggerId, triggerConfigFromTile] : triggerConfigFromTileDict) {
        auto targetTriggerId = triggerConfigFromTile->publishing_to_trigger_id_upon_exhausted();
        if (globalPrimitiveConsts->terminating_trigger_id() == targetTriggerId) {
            continue;
        }

        if (!collectedPublishingMaskUponExhausted.count(targetTriggerId)) {
            collectedPublishingMaskUponExhausted[targetTriggerId] = 1;
        } else {
            JPH_ASSERT(triggerConfigFromTileDict.count(targetTriggerId));
            auto* targetTriggerConfigFromTile = triggerConfigFromTileDict.at(targetTriggerId);
            if (globalPrimitiveConsts->trts().flip_flop() == targetTriggerConfigFromTile->trt()) {
                collectedPublishingMaskUponExhausted[targetTriggerId] = 1;
            } else {
                collectedPublishingMaskUponExhausted[targetTriggerId] <<= 1;
            }
        }

        triggerConfigFromTile->set_publishing_mask_upon_exhausted(collectedPublishingMaskUponExhausted[targetTriggerId]);
        collectedDemandedMask[targetTriggerId] |= collectedPublishingMaskUponExhausted[targetTriggerId];
    }
    
    for (int i = 0; i < startRdf->trigger_count(); ++i) {
        Trigger* tr = startRdf->mutable_triggers(i);
        if (globalPrimitiveConsts->terminating_trigger_id() == tr->id()) break;
        tr->set_state(TriggerState::TrReady);
        tr->set_main_cycle_mask_to_fulfill(1UL); // Meets the need by far
        if (globalPrimitiveConsts->trts().flip_flop() == tr->trt()) {
            tr->set_sub_cycle_mask_to_fulfill(1UL);
            continue;
        }

        auto itTriggerCfg3 = triggerConfigFromTileDict.find(tr->id());
        if (itTriggerCfg3 != triggerConfigFromTileDict.end()) {
            auto* triggerConfigFromTile = itTriggerCfg3->second;
        auto& triggerConfig = triggerConfigs.at(triggerConfigFromTile->trt());
            if (!triggerConfigFromTile->has_sub_cycle_driven()) {
                triggerConfigFromTile->set_sub_cycle_driven(triggerConfig.sub_cycle_driven());
            }

            if (0 < triggerConfigFromTile->character_spawner_time_seq_size() || 0 < triggerConfigFromTile->pickable_spawner_time_seq_size()) {
                triggerConfigFromTile->set_spawnable(true);
            }

            if (!collectedDemandedMask.count(tr->id())) {
                tr->set_sub_cycle_mask_to_fulfill(0);
            } else {
                tr->set_sub_cycle_mask_to_fulfill(collectedDemandedMask[tr->id()]);
            }
            triggerConfigFromTile->set_cached_sub_cycle_mask_to_fulfill(tr->sub_cycle_mask_to_fulfill());

            if (triggerConfigFromTile->spawnable()) {
                JPH_ASSERT(globalPrimitiveConsts->terminating_trigger_id() != triggerConfigFromTile->publishing_to_trigger_id_upon_exhausted()); // [WARNING] Must have, otherwise wouldn't fire
                tr->set_main_cycle_mask_to_fulfill(1); // [WARNING] There should be no other trigger that publishes to a "directNpcSpawnerTrt", regardless of any malformatted config.
            }

            tr->set_topo_lv(triggerConfigFromTile->topo_lv());
            tr->set_quota(triggerConfigFromTile->quota());
            tr->set_bullet_team_id(triggerConfigFromTile->bullet_team_id());
        }
    }

    return true;
}

bool BaseBattle::isInJumpStartup(const CharacterDownsync& cd, const CharacterConfig* cc) {
    int effProactiveJumpStartupFrames = (InAirIdle1ByWallJump == cd.ch_state() ? cc->wall_jump_frames_to_recover() : cc->jump_startup_frames());
    if (0 >= effProactiveJumpStartupFrames) {
        effProactiveJumpStartupFrames = 4; // A default
    }
    return proactiveJumpingSet.count(cd.ch_state()) && (effProactiveJumpStartupFrames > cd.frames_in_ch_state());
}

bool BaseBattle::isInBlownUpStartup(const CharacterDownsync& cd, const CharacterConfig* cc) {
    int effProactiveJumpStartupFrames = cc->jump_startup_frames();
    if (0 >= effProactiveJumpStartupFrames) {
        effProactiveJumpStartupFrames = 4; // A default
    }
    return BlownUp1 == cd.ch_state() && (effProactiveJumpStartupFrames > cd.frames_in_ch_state());
}

bool BaseBattle::isJumpStartupJustEnded(const CharacterDownsync& currChd, const CharacterDownsync* nextChd, const CharacterConfig* cc) {
    int effProactiveJumpStartupFrames = (InAirIdle1ByWallJump == currChd.ch_state() ? cc->wall_jump_frames_to_recover() : cc->jump_startup_frames());
    if (0 >= effProactiveJumpStartupFrames) {
        effProactiveJumpStartupFrames = 4; // A default
    }
    bool yes1 = currChd.ch_state() == nextChd->ch_state();
    bool yes2 = proactiveJumpingSet.count(currChd.ch_state());
    return (yes1 && yes2 && (effProactiveJumpStartupFrames > currChd.frames_in_ch_state()) && (effProactiveJumpStartupFrames <= nextChd->frames_in_ch_state()));
}

void BaseBattle::grantDodgeFrames(const CharacterConfig* cc, CharacterDownsync* nextChd, int& outNewEffDodgeRdfCnt) {
    const int32_t configuredDodgeRdfCount = cc->dodged_frames_invincible();
    if (0 >= configuredDodgeRdfCount) return;
    outNewEffDodgeRdfCnt = std::max(
                                    std::max(nextChd->frames_invincible(), nextChd->frames_to_omit_soft_pushback())
                                    , configuredDodgeRdfCount
                                 );
}

bool BaseBattle::shouldGrantDodgeByBulletHit(const CharacterDownsync& currChd, const uint64_t udtLhs, const Bullet& rhsCurrBl, const CharacterConfig* cc, const BulletConfig** outDodgeBulletConfig) const {
    if (UDT_PLAYER != udtLhs) return false;
    const bool isAirDashing = (InAirDashing == currChd.ch_state());
    if (Dashing != currChd.ch_state() && Sliding != currChd.ch_state() && !isAirDashing) return false;
    // Ground dashes/slides need a supporting foothold; an air dash is airborne by definition.
    if (!isAirDashing && 0 == currChd.ground_ud()) return false;
    if (0 < currChd.frames_invincible()) return false;
    if (BulletState::Active != rhsCurrBl.bl_state()) return false;
    if (currChd.bullet_team_id() == rhsCurrBl.team_id()) return false;
    if (rhsCurrBl.for_ally()) return false;
    if (0 >= cc->dodged_frames_invincible()) return false;

    if (globalPrimitiveConsts->no_skill() == currChd.active_skill_id() || globalPrimitiveConsts->no_skill_hit() == currChd.active_skill_hit()) return false;
    const Skill* skill = nullptr;
    const BulletConfig* bc = nullptr;
    FindBulletConfig(currChd.active_skill_id(), currChd.active_skill_hit(), skill, bc, globalConfigConsts->skill_configs());
    if (nullptr == skill || nullptr == bc) return false;
    // The dodge window covers the dash/slide startup and the first half of its active frames: the
    // state must not have moved into the second half of the active window yet. Startup is included
    // so the dash can still dodge a bullet after its StartupInvincibleFrames protection has elapsed
    // but before the active frames begin (the "0 < frames_invincible" guard above already skips the
    // grant while the startup i-frames are still active). The window's end frame is configurable via
    // "BulletConfig.dodgeable_ed_frame" (absolute, exclusive); unset (0) keeps the legacy default of
    // "startup_frames + active_frames / 2".
    const int defaultDodgeableEdFrame = bc->startup_frames() + bc->active_frames() / 2;
    const int dodgeableEdFrame = (0 < bc->dodgeable_ed_frame() ? bc->dodgeable_ed_frame() : defaultDodgeableEdFrame);
    if (currChd.frames_in_ch_state() >= dodgeableEdFrame) return false;
    if (nullptr != outDodgeBulletConfig) *outDodgeBulletConfig = bc;
    return true;
}

void BaseBattle::jamBtnHolding(CharacterDownsync* nextChd) {
    /* [REMINDER]

    The magic constant "globalPrimitiveConsts->jammed_btn_holding_rdf_cnt()" is ONLY used for better peer command prediction in "FrontendBattle::regulateCmdBeforeRender(...)".
    */
    if (0 < nextChd->btn_a_holding_rdf_cnt()) {
        nextChd->set_btn_a_holding_rdf_cnt(globalPrimitiveConsts->jammed_btn_holding_rdf_cnt());
    }
    if (0 < nextChd->btn_b_holding_rdf_cnt()) {
        nextChd->set_btn_b_holding_rdf_cnt(globalPrimitiveConsts->jammed_btn_holding_rdf_cnt());
    }
    if (0 < nextChd->btn_c_holding_rdf_cnt()) {
        nextChd->set_btn_c_holding_rdf_cnt(globalPrimitiveConsts->jammed_btn_holding_rdf_cnt());
    }
    if (0 < nextChd->btn_d_holding_rdf_cnt()) {
        nextChd->set_btn_d_holding_rdf_cnt(globalPrimitiveConsts->jammed_btn_holding_rdf_cnt());
    }
    if (0 < nextChd->btn_e_holding_rdf_cnt()) {
        nextChd->set_btn_e_holding_rdf_cnt(globalPrimitiveConsts->jammed_btn_holding_rdf_cnt());
    }
    if (0 < nextChd->btn_f_holding_rdf_cnt()) {
        nextChd->set_btn_f_holding_rdf_cnt(globalPrimitiveConsts->jammed_btn_holding_rdf_cnt());
    }
    if (0 < nextChd->btn_l_holding_rdf_cnt()) {
        nextChd->set_btn_l_holding_rdf_cnt(globalPrimitiveConsts->jammed_btn_holding_rdf_cnt());
    }
    if (0 < nextChd->btn_r_holding_rdf_cnt()) {
        nextChd->set_btn_r_holding_rdf_cnt(globalPrimitiveConsts->jammed_btn_holding_rdf_cnt());
    }
}

void BaseBattle::updateBtnHoldingByInput(const CharacterDownsync& currChd, const InputFrameDecoded& decodedInputHolder, CharacterDownsync* nextChd) {
    if (0 == decodedInputHolder.btn_a_level()) {
        nextChd->set_btn_a_holding_rdf_cnt(0);
    } else if (globalPrimitiveConsts->jammed_btn_holding_rdf_cnt() != currChd.btn_a_holding_rdf_cnt() && 0 < decodedInputHolder.btn_a_level()) {
        nextChd->set_btn_a_holding_rdf_cnt(currChd.btn_a_holding_rdf_cnt() + 1);
        if (nextChd->btn_a_holding_rdf_cnt() > globalPrimitiveConsts->max_btn_holding_rdf_cnt()) {
            nextChd->set_btn_a_holding_rdf_cnt(globalPrimitiveConsts->max_btn_holding_rdf_cnt());
        }
    }

    if (0 == decodedInputHolder.btn_b_level()) {
        nextChd->set_btn_b_holding_rdf_cnt(0);
    } else if (globalPrimitiveConsts->jammed_btn_holding_rdf_cnt() != currChd.btn_b_holding_rdf_cnt() && 0 < decodedInputHolder.btn_b_level()) {
        nextChd->set_btn_b_holding_rdf_cnt(currChd.btn_b_holding_rdf_cnt() + 1);
        if (nextChd->btn_b_holding_rdf_cnt() > globalPrimitiveConsts->max_btn_holding_rdf_cnt()) {
            nextChd->set_btn_b_holding_rdf_cnt(globalPrimitiveConsts->max_btn_holding_rdf_cnt());
        }
    }

    if (0 == decodedInputHolder.btn_c_level()) {
        nextChd->set_btn_c_holding_rdf_cnt(0);
    } else if (globalPrimitiveConsts->jammed_btn_holding_rdf_cnt() != currChd.btn_c_holding_rdf_cnt() && 0 < decodedInputHolder.btn_c_level()) {
        nextChd->set_btn_c_holding_rdf_cnt(currChd.btn_c_holding_rdf_cnt() + 1);
        if (nextChd->btn_c_holding_rdf_cnt() > globalPrimitiveConsts->max_btn_holding_rdf_cnt()) {
            nextChd->set_btn_c_holding_rdf_cnt(globalPrimitiveConsts->max_btn_holding_rdf_cnt());
        }
    }

    if (0 == decodedInputHolder.btn_d_level()) {
        nextChd->set_btn_d_holding_rdf_cnt(0);
    } else if (globalPrimitiveConsts->jammed_btn_holding_rdf_cnt() != currChd.btn_d_holding_rdf_cnt() && 0 < decodedInputHolder.btn_d_level()) {
        nextChd->set_btn_d_holding_rdf_cnt(currChd.btn_d_holding_rdf_cnt() + 1);
        if (nextChd->btn_d_holding_rdf_cnt() > globalPrimitiveConsts->max_btn_holding_rdf_cnt()) {
            nextChd->set_btn_d_holding_rdf_cnt(globalPrimitiveConsts->max_btn_holding_rdf_cnt());
        }
    }

    if (0 == decodedInputHolder.btn_e_level()) {
        nextChd->set_btn_e_holding_rdf_cnt(0);
    } else if (globalPrimitiveConsts->jammed_btn_holding_rdf_cnt() != currChd.btn_e_holding_rdf_cnt() && 0 < decodedInputHolder.btn_e_level()) {
        nextChd->set_btn_e_holding_rdf_cnt(currChd.btn_e_holding_rdf_cnt() + 1);
        if (nextChd->btn_e_holding_rdf_cnt() > globalPrimitiveConsts->max_btn_holding_rdf_cnt()) {
            nextChd->set_btn_e_holding_rdf_cnt(globalPrimitiveConsts->max_btn_holding_rdf_cnt());
        }
    }

    if (0 == decodedInputHolder.btn_f_level()) {
        nextChd->set_btn_f_holding_rdf_cnt(0);
    } else if (globalPrimitiveConsts->jammed_btn_holding_rdf_cnt() != currChd.btn_f_holding_rdf_cnt() && 0 < decodedInputHolder.btn_f_level()) {
        nextChd->set_btn_f_holding_rdf_cnt(currChd.btn_f_holding_rdf_cnt() + 1);
        if (nextChd->btn_f_holding_rdf_cnt() > globalPrimitiveConsts->max_btn_holding_rdf_cnt()) {
            nextChd->set_btn_f_holding_rdf_cnt(globalPrimitiveConsts->max_btn_holding_rdf_cnt());
        }
    }

    if (0 == decodedInputHolder.btn_l_level()) {
        nextChd->set_btn_l_holding_rdf_cnt(0);
    } else if (globalPrimitiveConsts->jammed_btn_holding_rdf_cnt() != currChd.btn_l_holding_rdf_cnt() && 0 < decodedInputHolder.btn_l_level()) {
        nextChd->set_btn_l_holding_rdf_cnt(currChd.btn_l_holding_rdf_cnt() + 1);
        if (nextChd->btn_l_holding_rdf_cnt() > globalPrimitiveConsts->max_btn_holding_rdf_cnt()) {
            nextChd->set_btn_l_holding_rdf_cnt(globalPrimitiveConsts->max_btn_holding_rdf_cnt());
        }
    }

    if (0 == decodedInputHolder.btn_r_level()) {
        nextChd->set_btn_r_holding_rdf_cnt(0);
    } else if (globalPrimitiveConsts->jammed_btn_holding_rdf_cnt() != currChd.btn_r_holding_rdf_cnt() && 0 < decodedInputHolder.btn_r_level()) {
        nextChd->set_btn_r_holding_rdf_cnt(currChd.btn_r_holding_rdf_cnt() + 1);
        if (nextChd->btn_r_holding_rdf_cnt() > globalPrimitiveConsts->max_btn_holding_rdf_cnt()) {
            nextChd->set_btn_r_holding_rdf_cnt(globalPrimitiveConsts->max_btn_holding_rdf_cnt());
        }
    }
}

void BaseBattle::prepareJumpStartup(const int currRdfId, const CharacterDownsync& currChd, const bool currIsFlying, const uint64_t currChdUd, const MassProperties& massProps, const Vec3& currChdFacing, const int patternId, CharacterDownsync* nextChd, const bool currEffInAir, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, const bool currParalyzed, const CH_COLLIDER_T* chCollider, const bool currInJumpStartup, const bool currDashing, InputInducedMotion* ioInputInducedMotion) {
    // The pattern slot decides the kind of jump: "pattern_a" is a normal/wall jump, "pattern_down_a" a slip jump, and
    // any other pattern claiming the tick means no jump at all.
    const bool jumpTriggered = (globalPrimitiveConsts->pattern_a() == patternId);
    const bool slipJumpTriggered = (globalPrimitiveConsts->pattern_down_a() == patternId);

    if (0 < currChd.frames_to_recover()) {
        return;
    }

    if (TransformingInto == currChd.ch_state() || TransformingInto == nextChd->ch_state()) {
        return;
    }

    if (currParalyzed) {
        return;
    }

    if (0 == cc->jump_acc_mag_y()) {
        return;
    }

    bool currOrNextInSlipJump = (InAirIdle1BySlipJump == currChd.ch_state() || InAirIdle1BySlipJump == nextChd->ch_state());
    if ((jumpTriggered || currInJumpStartup) && !currOrNextInSlipJump) {
        if ((OnWallIdle1 == currChd.ch_state() && jumpTriggered) || (InAirIdle1ByWallJump == currChd.ch_state() && !jumpTriggered)) {
            if (jumpTriggered) {
                // [REMINDER] If you are facing (-1, 0, 0) and keep pressing "effDx == +2" to jump on wall, then after "wall_jump_frames_to_recover" you'll smoothly pickup the wall jump inertia to move faster than ground in x-direction -- special clamping in "postStepSingleChdStateCorrection" and "clampChdVel" is applied.
                nextChd->set_ch_state(InAirIdle1ByWallJump);
                nextChd->set_frames_in_ch_state(0);
            }
            float xfac = (0 > currChdFacing.GetX() ? 1 : -1);
            ioInputInducedMotion->forceCOM.SetX(massProps.mMass * xfac * cc->wall_jump_acc_mag_x());
            ioInputInducedMotion->forceCOM.SetY(massProps.mMass * (cc->wall_jump_acc_mag_y() - phySys->GetGravity().GetY()));
/*
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", bodyID=" << chCollider->GetBodyID().GetIndexAndSequenceNumber() << " wall jump pumped at pos=(" << currChd.x() << "," << currChd.y() << "), cs=" << currChd.ch_state() << ", fc=" << currChd.frames_in_ch_state() << ", currChdFacingX=" << currChdFacing.GetX() << ", jumpTriggered=" << jumpTriggered << ", vel=(" << currChd.vel_x() << ", " << currChd.vel_y() << "), forceCOM=(" << ioInputInducedMotion->forceCOM.GetX() << "," << ioInputInducedMotion->forceCOM.GetY() << ")" << std::endl;
            Debug::Log(oss.str(), DColor::Orange);
#endif
*/
        } else if (!currIsFlying) {
            if (jumpTriggered) {
                if (InAirIdle1ByWallJump == currChd.ch_state() || InAirIdle1ByJump == currChd.ch_state() || InAirIdle1NoJump == currChd.ch_state() || InAirIdle1BySlipJump == currChd.ch_state()) {
                    bool canAirJump = (0 < currChd.remaining_air_jump_quota());
                    if (canAirJump) {
                        nextChd->set_ch_state(InAirIdle2ByJump);
                        nextChd->set_frames_in_ch_state(0);
                        nextChd->set_remaining_air_jump_quota(currChd.remaining_air_jump_quota() - 1);
                        if (!cc->isolated_air_jump_and_dash_quota() && 0 < nextChd->remaining_air_dash_quota()) {
                            nextChd->set_remaining_air_dash_quota(nextChd->remaining_air_dash_quota() - 1);
                        }
                        ioInputInducedMotion->velCOM.SetY(0);
                    }
                } else {
                    nextChd->set_ch_state(InAirIdle1ByJump);
                    nextChd->set_frames_in_ch_state(0);
                    ioInputInducedMotion->velCOM.SetY(currChd.ground_vel_y());
                }
            }
            ioInputInducedMotion->forceCOM.SetY(massProps.mMass * (cc->jump_acc_mag_y() - phySys->GetGravity().GetY()));
/*
#ifndef NDEBUG
            if (InAirIdle2ByJump == nextChd->ch_state()) {          
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", bodyID=" << chCollider->GetBodyID().GetIndexAndSequenceNumber() << " air jump pumped at pos=(" << currChd.x() << "," << currChd.y() << "), cs=" << currChd.ch_state() << ", fc=" << currChd.frames_in_ch_state() << ", currChdFacingX=" << currChdFacing.GetX() << ", jumpTriggered=" << jumpTriggered << ", vel=(" << currChd.vel_x() << ", " << currChd.vel_y() << "), forceCOM=(" << ioInputInducedMotion->forceCOM.GetX() << "," << ioInputInducedMotion->forceCOM.GetY() << ")" << std::endl;
                Debug::Log(oss.str(), DColor::Orange);
            }
#endif
*/
        }
    } else if (slipJumpTriggered) { 
        nextChd->set_ch_state(InAirIdle1BySlipJump);
        nextChd->set_frames_in_ch_state(0);
        ioInputInducedMotion->velCOM.SetY(currChd.ground_vel_y());
/*
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << ", groundUd=" << currChd.ground_ud() << " slip jump triggered at pos=(" << currChd.x() << "," << currChd.y() << "), cs=" << currChd.ch_state() << ", fc=" << currChd.frames_in_ch_state() << ", velCOM=(" << ioInputInducedMotion->velCOM.GetX() << ", " << ioInputInducedMotion->velCOM.GetY() << ")" << std::endl;
        Debug::Log(oss.str(), DColor::Yellow);
#endif
*/
    } else if (currIsFlying && !cc->omit_gravity() && cc->jump_holding_to_fly() && 0 >= currChd.flying_rdf_countdown()) {
        nextChd->set_ch_state(InAirIdle1NoJump);
        nextChd->set_frames_in_ch_state(0);
        nextChd->set_omit_gravity(false);
    } else {
        // Intentionally left blank
    }
}

void BaseBattle::processInertiaWalkingHandleZeroEffDx(const int currRdfId, float dt, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, CharacterDownsync* nextChd, int effDy, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, bool effInAir, bool currParalyzed, const bool isInWalkingAtkAndNotRecovered, const uint64_t ud, const CH_COLLIDER_T* chCollider, const bool currDashing, InputInducedMotion* ioInputInducedMotion, bool& ioGravityDirty, bool& ioFrictionDirty) {
    if (walkingSet.count(currChd.ch_state())) {
        if (0 == currChd.walkstopping_rdf_countdown()) {
            int effInertiaRdfCountdown = cc->walkstopping_inertia_rdf_count();
            if (0 >= effInertiaRdfCountdown) {
                effInertiaRdfCountdown = 8;
            }
            nextChd->set_walkstopping_rdf_countdown(effInertiaRdfCountdown);
        } else if (1 == currChd.walkstopping_rdf_countdown()) {
            if (!isInWalkingAtkAndNotRecovered) {
                nextChd->set_ch_state(Idle1);
            }
        }
    }

    if (isCrouching(currChd.ch_state(), cc)) {
        biNoLock->SetFriction(chCollider->GetBodyID(), globalPrimitiveConsts->walkstopping_ch_friction()); // Will be resumed in "batchRemoveFromPhySysAndCache"
        ioFrictionDirty = true;
    } else if (0 < currChd.walkstopping_rdf_countdown()) {
        /* [TODO] 

        If "true == effInAir", shall I apply the "in-air linear damping" like that of "processInertiaFlyingHandleZeroEffDxAndDy" here? 

        */
        biNoLock->SetFriction(chCollider->GetBodyID(), globalPrimitiveConsts->walkstopping_ch_friction()); // Will be resumed in "batchRemoveFromPhySysAndCache"
        ioFrictionDirty = true;
    } else if (0 < currChd.fallstopping_rdf_countdown()) {
        biNoLock->SetFriction(chCollider->GetBodyID(), globalPrimitiveConsts->fallstopping_ch_friction()); // Will be resumed in "batchRemoveFromPhySysAndCache"
        ioFrictionDirty = true;
    } else if (0 != currChd.ground_ud()) {
        uint64_t gudt = getUDT(currChd.ground_ud());
        if (UDT_PLAYER == gudt || UDT_NPC == gudt) {
            biNoLock->SetFriction(chCollider->GetBodyID(), 0); // Will be resumed in "batchRemoveFromPhySysAndCache"
            ioFrictionDirty = true;
        } else if (currChd.ground_vel_x() != currChd.vel_x()) {
            // Being pushed away
            biNoLock->SetFriction(chCollider->GetBodyID(), globalPrimitiveConsts->anti_push_ch_friction()); // Will be resumed in "batchRemoveFromPhySysAndCache"
            ioFrictionDirty = true;
        }

        const bool isOnRegularSlopeOrPStairs = (transientUdToStairsP.count(currChd.ground_ud()) || transientUdToSlope.count(currChd.ground_ud()));
        if (isOnRegularSlopeOrPStairs && 0 != currChd.ground_norm_x()) {
            biNoLock->SetGravityFactor(chCollider->GetBodyID(), 0);
            ioGravityDirty = true;
            biNoLock->SetFriction(chCollider->GetBodyID(), 10.0f*globalPrimitiveConsts->walkstopping_ch_friction());
            ioFrictionDirty = true;
        }
    }

    if (currParalyzed) {
        return;
    }

    if (proactiveJumpingSet.count(currChd.ch_state())) {
        // [WARNING] In general a character is not permitted to just stop velX during proactive jumping.
        return;
    }

    if (0 < nextChd->frames_to_recover() || effInAir || !cc->has_def1() || 0 >= effDy) {
        return;
    }

    nextChd->set_ch_state(Def1);
    if (Def1 == currChd.ch_state()) return;
    nextChd->set_frames_in_ch_state(0);
    nextChd->set_remaining_def1_quota(cc->default_def1_quota());
}

void BaseBattle::processInertiaWalking(const int currRdfId, float dt, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, CharacterDownsync* nextChd, bool currEffInAir, int effDx, int effDy, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, bool currParalyzed, bool currInBlockStun, const uint64_t ud, const CH_COLLIDER_T* chCollider, const bool currInJumpStartup, const bool nextInJumpStartup, const bool currDashing, InputInducedMotion* ioInputInducedMotion, bool& ioGravityDirty, bool& ioFrictionDirty) {
    if ((TransformingInto == currChd.ch_state() && 0 < currChd.frames_to_recover()) || (TransformingInto == nextChd->ch_state() && 0 < nextChd->frames_to_recover())) {
        return;
    }

    if (currInJumpStartup || nextInJumpStartup) {
        return;
    }

    if (currInBlockStun) {
        return;
    }
 
    if (0 != effDx) {
        if (onWallSet.count(currChd.ch_state())) {
            ioInputInducedMotion->angVelCOM.SetY(0 > effDx ? cc->wall_ang_y_speed() : -cc->wall_ang_y_speed());
/*
#ifndef NDEBUG 
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", characterUd=" << ud << ": on wall currQ=(" << currChd.q_x() << ", " << currChd.q_y() << ", " << currChd.q_z() << ", " << currChd.q_w() << "), effDx=" << effDx << ", angVelCOM=(" << ioInputInducedMotion->angVelCOM.GetX() << ", " << ioInputInducedMotion->angVelCOM.GetY() << ", " << ioInputInducedMotion->angVelCOM.GetZ() << ") #1";
            Debug::Log(oss.str(), DColor::Orange);
#endif
*/
        } else {
            ioInputInducedMotion->angVelCOM.SetY(0 > effDx ? cc->ang_y_speed() : -cc->ang_y_speed());
        }
    }
    
    bool isInWalkingAtk = walkingAtkSet.count(currChd.ch_state());
    bool isInWalkingAtkAndNotRecovered = false;
    if (0 < nextChd->frames_to_recover()) {
        if (!isInWalkingAtk) {
            /*
            [FALL-STOPPING] Reaching here means the recovery branch suppressed every friction assignment below, so the body is still on "default_ch_friction" and keeps whatever "self_lock_vel_x" the skill imparted at its active phase. Once the character is back inside its landing window on the ground, give it the brake a non-attacking character would get, so the lunge dies at touchdown instead of at the state exit -- where the walk clamp either cuts it in one rdf or, when the recovery expires while still airborne, never cuts it at all.
            [WARNING] Deliberately unconditional otherwise: a character hit airborne and then falling is landed too, and its "atkedSet"/"noOpSet" recovery is skipped by the same branch, so it lands on "fallstopping_ch_friction" here instead of the "walkstopping_ch_friction" fallback of "updateChColliderBeforePhysicsUpdate_ThreadSafe". Both stop the body in a single rdf for any speed this game produces.
            */
            if (0 < currChd.fallstopping_rdf_countdown() && 0 != currChd.ground_ud()) {
                biNoLock->SetFriction(chCollider->GetBodyID(), globalPrimitiveConsts->fallstopping_ch_friction());
                ioFrictionDirty = true;
            }
            return;
        } else {
            // Otherwise don't change nextChd->ch_state()
            isInWalkingAtkAndNotRecovered = true;
        }
    }
    bool hasNonZeroSpeed = !(0 == cc->speed() && 0 == currChd.speed());
    if (0 != effDx && hasNonZeroSpeed) {
        int xfac = (0 < effDx ? 1 : -1);
        float forceX = 0, forceY = 0;   
        if (!currParalyzed) {
            if (InAirIdle1ByWallJump == currChd.ch_state()) {
                if (cc->wall_jump_frames_to_recover() < currChd.frames_in_ch_state()) {
                    const float wallJumpingFreeOpAccX = cc->wall_jump_acc_mag_x()*2;
                    forceX = xfac * (wallJumpingFreeOpAccX * massProps.mMass);
                }
            } else if (isCrouching(currChd.ch_state(), cc)) {
                forceX = xfac * (cc->acc_mag_x() * massProps.mMass); // [WARNING] Yet wouldn't be used by "BodyInterface::AddForceAndTorque" in "updateChColliderBeforePhysicsUpdate_ThreadSafe" -- this is only used for smooth "CrouchIdle1 -> Walking" transition.
                biNoLock->SetFriction(chCollider->GetBodyID(), globalPrimitiveConsts->walkstopping_ch_friction()); // Will be resumed in "batchRemoveFromPhySysAndCache"
                ioFrictionDirty = true;
            } else {
                forceX = xfac * (cc->acc_mag_x() * massProps.mMass);
                if (!isInWalkingAtkAndNotRecovered) {
                    nextChd->set_ch_state(Walking);
                }
            }
        }

        if (0 == forceX) {
            // e.g. "true == currParalyzed"
            biNoLock->SetFriction(chCollider->GetBodyID(), globalPrimitiveConsts->walkstopping_ch_friction()); // Will be resumed in "batchRemoveFromPhySysAndCache"
            ioFrictionDirty = true;
        } else {
            bool isOnStairsP;
            bool isOnRegularSlope;
            bool walkingUpSlope;
            bool walkingDownSlope;
            Vec3 slopeOutwardNorm;
            checkWalkingOnSlope(currChd, forceX, isOnStairsP, isOnRegularSlope, walkingDownSlope, walkingUpSlope, slopeOutwardNorm);
            if (walkingUpSlope || walkingDownSlope) {
                const Vec3 currChdGroundNorm(currChd.ground_norm_x(), currChd.ground_norm_y(), currChd.ground_norm_z());
                const Vec3& origVelCOM = ioInputInducedMotion->velCOM;
                const Vec3 origVelRelativeToGround(origVelCOM.GetX() - currChd.ground_vel_x(), origVelCOM.GetY() - currChd.ground_vel_y(), origVelCOM.GetZ() - currChd.ground_vel_z());

                if (!origVelRelativeToGround.IsNearZero()) {
                    Vec3 newVelRelativeToGround = origVelRelativeToGround;
                    calcResidueWrtGroundNormal(currChdGroundNorm, newVelRelativeToGround);
                    ioInputInducedMotion->velCOM.SetX(newVelRelativeToGround.GetX() + currChd.ground_vel_x());
                    ioInputInducedMotion->velCOM.SetY(newVelRelativeToGround.GetY() + currChd.ground_vel_y());
                    ioInputInducedMotion->velCOM.SetZ(newVelRelativeToGround.GetZ() + currChd.ground_vel_z());
                }

                Vec3 origForce(forceX, forceY, 0);
                if (!origForce.IsNearZero()) {
                    Vec3 newForce = origForce;
                    calcResidueWrtGroundNormal(currChdGroundNorm, newForce);
                    forceX = newForce.GetX();
                    forceY = newForce.GetY();
                }

                biNoLock->SetGravityFactor(chCollider->GetBodyID(), 0.0f);
                ioGravityDirty = true;
/*
#ifndef NDEBUG
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", characterUd=" << ud << ": walking on slope groundUd=" << currChd.ground_ud() << ", isOnStairsP = " << isOnStairsP << ", slopeOutwardNorm = (" << slopeOutwardNorm.GetX() << ", " << slopeOutwardNorm.GetY() << "), currVelBeforeRectifying = (" << currChd.vel_x() << ", " << currChd.vel_y() << "), newForce = (" << forceX << ", " << forceY << "), newVelCOM = (" << ioInputInducedMotion->velCOM.GetX() << ", " << ioInputInducedMotion->velCOM.GetY() << ")";
                Debug::Log(oss.str(), DColor::Orange);
#endif
*/

            } 
        }

        ioInputInducedMotion->forceCOM.SetX(forceX);
        ioInputInducedMotion->forceCOM.SetY(forceY);
    } else {
        // 0 == effDx or speed is zero
        if (0 != effDx) {
            // false == hasNonZeroSpeed, no need to handle velocity lerping
        } else {
            processInertiaWalkingHandleZeroEffDx(currRdfId, dt, currChd, massProps, currChdFacing, nextChd, effDy, cc, chOverride, currEffInAir, currParalyzed, isInWalkingAtkAndNotRecovered, ud, chCollider, currDashing, ioInputInducedMotion, ioGravityDirty, ioFrictionDirty);
        }
    }

    if (!currEffInAir && 0 > effDy && cc->crouching_enabled()) {
        // [WARNING] This particular condition is set to favor a smooth "Sliding -> CrouchIdle1" & "CrouchAtk1 -> CrouchAtk1" transitions, we couldn't use "0 == nextChd->frames_to_recover()" for checking here because "CrouchAtk1 -> CrouchAtk1" transition would break by 1 frame. 
        // No jump-kind guard is needed here: a tick that prepared any jump returns early above via "currInJumpStartup || nextInJumpStartup", which covers the slip jump too.
        if (1 >= currChd.frames_to_recover()) {
            nextChd->set_ch_state(CrouchIdle1);
            ioInputInducedMotion->velCOM.SetX(currChd.ground_vel_x());
            ioInputInducedMotion->velCOM.SetY(currChd.ground_vel_y());
            biNoLock->SetFriction(chCollider->GetBodyID(), globalPrimitiveConsts->walkstopping_ch_friction());
            ioFrictionDirty = true;
        }
    }

    bool recoverable1 = (isCrouching(currChd.ch_state(), cc) && 0 <= effDy);
    bool recoverable2 = atkedSet.count(currChd.ch_state());
    bool recoverable3 = noOpSet.count(currChd.ch_state());
    bool recoverable4 = !nonAttackingSet.count(currChd.ch_state());
    bool recoverable5 = currDashing;
    bool recoverable6 = cc->has_def1() && (Def1 == currChd.ch_state() && 0 >= effDy);
    if (currChd.ch_state() == nextChd->ch_state() && (recoverable1 || recoverable2 || recoverable3 || recoverable4 || recoverable5 || recoverable6)) {
        // Wrap up if none of the above conditions helped transit an attacking or attacked state into Idle1/Walking
        if (!isInWalkingAtkAndNotRecovered) {
            const bool adhocBombInAir = (AdhocBomb == currChd.ch_state() && 0 == currChd.ground_ud());
            if (0 != ioInputInducedMotion->forceCOM.GetX()) {
                nextChd->set_ch_state(adhocBombInAir ? InAirWalking : Walking);
            } else {
                nextChd->set_ch_state(adhocBombInAir ? InAirIdle1NoJump : Idle1);
            }
            ioInputInducedMotion->velCOM.Set(currChd.ground_vel_x(), currChd.ground_vel_y(), currChd.ground_vel_z());
        }
    }
}

void BaseBattle::processInertiaFlyingHandleZeroEffDxAndDy(const int currRdfId, float dt, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, CharacterDownsync* nextChd, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, bool currParalyzed, const bool isInWalkingAtkAndNotRecovered, const uint64_t ud, const CH_COLLIDER_T* chCollider, const bool currDashing, InputInducedMotion* ioInputInducedMotion, bool& ioGravityDirty, bool& ioFrictionDirty) {
    if (!currDashing) {
        float newVelX = currChd.vel_x();
        float newVelY = currChd.vel_y();
        if (IsLengthNearZero(newVelX * dt) && IsLengthNearZero(newVelY * dt)) {
            newVelX = 0;
            newVelY = 0;
            if (cc->anti_gravity_when_idle() && InAirIdle1NoJump == currChd.ch_state()) {
                nextChd->set_ch_state(InAirIdle1NoJump);
            } else {
                nextChd->set_ch_state(Idle1);
            }
        } else {
            DampLinearly(newVelX, newVelY, globalPrimitiveConsts->default_air_linear_damping(), dt);
        }
        ioInputInducedMotion->velCOM.Set(newVelX, newVelY, currChd.vel_z());
    }

    if (currParalyzed) {
        return;
    }
}

void BaseBattle::processInertiaFlying(const int currRdfId, float dt, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, CharacterDownsync* nextChd, int effDx, int effDy, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, bool currParalyzed, bool currInBlockStun, const uint64_t ud, const CH_COLLIDER_T* chCollider, const bool currInJumpStartup, const bool nextInJumpStartup, const bool currDashing, InputInducedMotion* ioInputInducedMotion, bool& ioGravityDirty, bool& ioFrictionDirty) {
    bool shouldReturnEarly = false;
    if ((TransformingInto == currChd.ch_state() && 0 < currChd.frames_to_recover()) || (TransformingInto == nextChd->ch_state() && 0 < nextChd->frames_to_recover())) {
        shouldReturnEarly = true;
    }

    if (currInBlockStun) {
        shouldReturnEarly = true;
    }
 
    bool isInWalkingAtk = walkingAtkSet.count(currChd.ch_state());
    bool isInWalkingAtkAndNotRecovered = false;
    if (0 < nextChd->frames_to_recover()) {
        if (!isInWalkingAtk) {
            shouldReturnEarly = true;
        } else {
            // Otherwise don't change nextChd->ch_state()
            isInWalkingAtkAndNotRecovered = true;
        }
    }

    if (shouldReturnEarly) {
        processInertiaFlyingHandleZeroEffDxAndDy(currRdfId, dt, currChd, massProps, currChdFacing, nextChd, cc, chOverride, currParalyzed, false, ud, chCollider, currDashing, ioInputInducedMotion, ioGravityDirty, ioFrictionDirty);
        return;
    }

    if (0 != effDx) {
        ioInputInducedMotion->angVelCOM.SetY(0 > effDx ? cc->ang_y_speed() : -cc->ang_y_speed());
    }

    bool hasNonZeroSpeed = !(0 == cc->speed() && 0 == currChd.speed());
    if ((0 != effDx || 0 != effDy) && hasNonZeroSpeed) {
        int xfac = (0 == effDx ? 0 : (0 < effDx ? 1 : -1));
        int yfac = (0 == effDy ? 0 : (0 < effDy ? 1 : -1));
        float forceX = 0, forceY = 0;   
        if (!currParalyzed) {
            forceX = xfac * (cc->acc_mag_x() * massProps.mMass);
            forceY = yfac * (cc->acc_mag_x() * massProps.mMass);
            ioInputInducedMotion->forceCOM.SetX(forceX);
            ioInputInducedMotion->forceCOM.SetY(forceY);
            if (!isInWalkingAtkAndNotRecovered) {
                nextChd->set_ch_state(Walking);
            }
        }

        if (!currDashing) {
            float newVelX = currChd.vel_x();
            float newVelY = currChd.vel_y();
            DampLinearly(newVelX, newVelY, globalPrimitiveConsts->default_air_linear_damping(), dt);
            if (0 != forceX) {
                newVelX = currChd.vel_x();
            }
            if (0 != forceY) {
                newVelY = currChd.vel_y();
            }
            ioInputInducedMotion->velCOM.Set(newVelX, newVelY, currChd.vel_z());
        }
    } else {
        // (0 == effDx && 0 == effDy) or speed is zero
        if (0 != effDx || 0 != effDy) {
            // false == hasNonZeroSpeed, no need to handle velocity lerping
        } else {
            processInertiaFlyingHandleZeroEffDxAndDy(currRdfId, dt, currChd, massProps, currChdFacing, nextChd, cc, chOverride, currParalyzed, isInWalkingAtkAndNotRecovered, ud, chCollider, currDashing, ioInputInducedMotion, ioGravityDirty, ioFrictionDirty);
        }
    }

    bool recoverable1 = atkedSet.count(currChd.ch_state());
    bool recoverable2 = noOpSet.count(currChd.ch_state());
    bool recoverable3 = !nonAttackingSet.count(currChd.ch_state());
    bool recoverable4 = currDashing;
    if (currChd.ch_state() == nextChd->ch_state() && (recoverable1 || recoverable2 || recoverable3 || recoverable4)) {
        // Wrap up if none of the above conditions helped transit an attacking or attacked state into Idle1/Walking
        if (!isInWalkingAtkAndNotRecovered) {
            if (0 != ioInputInducedMotion->forceCOM.GetX() || 0 != ioInputInducedMotion->forceCOM.GetY()) {
                nextChd->set_ch_state(Walking);
            } else {
                nextChd->set_ch_state(Idle1);
            }
            ioInputInducedMotion->velCOM.Set(currChd.vel_x(), currChd.vel_y(), currChd.vel_z());
        }
    }
}

bool BaseBattle::addBlHitToNextFrame(const int currRdfId, RenderFrame* nextRdf, const Bullet* referenceBullet, const Vec3& newPos, const int damageDealed) {
    uint32_t oldNextRdfBulletCount = mNextRdfBulletCount.fetch_add(1, std::memory_order_relaxed);
    if (oldNextRdfBulletCount >= globalPrimitiveConsts->default_prealloc_bullet_capacity()) {
        reportPreallocationOverflow("Bullet");
#ifndef  NDEBUG
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << ", bulletId=" << referenceBullet->id() << ", oldNextRdfBulletCount=" << oldNextRdfBulletCount << ": bullet overwhelming when adding vanishing#1";
        Debug::Log(oss.str(), DColor::Orange);
#endif // ! NDEBUG
        --mNextRdfBulletCount;
        return false;
    }

    float newOriginatedX = newPos.GetX(), newOriginatedY = newPos.GetY(), newX = newPos.GetX(), newY = newPos.GetY();

    auto initBlState = BulletState::Hit;
    int initFramesInBlState = 0;

    int oldNextRdfBulletIdCounter = mNextRdfBulletIdCounter.fetch_add(1, std::memory_order_relaxed);
    if (oldNextRdfBulletCount > cMaxBulletId) {
        oldNextRdfBulletCount = 1;
    }
    Bullet* nextBl = mutablePreallocatedSlot(nextRdf->mutable_bullets(), oldNextRdfBulletCount);
    if (nullptr == nextBl) {
        --mNextRdfBulletCount;
        return false;
    }
#ifndef  NDEBUG
    if (globalPrimitiveConsts->terminating_bullet_id() != nextBl->id()) {
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << ", a hit with newBulletId=" << oldNextRdfBulletIdCounter << " will override oldBulletId=" << nextBl->id() << ", oldNextRdfBulletCount=" << oldNextRdfBulletCount << ".";
        Debug::Log(oss.str(), DColor::Orange);
     } 
#endif // ! NDEBUG
    CopyBullet(referenceBullet, nextBl);
    nextBl->set_id(oldNextRdfBulletIdCounter);
    auto ud = calcUserData(*nextBl);
    nextBl->set_ud(ud);
    nextBl->set_originated_render_frame_id(currRdfId);
    nextBl->set_bl_state(initBlState);
    nextBl->set_frames_in_bl_state(initFramesInBlState);
    nextBl->set_originated_x(newOriginatedX);
    nextBl->set_originated_y(newOriginatedY);
    nextBl->set_x(newX);
    nextBl->set_y(newY);
    nextBl->set_z(0);
    nextBl->set_vel_x(0);
    nextBl->set_vel_y(0);
    nextBl->set_vel_z(0);
    nextBl->set_damage_dealed(damageDealed);

    return true;
}

bool BaseBattle::addVfxAsBlHitToNextFrame(const int currRdfId, RenderFrame* nextRdf, const uint32_t skillId, const Vec3& newPos, const Quat& newRot) {
    if (globalPrimitiveConsts->no_skill() == skillId) {
        return false;
    }
    uint32_t oldNextRdfBulletCount = mNextRdfBulletCount.fetch_add(1, std::memory_order_relaxed);
    if (oldNextRdfBulletCount >= globalPrimitiveConsts->default_prealloc_bullet_capacity()) {
        reportPreallocationOverflow("Bullet");
#ifndef  NDEBUG
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << ", skillId=" << skillId << ", oldNextRdfBulletCount=" << oldNextRdfBulletCount << ": bullet overwhelming when adding vfx#1";
        Debug::Log(oss.str(), DColor::Orange);
#endif // ! NDEBUG
        --mNextRdfBulletCount;
        return false;
    }

    float newOriginatedX = newPos.GetX(), newOriginatedY = newPos.GetY(), newX = newPos.GetX(), newY = newPos.GetY();

    auto initBlState = BulletState::Vanishing;
    int initFramesInBlState = 0;

    int oldNextRdfBulletIdCounter = mNextRdfBulletIdCounter.fetch_add(1, std::memory_order_relaxed);
    if (oldNextRdfBulletCount > cMaxBulletId) {
        oldNextRdfBulletCount = 1;
    }
    Bullet* nextBl = mutablePreallocatedSlot(nextRdf->mutable_bullets(), oldNextRdfBulletCount);
    if (nullptr == nextBl) {
        --mNextRdfBulletCount;
        return false;
    }
#ifndef  NDEBUG
    if (globalPrimitiveConsts->terminating_bullet_id() != nextBl->id()) {
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << ", a vfx with newBulletId=" << oldNextRdfBulletIdCounter << " will override oldBulletId=" << nextBl->id() << ", oldNextRdfBulletCount=" << oldNextRdfBulletCount << ".";
        Debug::Log(oss.str(), DColor::Orange);
     } 
#endif // ! NDEBUG
    nextBl->Clear();
    nextBl->set_id(oldNextRdfBulletIdCounter);
    auto ud = calcUserData(*nextBl);
    nextBl->set_ud(ud);
    nextBl->set_originated_render_frame_id(currRdfId);
    nextBl->set_bl_state(initBlState);
    nextBl->set_frames_in_bl_state(initFramesInBlState);
    nextBl->set_originated_x(newOriginatedX);
    nextBl->set_originated_y(newOriginatedY);
    nextBl->set_x(newX);
    nextBl->set_y(newY);
    nextBl->set_z(0);
    nextBl->set_q_x(newRot.GetX());
    nextBl->set_q_y(newRot.GetY());
    nextBl->set_q_z(newRot.GetZ());
    nextBl->set_q_w(newRot.GetW());
    nextBl->set_skill_id(skillId);
    nextBl->set_active_skill_hit(1);

    return true;
}

bool BaseBattle::addNewCharacterBulletToNextFrame(const int currRdfId, const CharacterDownsync* currChd, const Vec3& currChdFacing, const CharacterConfig* cc, const bool currParalyzed, const bool currEffInAir, const Skill* skillConfig, const int activeSkillHit, const uint32_t activeSkillId, RenderFrame* nextRdf, const Bullet* referenceBullet, const BulletConfig* referenceBulletConfig, const uint64_t offenderUd, const int bulletTeamId, const Vec3* explicitSpawnOrigin, const Quat* explicitSpawnRotation, const uint64_t nextHopperTargetUd, const uint64_t nextHopperPreviousVictimUd) {
    JPH_ASSERT(nullptr != currChd || nullptr != referenceBullet || nullptr != explicitSpawnOrigin);
    // [NOTE] "currChd" is legitimately null when a multi-hit chain re-emits the next hit from a bullet that
    // vanished (the "FromPrevHitAnyway"/"FromPrevHitActualOrActiveTimeUp" transition in
    // "postPhysicsUpdateMTBarrier2"), or when a trap supplies "explicitSpawnOrigin". Every character-dependent
    // term below must then fall back to "referenceBullet" or the explicit pose instead of dereferencing null.
    if (nullptr == currChd && nullptr == referenceBullet && nullptr == explicitSpawnOrigin) return false;
    if (globalPrimitiveConsts->no_skill_hit() == activeSkillHit || activeSkillHit > skillConfig->hits_size()) return false;
    const BulletConfig& bulletConfig = skillConfig->hits(activeSkillHit - 1);
    const bool canEverHaveXExtent = (0 < bulletConfig.hitbox_half_size_x() || 0 < bulletConfig.hitbox_size_inc_x());
    const bool canEverHaveYExtent = (0 < bulletConfig.hitbox_half_size_y() || 0 < bulletConfig.hitbox_size_inc_y());
    if (BulletType::Summon != bulletConfig.b_type() && (!canEverHaveXExtent || !canEverHaveYExtent)) {
        // Reject before reserving a slot; decrementing the atomic counter after another job committed would lose that job's slot.
        return true;
    }

    uint32_t oldNextRdfBulletCount = mNextRdfBulletCount.fetch_add(1, std::memory_order_relaxed);
    if (oldNextRdfBulletCount >= globalPrimitiveConsts->default_prealloc_bullet_capacity()) {
        reportPreallocationOverflow("Bullet");
#ifndef  NDEBUG
        std::ostringstream oss;
        oss << "addNewCharacterBulletToNextFrame/@currRdfId=" << currRdfId << ", offenderUd=" << offenderUd << ", oldNextRdfBulletCount=" << oldNextRdfBulletCount << ": bullet overwhelming#1";
        Debug::Log(oss.str(), DColor::Orange);
#endif // ! NDEBUG
        --mNextRdfBulletCount;
        return false;
    }

    const BulletConfig* prevBulletConfig = referenceBulletConfig;
    if (nullptr == prevBulletConfig) {
        if (2 <= activeSkillHit) {
            const BulletConfig& defaultBulletConfig = skillConfig->hits(activeSkillHit - 2);
            prevBulletConfig = &defaultBulletConfig;
        }
    }

    const bool chdUsable = (nullptr != currChd);
#ifndef NDEBUG
    if (!chdUsable && nullptr == explicitSpawnOrigin) {
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << " chained hit without character: skillId=" << skillConfig->id()
            << ", hit=" << activeSkillHit << ", nextBType=" << BulletType_Name(bulletConfig.b_type())
            << ", nextMh=" << MultiHitType_Name(bulletConfig.mh_type());
        Debug::Log(oss.str(), DColor::Orange);
    }
#endif // ! NDEBUG

    Vec3 blInitOffset(bulletConfig.hitbox_offset_x(), bulletConfig.hitbox_offset_y(), 0);
    Vec3 blEffOffset = Vec3::sZero();
    Quat blEffQ = Quat::sIdentity();
    if (nullptr != explicitSpawnOrigin) {
        if (nullptr != explicitSpawnRotation) {
            blEffQ = *explicitSpawnRotation;
        }
        blEffOffset = blEffQ*blInitOffset;
    } else if (nullptr != referenceBullet) {
        if (bulletConfig.mh_inherits_spin()) {
            blEffQ.Set(referenceBullet->q_x(), referenceBullet->q_y(), referenceBullet->q_z(), referenceBullet->q_w());
            blEffOffset = blEffQ*blInitOffset; 
        } else {
            Quat refQ(referenceBullet->q_x(), referenceBullet->q_y(), referenceBullet->q_z(), referenceBullet->q_w());
            BaseBattleCollisionFilter::clampChdQ(refQ, referenceBullet->vel_x());
            Vec3 blFacing;
            BaseBattleCollisionFilter::calcQFacing(*referenceBullet, refQ, blFacing);
            blEffQ = (0 < blFacing.GetX() ? cIdentityQ : cTurnbackAroundYAxis);
            if (bulletConfig.has_init_q()) {
                auto& initQ = bulletConfig.init_q();
                blEffQ = blEffQ*Quat(initQ.x(), initQ.y(), initQ.z(), initQ.w());
            }
            blEffOffset = blEffQ*blInitOffset; 
        }
        
    } else {
        Quat offenderEffQ = 0 < currChdFacing.GetX() ? cIdentityQ : cTurnbackAroundYAxis;
        if (OnWallAtk1 == skillConfig->bound_ch_state()) {
            offenderEffQ = cTurnbackAroundYAxis * offenderEffQ;
        }
        Quat offenderEffAimingQ = Quat(currChd->aiming_q_x(), currChd->aiming_q_y(), currChd->aiming_q_z(), currChd->aiming_q_w()) * offenderEffQ;
        blEffOffset = (usesFixedAimOffset(currChd->species_id()) ? offenderEffQ : offenderEffAimingQ) * blInitOffset;
        if (bulletConfig.has_init_q()) {
            auto& initQ = bulletConfig.init_q();
            blEffQ = offenderEffAimingQ*Quat(initQ.x(), initQ.y(), initQ.z(), initQ.w());
        } else {
            blEffQ = offenderEffAimingQ;
        }
    }
    if (chdUsable && nullptr == referenceBullet && BulletType::Melee == bulletConfig.b_type() && bulletConfig.has_missile_angular_speed()) {
        Vec3 pose;
        Quat rot;
        calcStartupCarryBulletPose(*currChd, skillConfig, &bulletConfig, pose, rot);
        blEffOffset = Vec3(pose.GetX() - currChd->x(), pose.GetY() - currChd->y(), pose.GetZ() - currChd->z());
        blEffQ = rot;
    }

    float newOriginatedX, newOriginatedY, newX, newY;
    uint64_t seekInheritedTargetUd = 0;
    if (nullptr != explicitSpawnOrigin) {
        newOriginatedX = explicitSpawnOrigin->GetX();
        newOriginatedY = explicitSpawnOrigin->GetY();
        newX = newOriginatedX + blEffOffset.GetX();
        newY = newOriginatedY + blEffOffset.GetY();
    } else {
        newOriginatedX = (chdUsable && (nullptr == referenceBullet || bulletConfig.use_ch_offset_regardless_of_emission_mh())) ? (currChd->x() + blEffOffset.GetX()) : referenceBullet->originated_x();
        newOriginatedY = (chdUsable && (nullptr == referenceBullet || bulletConfig.use_ch_offset_regardless_of_emission_mh())) ? (currChd->y() + blEffOffset.GetY()) : referenceBullet->originated_y();
        newX = (chdUsable && (nullptr == referenceBullet || (BulletType::Melee == bulletConfig.b_type() && MultiHitType::FromVisionSeekOrDefault != bulletConfig.mh_type()))) ? currChd->x() + blEffOffset.GetX() : referenceBullet->x() + blEffOffset.GetX();
        newY = (chdUsable && (nullptr == referenceBullet || (BulletType::Melee == bulletConfig.b_type() && MultiHitType::FromVisionSeekOrDefault != bulletConfig.mh_type()))) ? currChd->y() + blEffOffset.GetY() : referenceBullet->y() + blEffOffset.GetY();
    }

    if (chdUsable && BulletType::GroundWave == bulletConfig.b_type()) {
        // The character anchor is bottom-centre; GroundWave starts there instead of at the previous hit's box centre.
        newX = currChd->x() + blEffOffset.GetX();
        newY = currChd->y() + blEffOffset.GetY();
        newOriginatedX = newX;
        newOriginatedY = newY;
    } else if (chdUsable && nullptr != prevBulletConfig && prevBulletConfig->ground_impact_melee_collision()) {
        newY = currChd->y() + blEffOffset.GetY();
    }

    if (chdUsable && nullptr == referenceBullet && bulletConfig.spawn_at_vision_target_ground()) {
        // A targeted tornado is authored under the NPC's current vision-locked opponent, NOT under the caster.
        // Probe the world below that target's x with characters filtered out, so a body between the cast point
        // and the floor cannot steal the raycast. During StartUp the bullet has no Jolt body at all; it is only
        // placed here so its telegraph animation already sits on the chosen ground.
        const CharacterDownsync* targetChd = immutableCurrChdPtrFromUd(currChd->locking_on_ud());
        if (nullptr != targetChd) {
            const CharacterConfig* targetCc = getCc(targetChd->species_id());
            constexpr float cGroundProbeLength = 100.0f;
            const Vec3 rayOrigin(targetChd->x(), targetChd->y() + targetCc->capsule_half_height(), targetChd->z());
            const Vec3 rayDirection(0.0f, -cGroundProbeLength, 0.0f);
            RRayCast ray(rayOrigin, rayDirection);
            RayCastResult rayResult;
            narrowPhaseQueryNoLock->CastRay(ray, rayResult, {}, {}, GroundSupportRayCastBodyFilter());
            newX = targetChd->x();
            newY = targetChd->y();
            if (rayResult.mFraction < 1.0f) {
                newY = rayOrigin.GetY() + rayResult.mFraction * rayDirection.GetY();
            }
            newOriginatedX = newX;
            newOriginatedY = newY;
        }
    }

    // The "FromVisionSeekOrDefault" wind-up is a non-colliding telegraph above the caster until the next
    // bullet tick finds an opponent in bullet vision and moves it over that opponent.
    if (chdUsable && nullptr == referenceBullet && nullptr != cc && MultiHitType::FromVisionSeekOrDefault == bulletConfig.mh_type()) {
        const float facingSign = (0.0f < currChdFacing.GetX() ? 1.0f : -1.0f);
        newX = currChd->x() + facingSign * bulletConfig.hitbox_offset_x();
        newY = currChd->y() + 2.0f * cc->capsule_half_height() + bulletConfig.hitbox_offset_y();
        newOriginatedX = newX;
        newOriginatedY = newY;
    }
    if (bulletConfig.hopper_missile() && 0 != nextHopperTargetUd) {
        const RVec3 nextTargetPos = getColliderPositionByUd(nextHopperTargetUd, biNoLock);
        if (!nextTargetPos.IsNaN()) {
            float dirX = static_cast<float>(nextTargetPos.GetX() - newX);
            float dirY = static_cast<float>(nextTargetPos.GetY() - newY);
            const float lenSq = dirX*dirX + dirY*dirY;
            if (lenSq > 1e-8f) {
                const float invLen = 1.0f / std::sqrt(lenSq);
                dirX *= invLen;
                dirY *= invLen;
                float clearance = 1.0f;
                const CharacterDownsync* previousVictimChd = (0 != nextHopperPreviousVictimUd ? immutableCurrChdPtrFromUd(nextHopperPreviousVictimUd) : nullptr);
                if (nullptr != previousVictimChd) {
                    const CharacterConfig* previousVictimCc = getCc(previousVictimChd->species_id());
                    clearance = std::max(previousVictimCc->capsule_half_height(), previousVictimCc->capsule_radius())
                        + std::max(bulletConfig.hitbox_half_size_x(), bulletConfig.hitbox_half_size_y()) + 0.1f;
                }
                newX += dirX * clearance;
                newY += dirY * clearance;
                newOriginatedX = newX;
                newOriginatedY = newY;
            }
        }
    }

    // To favor startup vfx display which is based on bullet originatedVx&originatedVy.
    if (nullptr != referenceBulletConfig && MultiHitType::FromVisionSeekOrDefault == referenceBulletConfig->mh_type()) {
        if (nullptr != referenceBullet) {
            const uint64_t targetUd = referenceBullet->target_ud();
            const CharacterDownsync* targetChd = (0 != targetUd ? mutableNextChdFromUd(targetUd) : nullptr);
            if (nullptr == targetChd && 0 != targetUd) {
                targetChd = immutableCurrChdPtrFromUd(targetUd);
            }
            if (nullptr != targetChd) {
                const CharacterConfig* targetCc = getCc(targetChd->species_id());
                // The Striker stays on the seeker's locked spot; re-aiming at the target's current position here
                // made the startup orb teleport at the seeker-to-Striker handoff.
                newX = referenceBullet->x() + blInitOffset.GetX();
                newY = referenceBullet->y() - targetCc->capsule_half_height() - referenceBulletConfig->hitbox_offset_y() + blInitOffset.GetY();
                seekInheritedTargetUd = targetUd;
            } else if (chdUsable) {
                newX = currChd->x() + blEffOffset.GetX();
                newY = currChd->y() + blEffOffset.GetY();
            }
        }
        newOriginatedX = newX;
        newOriginatedY = newY;
    }

    auto initBlState = BulletState::StartUp;
    int initFramesInBlState = 0;
    if (bulletConfig.mh_inherits_frames_in_bl_state() && nullptr != referenceBullet) {
        initBlState = referenceBullet->bl_state();
        initFramesInBlState = referenceBullet->frames_in_bl_state() + 1;
        // In this case, we ignore "hitbox offsets"
        newX = referenceBullet->x();
        newY = referenceBullet->y();
        newOriginatedX = newX;
        newOriginatedY = newY;
    }

    int oldNextRdfBulletIdCounter = mNextRdfBulletIdCounter.fetch_add(1, std::memory_order_relaxed);
    if (oldNextRdfBulletCount > cMaxBulletId) {
        oldNextRdfBulletCount = 1;
    }
    Bullet* nextBl = mutablePreallocatedSlot(nextRdf->mutable_bullets(), oldNextRdfBulletCount);
    if (nullptr == nextBl) {
        --mNextRdfBulletCount;
        return false;
    }
#ifndef  NDEBUG
    if (globalPrimitiveConsts->terminating_bullet_id() != nextBl->id()) {
        std::ostringstream oss;
        oss << "addNewCharacterBulletToNextFrame/@currRdfId=" << currRdfId << ", a new startup bullet with newBulletId=" << oldNextRdfBulletIdCounter << " will override oldBulletId=" << nextBl->id() << ", oldNextRdfBulletCount=" << oldNextRdfBulletCount << ".";
        Debug::Log(oss.str(), DColor::Orange);
     } 
#endif // ! NDEBUG
    nextBl->Clear(); // [REMINDER] There's no embedded pb-message field in "Bullet", feel free to clear.
    nextBl->set_id(oldNextRdfBulletIdCounter);
    nextBl->set_originated_render_frame_id(currRdfId);
    nextBl->set_bl_state(initBlState);
    nextBl->set_frames_in_bl_state(initFramesInBlState);
    auto ud = calcUserData(*nextBl);
    nextBl->set_offender_ud(offenderUd);
    nextBl->set_ud(ud);
    nextBl->set_originated_x(newOriginatedX);
    nextBl->set_originated_y(newOriginatedY);
    nextBl->set_originated_z(0);
    nextBl->set_x(newX);
    nextBl->set_y(newY);
    nextBl->set_z(0);
    nextBl->set_q_x(blEffQ.GetX());
    nextBl->set_q_y(blEffQ.GetY());
    nextBl->set_q_z(blEffQ.GetZ());
    nextBl->set_q_w(blEffQ.GetW());
    nextBl->set_team_id(bulletTeamId);

    Vec3Arg blInitVelocity(bulletConfig.speed(), 0, 0);
    auto blEffVelocity = blEffQ*blInitVelocity;
    nextBl->set_vel_x(blEffVelocity.GetX());
    nextBl->set_vel_y(blEffVelocity.GetY());
    nextBl->set_vel_z(0);
    nextBl->set_skill_id(activeSkillId);
    nextBl->set_active_skill_hit(activeSkillHit);
    nextBl->set_repeat_quota_left(bulletConfig.repeat_quota());
    nextBl->set_hit_on_ifc(bulletConfig.ifc());
    if (0 != seekInheritedTargetUd) {
        nextBl->set_target_ud(seekInheritedTargetUd);
    }

    if (bulletConfig.hopper_missile()) {
        /*
        [REMINDER] A "hopper_missile" inherits the offender's "locking_on_ud" upon firing. On the multi-hit chain path (where "currChd" is legitimately absent) it inherits from "referenceBullet" instead, such that the whole chain keeps homing on the same opponent -- unless that opponent has meanwhile become eligible-free (dead/invincible/opponent team changed), in which case "stepHopperMissileHoming" will drop or re-acquire it anyway.
        */
        uint64_t initTargetUd = 0;
        if (0 != nextHopperTargetUd) {
            initTargetUd = nextHopperTargetUd;
        } else if (chdUsable) {
            initTargetUd = currChd->locking_on_ud();
        } else if (nullptr != referenceBullet) {
            initTargetUd = referenceBullet->target_ud();
        }
        if (0 != initTargetUd && !isHopperMissileTargetEligible(initTargetUd, bulletTeamId)) {
            initTargetUd = 0;
        }
        nextBl->set_target_ud(initTargetUd);
    }


    if (0 < bulletConfig.simultaneous_multi_hit_cnt() && activeSkillHit < skillConfig->hits_size()) {
        return addNewCharacterBulletToNextFrame(currRdfId, currChd, currChdFacing, cc, currParalyzed, currEffInAir, skillConfig, activeSkillHit + 1, activeSkillId, nextRdf, referenceBullet, referenceBulletConfig, offenderUd, bulletTeamId);
    } else {
        return true;
    }
}

bool BaseBattle::isHopperMissileTargetEligible(const uint64_t candUd, const int selfBulletTeamId) const {
    if (0 == candUd) return false;
    const uint64_t candUdt = getUDT(candUd);
    if (UDT_PLAYER != candUdt && UDT_NPC != candUdt) return false;
    const CharacterDownsync* candCurrChd = immutableCurrChdPtrFromUd(candUdt, candUd);
    if (nullptr == candCurrChd) return false;
    if (CharacterState::Dying == candCurrChd->ch_state()) return false;
    if (selfBulletTeamId == candCurrChd->bullet_team_id()) return false;
    if (0 < candCurrChd->frames_invincible()) return false;
    return true;
}

uint64_t BaseBattle::searchHopperMissileTargetInVision(const Bullet& currBl, const BulletConfig* blConfig, const uint64_t preferredUd, const bool allowSearch, const Vec3Arg& selfBlPos, const BodyID& selfBodyID) const {
    /*
    [REMINDER] The following vision volume setup is intentional a 1:1 port of "BaseNpcReaction::postStepDeriveNpcVisionReaction", with the only generalization being that a bullet's heading is an arbitrary angle in the XOY plane (while an NPC's facing is always ±X).
    */
    const float visionHalfHeight = blConfig->missile_vision_half_height();
    const float visionTopRadius = blConfig->missile_vision_top_radius();
    const float visionBottomRadius = blConfig->missile_vision_bottom_radius();
    const float visionConvexRadius = (visionTopRadius < visionBottomRadius ? visionTopRadius : visionBottomRadius)*0.9f; // Must be smaller than the min of these two 

    TaperedCylinderShapeSettings initVisionShapeSettings(visionHalfHeight, visionTopRadius, visionBottomRadius, visionConvexRadius);
    TaperedCylinderShapeSettings::ShapeResult shapeResult;
    TaperedCylinderShape initVisionShape(initVisionShapeSettings, shapeResult); // [WARNING] A transient, on-stack shape only bound to lifecycle of the current function & current thread. 
    initVisionShape.SetEmbedded(); // To allow deallocation on-stack, i.e. the "mRefCount" will equal 1 when it deallocates on-stack with the current function closure.

    const Quat blEffQ(currBl.q_x(), currBl.q_y(), currBl.q_z(), currBl.q_w());
    const Vec3 initVisionOffset((blConfig->has_missile_vision_offset_x() ? blConfig->missile_vision_offset_x() : 0.f), (blConfig->has_missile_vision_offset_y() ? blConfig->missile_vision_offset_y() : 0.f), 0);
    const Mat44 visionInitTransform = cTurn90DegsAroundZAxisMat.PostTranslated(initVisionOffset); // Rotate, and then translate
    const Vec3 selfPosition(selfBlPos.GetX(), selfBlPos.GetY(), selfBlPos.GetZ());
    const Mat44 visionCOMTransform = (Mat44::sRotation(blEffQ)*visionInitTransform).PostTranslated(selfPosition); // And then rotate again by the bullet's heading (affecting "initVisionOffset" too), and finally apply the bullet's position as translation

    const Vec3 effVisionOffsetFromSelfBl = blEffQ*initVisionOffset;
    const Vec3 visionNarrowPhaseInBaseOffset = selfPosition + effVisionOffsetFromSelfBl;
    const Vec3 visionDirection = blEffQ*cXAxis;

    BulletVisionBodyFilter visionBodyFilter(selfBodyID); // [REMINDER] Also reused for the line-of-sight "CastRay" below.

    /*
    Only the best valid target matters here, so process each hit inside the collector instead of storing all
    hits for a second pass. Keep the old loop's order: the line-of-sight raycast runs before the preferred-target
    early return, and equal alignment keeps the first target.
    */
    class BestHopperConeHitCollector final : public CollideShapeCollector {
    public:
        const BaseBattle* battle = nullptr;
        const Bullet* currBl = nullptr;
        const BodyInterface* bi = nullptr;
        const BulletVisionBodyFilter* visionBodyFilter = nullptr;
        const Vec3* visionNarrowPhaseInBaseOffset = nullptr;
        BodyID selfBodyID;
        Vec3 effVisionOffsetFromSelfBl;
        Vec3 visionDirection;
        uint64_t preferredUd = 0;
        bool allowSearch = true;
        uint64_t foundPreferredUd = 0;
        uint64_t bestOppoUd = 0;
        float bestVisionAlignmentForOppo = FLT_MAX;

        void AddHit(const ResultType& hit) override {
            if (0 != foundPreferredUd) return;
            const BodyID rhsBodyID = hit.mBodyID2;
            if (rhsBodyID.IsInvalid() || rhsBodyID == selfBodyID) return;
            const uint64_t udRhs = bi->GetUserData(rhsBodyID);
            const uint64_t udtRhs = BaseBattleCollisionFilter::getUDT(udRhs);
            if (UDT_PLAYER != udtRhs && UDT_NPC != udtRhs) return;
            if (!battle->isHopperMissileTargetEligible(udRhs, currBl->team_id())) return;

            const bool candIsPreferred = (udRhs == preferredUd);
            if (!candIsPreferred && !allowSearch) return;

            const float rhsVisionAlignmentFromSelfBlPos = visionDirection.Dot(hit.mContactPointOn1 + effVisionOffsetFromSelfBl);
            if (!candIsPreferred && rhsVisionAlignmentFromSelfBlPos >= bestVisionAlignmentForOppo) return;

            // [WARNING] "RayCast direction" MUST come with a magnitude, i.e. DON'T just use a normalized vector!
            RRayCast ray(*visionNarrowPhaseInBaseOffset, hit.mContactPointOn1);
            RayCastResult rcResult;
            battle->narrowPhaseQueryNoLock->CastRay(ray, rcResult, {}, {}, *visionBodyFilter);
            if (!rcResult.mBodyID.IsInvalid() && rcResult.mBodyID != rhsBodyID) {
                // If blocked by others.
                return;
            }

            if (candIsPreferred) {
                // [REMINDER] Lock on the same opponent whenever possible.
                foundPreferredUd = udRhs;
                return;
            }

            bestVisionAlignmentForOppo = rhsVisionAlignmentFromSelfBlPos;
            bestOppoUd = udRhs;
        }
    };
    BestHopperConeHitCollector visionHitCollector;
    visionHitCollector.battle = this;
    visionHitCollector.currBl = &currBl;
    visionHitCollector.bi = biNoLock;
    visionHitCollector.visionBodyFilter = &visionBodyFilter;
    visionHitCollector.visionNarrowPhaseInBaseOffset = &visionNarrowPhaseInBaseOffset;
    visionHitCollector.selfBodyID = selfBodyID;
    visionHitCollector.effVisionOffsetFromSelfBl = effVisionOffsetFromSelfBl;
    visionHitCollector.visionDirection = visionDirection;
    visionHitCollector.preferredUd = preferredUd;
    visionHitCollector.allowSearch = allowSearch;

    CollideShapeSettings visionSettings;
    visionSettings.mMaxSeparationDistance = globalPrimitiveConsts->collision_tolerance();
    visionSettings.mActiveEdgeMode = EActiveEdgeMode::CollideOnlyWithActive;
    visionSettings.mActiveEdgeMovementDirection = visionDirection;
    visionSettings.mBackFaceMode = EBackFaceMode::IgnoreBackFaces;

    narrowPhaseQueryNoLock->CollideShape(&initVisionShape, Vec3::sOne(), visionCOMTransform, visionSettings, visionNarrowPhaseInBaseOffset, visionHitCollector, defaultBplf, defaultOlf, visionBodyFilter);
    initVisionShape.Release();
    if (0 != visionHitCollector.foundPreferredUd) return visionHitCollector.foundPreferredUd;
    return visionHitCollector.bestOppoUd;
}

uint64_t BaseBattle::searchBulletTargetInVision(const Bullet& currBl, const BulletConfig* blConfig, const uint64_t preferredUd, const bool allowSearch, const Vec3Arg& selfBlPos, const uint64_t offenderUd, const BodyID& selfBodyID, const uint64_t excludedUd) const {
    const float visionCx = selfBlPos.GetX() + (blConfig->has_vision_offset_x() ? blConfig->vision_offset_x() : 0.f);
    const float visionCy = selfBlPos.GetY() + (blConfig->has_vision_offset_y() ? blConfig->vision_offset_y() : 0.f);
    BoxShape visionShape(Vec3(0.5f * blConfig->vision_size_x(), 0.5f * blConfig->vision_size_y(), 1.0f));
    visionShape.SetEmbedded();

    /*
    The selection is order-independent (preferred target first, then smallest |dx|, |dy| and UD), so evaluate the
    hits inside the collector instead of filling an AllHitCollisionCollector's heap vector on every query.
    */
    class BestBulletVisionHitCollector final : public CollideShapeCollector {
    public:
        const BaseBattle* battle = nullptr;
        const BodyInterface* bi = nullptr;
        const Bullet* currBl = nullptr;
        const BulletConfig* blConfig = nullptr;
        uint64_t preferredUd = 0;
        uint64_t excludedUd = 0;
        uint64_t offenderUd = 0;
        BodyID selfBodyID;
        int teamId = 0;
        float visionCx = 0.0f;
        float visionCy = 0.0f;
        bool allowSearch = true;
        uint64_t foundPreferredUd = 0;
        uint64_t bestUd = 0;
        float bestAbsDx = FLT_MAX;
        float bestAbsDy = FLT_MAX;

        void AddHit(const ResultType& hit) override {
            if (0 != foundPreferredUd) return;
            const BodyID rhsBodyID = hit.mBodyID2;
            if (rhsBodyID.IsInvalid() || rhsBodyID == selfBodyID) return;
            const uint64_t udRhs = bi->GetUserData(rhsBodyID);
            const uint64_t udtRhs = BaseBattleCollisionFilter::getUDT(udRhs);
            if (UDT_PLAYER != udtRhs && UDT_NPC != udtRhs) return;
            if (udRhs == offenderUd || udRhs == excludedUd) return;
            if (!battle->isHopperMissileTargetEligible(udRhs, teamId)) return;
            if (blConfig->remains_upon_hit()) {
                // A lingering Hopper must not re-acquire a victim that is still immune to this exact bullet.
                bool immuneToThisBullet = false;
                const CharacterDownsync* currCand = battle->immutableCurrChdPtrFromUd(udtRhs, udRhs);
                const CharacterDownsync* nextCand = battle->mutableNextChdFromUd(udRhs);
                if (nullptr != currCand) {
                    for (int k = 0; k < currCand->bir_count(); ++k) {
                        if (currCand->bullet_immune_records(k).bullet_id() == currBl->id()) { immuneToThisBullet = true; break; }
                    }
                }
                if (!immuneToThisBullet && nullptr != nextCand) {
                    for (int k = 0; k < nextCand->bir_count(); ++k) {
                        if (nextCand->bullet_immune_records(k).bullet_id() == currBl->id()) { immuneToThisBullet = true; break; }
                    }
                }
                if (immuneToThisBullet) return;
            }
            if (udRhs == preferredUd) {
                foundPreferredUd = udRhs;
                return;
            }
            if (!allowSearch) return;
            const RVec3 rhsPos = battle->getColliderPositionByUd(udRhs, bi);
            if (rhsPos.IsNaN()) return;
            const float absDx = std::fabs(static_cast<float>(rhsPos.GetX() - visionCx));
            const float absDy = std::fabs(static_cast<float>(rhsPos.GetY() - visionCy));
            if (absDx < bestAbsDx
                || (absDx == bestAbsDx && (absDy < bestAbsDy || (absDy == bestAbsDy && (0 == bestUd || udRhs < bestUd))))) {
                bestAbsDx = absDx;
                bestAbsDy = absDy;
                bestUd = udRhs;
            }
        }
    };
    BestBulletVisionHitCollector visionHitCollector;
    visionHitCollector.battle = this;
    visionHitCollector.bi = biNoLock;
    visionHitCollector.currBl = &currBl;
    visionHitCollector.blConfig = blConfig;
    visionHitCollector.preferredUd = preferredUd;
    visionHitCollector.excludedUd = excludedUd;
    visionHitCollector.offenderUd = offenderUd;
    visionHitCollector.selfBodyID = selfBodyID;
    visionHitCollector.teamId = currBl.team_id();
    visionHitCollector.visionCx = visionCx;
    visionHitCollector.visionCy = visionCy;
    visionHitCollector.allowSearch = allowSearch;

    BulletVisionBodyFilter visionBodyFilter(selfBodyID);
    CollideShapeSettings visionSettings;
    visionSettings.mMaxSeparationDistance = globalPrimitiveConsts->collision_tolerance();
    visionSettings.mActiveEdgeMode = EActiveEdgeMode::CollideOnlyWithActive;
    visionSettings.mBackFaceMode = EBackFaceMode::IgnoreBackFaces;

    const Vec3 visionCenter(visionCx, visionCy, selfBlPos.GetZ());
    narrowPhaseQueryNoLock->CollideShape(&visionShape, Vec3::sOne(), Mat44::sTranslation(visionCenter), visionSettings, visionCenter, visionHitCollector, defaultBplf, defaultOlf, visionBodyFilter);

    if (0 != visionHitCollector.foundPreferredUd) return visionHitCollector.foundPreferredUd;
    return visionHitCollector.bestUd;
}

void BaseBattle::stepHopperMissileHoming(const int currRdfId, const Bullet& currBl, Bullet* nextBl, const BulletConfig* blConfig, const float dt) {
    if (!isHopperMissileHomingSteerable(blConfig)) return;

    const auto selfBlUd = calcUserData(currBl);
    auto itBodyID4 = transientUdToBodyID.find(selfBlUd);
    if (itBodyID4 == transientUdToBodyID.end()) return;
    const BodyID selfBlBodyID = *(itBodyID4->second);

    const bool missileVisionConfigured = isHopperMissileVisionConfigured(blConfig);
    const bool bulletVisionConfigured = !missileVisionConfigured && isBulletVisionConfigured(blConfig);
    const bool visionConfigured = missileVisionConfigured || bulletVisionConfigured;
    const Vec3 selfBlPos(nextBl->x(), nextBl->y(), nextBl->z());

    uint64_t effTargetUd = currBl.target_ud();
    if (0 != effTargetUd && !isHopperMissileTargetEligible(effTargetUd, currBl.team_id())) {
        effTargetUd = 0;
    }

    if (visionConfigured) {
        if (0 != effTargetUd) {
            // [REMINDER] "target_ud" escapes vision => it's dropped, and might be re-acquired by the periodic search below.
            effTargetUd = bulletVisionConfigured
                ? searchBulletTargetInVision(currBl, blConfig, effTargetUd, false, selfBlPos, currBl.offender_ud(), selfBlBodyID)
                : searchHopperMissileTargetInVision(currBl, blConfig, effTargetUd, false, selfBlPos, selfBlBodyID);
        } else if (0 == (blConfig->missile_search_interval_pow2minus1() & currBl.frames_in_bl_state())) {
            // [REMINDER] The very same "&" trick as "CharacterConfig.vision_search_interval_pow2_minus_1" used by "BaseNpcReaction".
            effTargetUd = bulletVisionConfigured
                ? searchBulletTargetInVision(currBl, blConfig, 0, true, selfBlPos, currBl.offender_ud(), selfBlBodyID)
                : searchHopperMissileTargetInVision(currBl, blConfig, 0, true, selfBlPos, selfBlBodyID);
        }
    }

    if (effTargetUd != currBl.target_ud()) {
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << ", hopper_missile bullet ud=" << selfBlUd << " (skillId=" << currBl.skill_id() << ", hit=" << currBl.active_skill_hit() << ") retargeted from targetUd=" << currBl.target_ud() << " to targetUd=" << effTargetUd << ", visionConfigured=" << visionConfigured << ", framesInBlState=" << currBl.frames_in_bl_state();
        Debug::Log(oss.str(), DColor::Yellow);
#endif
        nextBl->set_target_ud(effTargetUd);
    }
    if (0 == effTargetUd) return;

    const RVec3 targetPos = getColliderPositionByUd(effTargetUd, biNoLock);
    if (targetPos.IsNaN()) {
        // The target body is gone (e.g. just died and left the physics world).
        nextBl->set_target_ud(0);
        return;
    }

    /*
    [REMINDER] Everything below is INTENTIONALLY free of "atan2"/"sin"/"cos": the C++ standard does NOT require the trigonometric functions to be correctly rounded, i.e. two libm implementations may disagree in the last bits -- which is exactly the kind of drift that makes a rollback replay diverge -- while IEEE-754 DOES require "+,-,*,/" to be exactly reproducible.

    Hence the heading is kept as a UNIT VECTOR (2D) and the turn is applied as a QUATERNION multiplication:
    - "does the bullet point at the target" is decided with "dot"/"cross" of the two unit headings (see below) instead of "atan2"ing them;
    - the per-rdf turn quaternion's half-angle "(w, z)" is obtained algebraically from "tan(turnAngle/2)" (a 3-term Taylor series, i.e. arithmetic only), which the "fast inverse square root" then normalizes;
    - the only remaining length operation is Jolt's own "Quat::sFromTo" (used for the final snap onto the target), whose internal "sqrt" is correctly rounded by IEEE-754 anyway.
    */
    const float currVelX = nextBl->vel_x();
    const float currVelY = nextBl->vel_y();
    const float speedSquared = currVelX*currVelX + currVelY*currVelY;
    if (BaseBattleCollisionFilter::IsLengthSquaredNearZero(speedSquared)) return; // Air damped to a halt, i.e. about to vanish -- keep it as is.

    const float targetPosDiffX = (float)(targetPos.GetX() - nextBl->x());
    const float targetPosDiffY = (float)(targetPos.GetY() - nextBl->y());
    const float targetPosDiffSquared = targetPosDiffX*targetPosDiffX + targetPosDiffY*targetPosDiffY;
    if (BaseBattleCollisionFilter::IsLengthSquaredNearZero(targetPosDiffSquared)) return;

    // [REMINDER] Normalized with the REFINED fast inverse square root, see "InvSqrt32Refined" -- both directions must stay unit-length for "dot"/"cross" of them to be "cos"/"sin" of the angle between them.
    const float currHeadingInvLen = BaseBattleCollisionFilter::InvSqrt32Refined(speedSquared);
    const float targetHeadingInvLen = BaseBattleCollisionFilter::InvSqrt32Refined(targetPosDiffSquared);
    const float currHeadingX = currVelX*currHeadingInvLen, currHeadingY = currVelY*currHeadingInvLen;
    const float targetHeadingX = targetPosDiffX*targetHeadingInvLen, targetHeadingY = targetPosDiffY*targetHeadingInvLen;

    /*
    For two unit vectors "a" (current heading) and "b" (heading to "target_ud"): "a.b == cos(theta)" and "a x b == sin(theta)".

    - "already pointing at it within cAngleEps" is therefore "|a x b| <= cAngleEps", which is deliberate: "sin(theta)" needs no normalization of its own and, unlike "cos"-based forms ("2 - 2*cos(theta)"), it does NOT suffer from catastrophic cancellation when "theta" is tiny -- i.e. it still resolves the "cAngleEps == PI/1440" threshold exactly. The "0 < a.b" half is required because "|a x b|" alone cannot tell "theta" from "PI - theta".
    */
    const float crossCurrentToTarget = currHeadingX*targetHeadingY - currHeadingY*targetHeadingX;
    const float headingAlignment = currHeadingX*targetHeadingX + currHeadingY*targetHeadingY;
    if (0.0f < headingAlignment && crossCurrentToTarget*crossCurrentToTarget <= cAngleEps*cAngleEps) {
        // Already pointing at "target_ud" within "cAngleEps".
        return;
    }

    float turnAnglePerRdf = blConfig->missile_angular_speed() * dt;
    if (JPH_PI < turnAnglePerRdf) {
        // A half turn per rdf is already an instantaneous snap, moreover the series below is meant for "|x| < PI/2"-ish inputs.
        turnAnglePerRdf = JPH_PI;
    }

    /*
    "halfAngleTan == tan(turnAnglePerRdf/2)" via its 3-term Taylor series "x/2*(1 + x^2/12 + O(x^4))", which the fast inverse square root then normalizes: "(x=0, y=0, z=sin(halfAngle), w=cos(halfAngle)) == normalize(1, halfAngleTan)" rotates by exactly "2*atan(halfAngleTan) == turnAnglePerRdf".
    */
    const float halfAngleTan = 0.5f*turnAnglePerRdf*(1.0f + turnAnglePerRdf*turnAnglePerRdf/12.0f);
    const float turnQuatInvLen = BaseBattleCollisionFilter::InvSqrt32Refined(1.0f + halfAngleTan*halfAngleTan);
    const float sinHalfTurnAngle = halfAngleTan*turnQuatInvLen; // == "sin(turnAnglePerRdf/2)"
    const float cosHalfTurnAngle = turnQuatInvLen;              // == "cos(turnAnglePerRdf/2)"

    Quat effTurn;
    /*
    "|b - a|^2 == 2 - 2*cos(theta)" is the squared CHORD between the two unit headings, and the chord is monotonic in "theta" over [0, PI], so comparing it against the chord of one rdf's turn ("2*sin(turnAnglePerRdf/2)") is the same as comparing "theta" against "turnAnglePerRdf" -- without ever materializing an angle.
    */
    const float remainChordSquared = 2.0f - 2.0f*headingAlignment;
    const float turnChord = 2.0f*sinHalfTurnAngle; // == "2*sin(turnAnglePerRdf/2)"
    if (remainChordSquared <= turnChord*turnChord) {
        // The remaining turn fits in this rdf's budget: rotate ONTO "target_ud" exactly (a quaternion "from->to", no angle needed), which also keeps "|Bullet.vel_*|" intact.
        effTurn = Quat::sFromTo(Vec3(currHeadingX, currHeadingY, 0), Vec3(targetHeadingX, targetHeadingY, 0));
    } else {
        // Rotate by exactly one rdf's worth of turn, in the direction "target_ud" lies in ("cross" is "sin(theta)", whose sign is the turn direction; an exactly opposite target is a legitimate tie broken towards +Z).
        const float turnSign = (0.0f <= crossCurrentToTarget ? 1.0f : -1.0f);
        effTurn = Quat(0, 0, turnSign*sinHalfTurnAngle, cosHalfTurnAngle);
    }

    /*
    [WARNING] By rotating BOTH the velocity and the rotation with the very same quaternion, the bullet's local X axis stays aligned with its velocity (they were aligned upon emission, see "blEffVelocity = blEffQ*blInitVelocity"), hence "render_rotation_along_velocity" and the body collider shape stay consistent with the curved trajectory -- and unlike "Quat::sRotation(cZAxis, angle)" no angle is ever materialized, while an author-configured local spin offset about that X axis is preserved too.
    */
    const Vec3 newVel = effTurn*Vec3(currVelX, currVelY, 0);
    nextBl->set_vel_x(newVel.GetX());
    nextBl->set_vel_y(newVel.GetY());
    nextBl->set_vel_z(0);

    const Quat newQ = effTurn*Quat(nextBl->q_x(), nextBl->q_y(), nextBl->q_z(), nextBl->q_w());
    nextBl->set_q_x(newQ.GetX());
    nextBl->set_q_y(newQ.GetY());
    nextBl->set_q_z(newQ.GetZ());
    nextBl->set_q_w(newQ.GetW());
}

bool BaseBattle::addNewTerrainSpikeToNextFrame(const int currRdfId, const Vec3& pos, const Quat& rot, RenderFrame* nextRdf, const uint64_t offenderUd, const int bulletTeamId, const uint32_t terrainSpikeSectionIndex) {
    uint32_t oldNextRdfBulletCount = mNextRdfBulletCount.fetch_add(1, std::memory_order_relaxed);
    if (oldNextRdfBulletCount >= globalPrimitiveConsts->default_prealloc_bullet_capacity()) {
        reportPreallocationOverflow("Bullet");
#ifndef  NDEBUG
        std::ostringstream oss;
        oss << "addNewTerrainSpikeToNextFrame/@currRdfId=" << currRdfId << ", offenderUd=" << offenderUd << ", oldNextRdfBulletCount=" << oldNextRdfBulletCount << ": bullet overwhelming#1";
        Debug::Log(oss.str(), DColor::Orange);
#endif // ! NDEBUG
        --mNextRdfBulletCount;
        return false;
    }
    
    auto initBlState = BulletState::StartUp;
    int initFramesInBlState = 0;

    int oldNextRdfBulletIdCounter = mNextRdfBulletIdCounter.fetch_add(1, std::memory_order_relaxed);
    if (oldNextRdfBulletCount > cMaxBulletId) {
        oldNextRdfBulletCount = 1;
    }
    Bullet* nextBl = mutablePreallocatedSlot(nextRdf->mutable_bullets(), oldNextRdfBulletCount);
    if (nullptr == nextBl) {
        --mNextRdfBulletCount;
        return false;
    }
#ifndef  NDEBUG
    if (globalPrimitiveConsts->terminating_bullet_id() != nextBl->id()) {
        std::ostringstream oss;
        oss << "addNewTerrainSpikeToNextFrame/@currRdfId=" << currRdfId << ", a new startup bullet with newBulletId=" << oldNextRdfBulletIdCounter << " will override oldBulletId=" << nextBl->id() << ", oldNextRdfBulletCount=" << oldNextRdfBulletCount << ".";
        Debug::Log(oss.str(), DColor::Orange);
     } 
#endif // ! NDEBUG
    nextBl->Clear(); // [REMINDER] There's no embedded pb-message field in "Bullet", feel free to clear.
    nextBl->set_id(oldNextRdfBulletIdCounter);
    nextBl->set_originated_render_frame_id(currRdfId);
    nextBl->set_bl_state(initBlState);
    nextBl->set_frames_in_bl_state(initFramesInBlState);
    auto ud = calcUserData(*nextBl);
    nextBl->set_offender_ud(offenderUd);
    nextBl->set_ud(ud);
    nextBl->set_originated_x(pos.GetX());
    nextBl->set_originated_y(pos.GetY());
    nextBl->set_originated_z(pos.GetZ());
    nextBl->set_x(pos.GetX());
    nextBl->set_y(pos.GetY());
    nextBl->set_z(pos.GetZ());
    nextBl->set_q_x(rot.GetX());
    nextBl->set_q_y(rot.GetY());
    nextBl->set_q_z(rot.GetZ());
    nextBl->set_q_w(rot.GetW());
    nextBl->set_team_id(bulletTeamId);

    nextBl->set_vel_x(0);
    nextBl->set_vel_y(0);
    nextBl->set_vel_z(0);
    nextBl->set_skill_id(globalPrimitiveConsts->terrain_spike_skill_id());
    nextBl->set_active_skill_hit(1);
    nextBl->set_repeat_quota_left(0);
    nextBl->set_terrain_spike_section_index(terrainSpikeSectionIndex);

    return true;
}

void BaseBattle::summonNpc(const int currRdfId, const Bullet& bl, const uint32_t chSpeciesId, const int initFramesToRecover, RenderFrame* nextRdf, const uint32_t prevFrameNpcCount) {
    const CharacterConfig* ccToSpawn = getCc(chSpeciesId);
    JPH_ASSERT(nullptr != ccToSpawn);

    /*
    [Summon] The summonee is fully determined by the carrier bullet itself:
    - "x/y" is the summon point, i.e. the summoner's position at emission plus the carrier's own (facing-mirrored) "hitbox_offset_x/y", which is exactly where the client draws the swirl;
    - "q_x..q_w" is the emission facing (a "BulletType.Summon" carrier is created with a +/-x facing quat, see "addNewCharacterBulletToNextFrame");
    - "team_id" was inherited from the summoner when the bullet was created.
    */
    Quat blQ(bl.q_x(), bl.q_y(), bl.q_z(), bl.q_w());
    Vec3 blFacing;
    BaseBattleCollisionFilter::calcQFacing(bl, blQ, blFacing);
    Quat summonQ = (0 < blFacing.GetX() ? cIdentityQ : cTurnbackAroundYAxis);

    const float newX = bl.x();
    const float newY = bl.y() + ccToSpawn->shrinked_capsule_half_height();

    addNewNpcToNextFrame(currRdfId, newX, newY, summonQ.GetX(), summonQ.GetY(), summonQ.GetZ(), summonQ.GetW(), chSpeciesId, bl.team_id(), NpcGoal::NPatrol, initFramesToRecover, nextRdf, globalPrimitiveConsts->terminating_trigger_id(), 0, globalPrimitiveConsts->terminating_trigger_id(), (uint64_t)bl.id(), prevFrameNpcCount);
}

bool BaseBattle::addNewNpcToNextFrame(int currRdfId, float x, float y, float qx, float qy, float qz, float qw, uint32_t chSpeciesId, int teamId, NpcGoal initGoal, int initFramesToRecover, RenderFrame* nextRdf, uint32_t publishingToTriggerIdUponExhausted, uint64_t waveNpcKilledMaskCounter, uint32_t subscribesToTriggerId, const uint64_t dropPktSpawnKey, const uint32_t prevFrameNpcCount) {
    uint32_t oldNextRdfNpcCount = mNextRdfNpcCount.fetch_add(1, std::memory_order_relaxed);

    if (oldNextRdfNpcCount >= globalPrimitiveConsts->default_prealloc_npc_capacity()) {
        reportPreallocationOverflow("Npc");
#ifndef  NDEBUG
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << ", oldNextRdfNpcCount=" << oldNextRdfNpcCount << ": npc overwhelming#1";
        Debug::Log(oss.str(), DColor::Orange);
#endif // ! NDEBUG
        --mNextRdfNpcCount;
        return false;
    }
    const CharacterConfig* chConfig = getCc(chSpeciesId);
    // Anti-gravity flyers (e.g. Bat1) rest in their airborne idle state; ordinary gravity-omitting flyers still use
    // Walking as before.
    CharacterState initChState = chConfig->omit_gravity()
        ? (chConfig->anti_gravity_when_idle() ? InAirIdle1NoJump : Walking)
        : Idle1;
    int oldNextRdfNpcIdCounter = mNextRdfNpcIdCounter.fetch_add(1, std::memory_order_relaxed);
    auto nextNpc = mutablePreallocatedSlot(nextRdf->mutable_npcs(), oldNextRdfNpcCount);

    if (nullptr == nextNpc) {
        --mNextRdfNpcCount;
        return false;
    }

    ClearNpcChd(nextNpc);
    
    CharacterDownsync* nextChd = nextNpc->mutable_chd();
    
    nextNpc->set_id(oldNextRdfNpcIdCounter);

    nextNpc->set_activated_rdf_id(currRdfId);
    nextNpc->set_goal_as_npc(initGoal);
    nextNpc->set_publishing_to_trigger_id_upon_exhausted(publishingToTriggerIdUponExhausted);
    nextNpc->set_subscribes_to_trigger_id(subscribesToTriggerId);
    nextNpc->set_publishing_mask_upon_exhausted(waveNpcKilledMaskCounter);

    nextChd->set_species_id(chSpeciesId);
    nextChd->set_x(x);
    nextChd->set_y(y - chConfig->shrinked_capsule_half_height());
    nextChd->set_z(0);

    nextChd->set_q_x(qx);
    nextChd->set_q_y(qy);
    nextChd->set_q_z(qz);
    nextChd->set_q_w(qw);

    nextChd->set_bullet_team_id(teamId);

    nextChd->set_omit_gravity(false); // [TODO] Make this configurable
    nextChd->set_ch_state(InAirIdle1NoJump);
    nextChd->set_frames_in_ch_state(0);
    nextChd->set_frames_to_recover(initFramesToRecover);
    // Every spawned NPC, summons included, gets only the standard short spawn grace; the summoner's windup
    // invincibility is a separate per-skill "startup_invincible_frames" grant on that character.
    nextChd->set_frames_invincible(8);

    nextChd->set_hp(chConfig->hp());
    nextChd->set_mp(chConfig->mp());

    if (chConfig->always_def1()) {
        nextChd->set_remaining_def1_quota(chConfig->default_def1_quota());
    }

    Quat nextChdQ;
    Vec3 nextChdFacing;
    BaseBattleCollisionFilter::calcChdFacing((*nextChd), nextChdQ, nextChdFacing);
    
    switch (initGoal) {
        case NPatrol:
        case NPathPatrol: {
            // [TODO] What if "(true == cc.omit_gravity() || true == nextChd.omit_gravity())"
            if (0 < initFramesToRecover) {
                // [Summon] The summoned NPC materializes inside the blackhole: hold still (no cue, no velocity)
                // while "frames_to_recover" counts down, so it only starts walking out as the swirl diffuses.
                nextNpc->set_cached_cue_cmd(0);
                nextChd->set_vel_x(0);
                nextChd->set_vel_y(0);
                nextChd->set_vel_z(0);
            } else if (0 < nextChdFacing.GetX()) {
                nextNpc->set_cached_cue_cmd(3);
                nextChd->set_vel_x(chConfig->speed()*nextChdFacing.GetX());
                nextChd->set_vel_y(chConfig->speed()*nextChdFacing.GetY());
                nextChd->set_vel_z(chConfig->speed()*nextChdFacing.GetZ());
            } else if (0 > nextChdFacing.GetX()) {
                nextNpc->set_cached_cue_cmd(4);
                nextChd->set_vel_x(chConfig->speed()*nextChdFacing.GetX());
                nextChd->set_vel_y(chConfig->speed()*nextChdFacing.GetY());
                nextChd->set_vel_z(chConfig->speed()*nextChdFacing.GetZ());
            } else {
                // [TODO] Log this edge case.
                nextNpc->set_cached_cue_cmd(0);
                nextChd->set_vel_x(0);
                nextChd->set_vel_y(0);
                nextChd->set_vel_z(0);
            } 
            break;
        }
        default: {
            nextNpc->set_cached_cue_cmd(0);
            nextChd->set_vel_x(0);
            nextChd->set_vel_y(0);
            nextChd->set_vel_z(0);
            break;
        }
    }

    FillInventoryFromConfig(chConfig, nextChd, nullptr); // [TODO] There's currently no way to apply overrides to spawned NPCs. 
    fillKinematicKnobsFromConfig(chConfig, nextChd);
    
    return true;
}

int BaseBattle::addPkConsumedToNextFrame(const int currRdfId, RenderFrame* nextRdf, const Pickable* referencePk, const uint64_t pickerUd) {
    uint32_t oldNextRdfPickableCount = mNextRdfPickableCount.fetch_add(1, std::memory_order_relaxed);
    if (oldNextRdfPickableCount >= globalPrimitiveConsts->default_prealloc_pickable_capacity()) {
        reportPreallocationOverflow("Pickable");
#ifndef  NDEBUG
        std::ostringstream oss;
        oss << "addPkConsumedToNextFrame/@currRdfId=" << currRdfId << ", pickableId=" << referencePk->id() << ", oldNextRdfPickableCount=" << oldNextRdfPickableCount << ": pickable overwhelming when adding consumed#1";
        Debug::Log(oss.str(), DColor::Orange);
#endif // ! NDEBUG
        --mNextRdfPickableCount;
        return globalPrimitiveConsts->terminating_pickable_id();
    }

    auto initPkState = PickableState::PConsumed;
    int initFramesInPkState = 0;

    int oldNextRdfPickableIdCounter = mNextRdfPickableIdCounter.fetch_add(1, std::memory_order_relaxed);
    Pickable* nextPk = mutablePreallocatedSlot(nextRdf->mutable_pickables(), oldNextRdfPickableCount);
    if (nullptr == nextPk) {
        --mNextRdfPickableCount;
        return globalPrimitiveConsts->terminating_pickable_id();
    }
#ifndef  NDEBUG
    if (globalPrimitiveConsts->terminating_pickable_id() != nextPk->id()) {
        std::ostringstream oss;
        oss << "addPkConsumedToNextFrame/@currRdfId=" << currRdfId << ", a consumed record with newPickableId=" << oldNextRdfPickableIdCounter << " will override oldPickableId=" << nextPk->id() << ", oldNextRdfPickableCount=" << oldNextRdfPickableCount << ".";
        Debug::Log(oss.str(), DColor::Orange);
     } 
#endif // ! NDEBUG
    CopyPickable(referencePk, nextPk);
    nextPk->set_id(oldNextRdfPickableIdCounter);
    nextPk->set_pk_state(initPkState);
    nextPk->set_frames_in_pk_state(initFramesInPkState);
    nextPk->set_vel_x(0);
    nextPk->set_vel_y(0);
    nextPk->set_vel_z(0);
    nextPk->set_remaining_lifetime_rdf_count(globalPrimitiveConsts->default_pickable_consumed_anim_frames());
    nextPk->set_remaining_recur_quota(0);
    nextPk->set_picker_ud(pickerUd);

    return oldNextRdfPickableIdCounter;
}

int BaseBattle::addNewPickableToNextFrame(const int currRdfId, RenderFrame* nextRdf, const uint32_t pType, const Vec3& newPos, const Vec3& newVel, const int quota, const int lifetimeRdfCount) {
    uint32_t oldNextRdfPickableCount = mNextRdfPickableCount.fetch_add(1, std::memory_order_relaxed);
    if (oldNextRdfPickableCount >= globalPrimitiveConsts->default_prealloc_pickable_capacity()) {
        reportPreallocationOverflow("Pickable");
#ifndef  NDEBUG
        std::ostringstream oss;
        oss << "addNewPickableToNextFrame/@currRdfId=" << currRdfId << ", oldNextRdfPickableCount=" << oldNextRdfPickableCount << ": pickable overwhelming#1";
        Debug::Log(oss.str(), DColor::Orange);
#endif // ! NDEBUG
        --mNextRdfPickableCount;
        return globalPrimitiveConsts->terminating_pickable_id();
    }

    auto initPkState = PickableState::PIdle;
    int initFramesInPkState = 0;

    int oldNextRdfPickableIdCounter = mNextRdfPickableIdCounter.fetch_add(1, std::memory_order_relaxed);
    Pickable* nextPk = mutablePreallocatedSlot(nextRdf->mutable_pickables(), oldNextRdfPickableCount);
    if (nullptr == nextPk) {
        --mNextRdfPickableCount;
        return globalPrimitiveConsts->terminating_pickable_id();
    }
#ifndef  NDEBUG
    if (globalPrimitiveConsts->terminating_pickable_id() != nextPk->id()) {
        std::ostringstream oss;
        oss << "addNewPickableToNextFrame/@currRdfId=" << currRdfId << ", a new record with newPickableId=" << oldNextRdfPickableIdCounter << " will override oldPickableId=" << nextPk->id() << ", oldNextRdfPickableCount=" << oldNextRdfPickableCount << ".";
        Debug::Log(oss.str(), DColor::Orange);
     } 
#endif // ! NDEBUG
    ClearPickable(nextPk);
    nextPk->set_id(oldNextRdfPickableIdCounter);
    nextPk->set_pickup_type(pType);
    nextPk->set_pk_state(initPkState);
    nextPk->set_frames_in_pk_state(initFramesInPkState);
    nextPk->set_x(newPos.GetX());
    nextPk->set_y(newPos.GetY());
    nextPk->set_z(newPos.GetZ());
    nextPk->set_vel_x(newVel.GetX());
    nextPk->set_vel_y(newVel.GetY());
    nextPk->set_vel_z(newVel.GetZ());
    nextPk->set_remaining_lifetime_rdf_count(lifetimeRdfCount); 
    nextPk->set_remaining_recur_quota(quota);
    nextPk->set_picker_ud(0);

    return oldNextRdfPickableIdCounter;
}

int BaseBattle::AddTrapToRdf(int inRdfId, const uint32_t tpt, const float posX, const float posY, const float posZ, const float velX, const float velY, const float boxHalfSizeX, const float boxHalfSizeY, const int hpOverride, const int bulletTeamIdOverride) {
    RenderFrame* rdf = rdfBuffer.GetByFrameId(inRdfId);
    if (nullptr == rdf) return 0;
    auto configIt = globalConfigConsts->trap_configs().find(tpt);
    if (configIt == globalConfigConsts->trap_configs().end()) return 0;
    const TrapConfig& tpConfig = configIt->second;
    int effBulletTeamId = bulletTeamIdOverride;
    if (0 >= effBulletTeamId) {
        effBulletTeamId = tpConfig.has_bullet_team_id() ? tpConfig.bullet_team_id() : globalPrimitiveConsts->default_trap_bullet_team_id();
    }

    uint32_t oldDynamicTrapCount = rdf->dynamic_trap_count();
    if (oldDynamicTrapCount >= static_cast<uint32_t>(rdf->dynamic_traps_size())) {
        auto* added = rdf->add_dynamic_traps();
        added->set_id(globalPrimitiveConsts->terminating_trap_id());
        while (added->bullet_immune_records_size() < globalPrimitiveConsts->default_per_character_immune_bullet_record_capacity()) {
            auto* rec = added->add_bullet_immune_records();
            rec->set_bullet_id(globalPrimitiveConsts->terminating_bullet_id());
            rec->set_remaining_lifetime_rdf_count(0);
        }
    }
    Trap* nextTp = mutablePreallocatedSlot(rdf->mutable_dynamic_traps(), oldDynamicTrapCount);
    if (nullptr == nextTp) return 0;
    uint32_t newTrapId = std::max(1u, rdf->trap_id_counter());
    rdf->set_trap_id_counter(newTrapId + 1);
    rdf->set_dynamic_trap_count(oldDynamicTrapCount + 1);
    startingTrapCapacity = std::max(startingTrapCapacity, static_cast<int>(oldDynamicTrapCount) + 2);
    nextTp->set_id(newTrapId);
    nextTp->set_tpt(tpt);
    nextTp->set_team_id(effBulletTeamId);
    nextTp->set_trap_state(TrapState::TpIdle);
    nextTp->set_frames_in_trap_state(0);
    nextTp->set_x(posX);
    nextTp->set_y(posY);
    nextTp->set_z(posZ);
    nextTp->set_q_x(0);
    nextTp->set_q_y(0);
    nextTp->set_q_z(0);
    nextTp->set_q_w(1);
    nextTp->set_vel_x(velX);
    nextTp->set_vel_y(velY);
    nextTp->set_vel_z(0);
    nextTp->set_ang_vel_x(0);
    nextTp->set_ang_vel_y(0);
    nextTp->set_ang_vel_z(0);
    nextTp->set_constraint_bias(0);
    nextTp->set_hp(hpOverride > 0 ? hpOverride : tpConfig.hp());
    nextTp->set_damaged_hint_rdf_countdown(0);
    nextTp->set_damaged_elemental_attrs(0);
    nextTp->set_bir_count(0);

    const float effBoxHalfSizeX = 0 < boxHalfSizeX ? boxHalfSizeX : tpConfig.default_box_half_size_x();
    const float effBoxHalfSizeY = 0 < boxHalfSizeY ? boxHalfSizeY : tpConfig.default_box_half_size_y();
    auto* effConfig = google::protobuf::Arena::Create<TrapConfigFromTiled>(&pbTempAllocator);
    effConfig->set_id(newTrapId);
    effConfig->set_tpt(tpt);
    effConfig->set_bullet_team_id(effBulletTeamId);
    effConfig->set_name(tpConfig.name());
    effConfig->set_quota(globalPrimitiveConsts->magic_quota_infinite());
    effConfig->set_box_half_size_x(effBoxHalfSizeX);
    effConfig->set_box_half_size_y(effBoxHalfSizeY);
    effConfig->set_render_box_half_size_x(effBoxHalfSizeX);
    effConfig->set_render_box_half_size_y(effBoxHalfSizeY);
    effConfig->set_init_x(posX);
    effConfig->set_init_y(posY);
    effConfig->set_init_z(posZ);
    effConfig->set_init_q_w(1);
    effConfig->set_init_linear_vel_x(velX);
    effConfig->set_init_linear_vel_y(velY);
    effConfig->set_init_linear_vel_z(0);
    effConfig->set_hp(nextTp->hp());
    effConfig->set_destructible(tpConfig.destructible());
    effConfig->set_allows_rotation_from_phy_sys(tpConfig.allows_rotation_from_phy_sys());
    effConfig->set_gravity_factor(tpConfig.gravity_factor());
    effConfig->set_friction(tpConfig.has_friction() ? tpConfig.friction() : globalPrimitiveConsts->default_trap_friction());
    effConfig->set_restitution(tpConfig.has_restitution() ? tpConfig.restitution() : globalPrimitiveConsts->default_trap_restitution());
    effConfig->set_collider_density(tpConfig.has_collider_density() ? tpConfig.collider_density() : cDefaultTpDensity);
    effConfig->set_cooldown_rdf_count(tpConfig.default_cooldown_rdf_count());
    trapConfigFromTileDict[newTrapId] = effConfig;

    return static_cast<int>(newTrapId);
}

bool BaseBattle::SetTriggerSubCycleIndex(int inRdfId, const uint32_t triggerId, const int newSubCycleIndex) {
    RenderFrame* rdf = rdfBuffer.GetByFrameId(inRdfId);
    if (nullptr == rdf) return false;
    for (int i = 0; i < rdf->trigger_count(); i++) {
        Trigger* tr = rdf->mutable_triggers(i);
        if (triggerId == tr->id()) {
            tr->set_sub_cycle_index(newSubCycleIndex);
            return true;
        }
    }
    return false;
}

int BaseBattle::resolveTrapBulletTeamId(const Trap& currTp, const TrapConfigFromTiled* tpConfigFromTile) const {
    if (0 < currTp.team_id()) return currTp.team_id();
    if (nullptr != tpConfigFromTile && tpConfigFromTile->has_bullet_team_id()) return tpConfigFromTile->bullet_team_id();
    return globalPrimitiveConsts->default_trap_bullet_team_id();
}

template <typename OwnerT>
void BaseBattle::leftShiftDeadBlImmuneRecords(int currRdfId, OwnerT* nextOwner) {
    int aliveI = 0, candI = 0;
    while (candI < nextOwner->bir_count()) {
        const BulletImmuneRecord* cand = &(nextOwner->bullet_immune_records(candI));
        if (globalPrimitiveConsts->terminating_bullet_id() == cand->bullet_id()) {
            break;
        }

        while (globalPrimitiveConsts->terminating_bullet_id() != cand->bullet_id() && 0 >= cand->remaining_lifetime_rdf_count()) {
            // meets a dead "BulletImmuneRecord", moves to next
            candI++;
            if (candI >= nextOwner->bir_count()) break;
            cand = &(nextOwner->bullet_immune_records(candI));
        }

        if (candI >= nextOwner->bir_count() || globalPrimitiveConsts->terminating_bullet_id() == nextOwner->bullet_immune_records(candI).bullet_id()) {
            break;
        }

        if (candI != aliveI) {
            const BulletImmuneRecord& src = nextOwner->bullet_immune_records(candI);
            auto dst = nextOwner->mutable_bullet_immune_records(aliveI);
            dst->CopyFrom(src); // Cheap because all fields of "BulletImmuneRecord" are primitive types
        }

        candI++;
        aliveI++;
    }

    if (aliveI < nextOwner->bullet_immune_records_size()) {
        auto* terminatingCand = nextOwner->mutable_bullet_immune_records(aliveI);
        ClearBulletImmuneRecord(terminatingCand);
    }
    nextOwner->set_bir_count(aliveI);
}

void BaseBattle::elapse1RdfForRdf(const int currRdfId, RenderFrame* nextRdf) {
    for (int i = 0; i < playersCnt; i++) {
        auto player = nextRdf->mutable_players(i);
        const CharacterConfig* cc = getCc(player->chd().species_id());
        elapse1RdfForPlayerChd(currRdfId, player, cc);
    }

    for (int i = 0; i < nextRdf->npc_count(); i++) {
        auto npc = nextRdf->mutable_npcs(i);
        if (globalPrimitiveConsts->terminating_character_id() == npc->id()) break;
        const CharacterConfig* cc = getCc(npc->chd().species_id());
        elapse1RdfForNpcChd(currRdfId, npc, cc);
    }

    for (int i = 0; i < nextRdf->bullet_count(); i++) {
        auto bl = nextRdf->mutable_bullets(i);
        if (globalPrimitiveConsts->terminating_bullet_id() == bl->id()) break;
        const Skill* skill = nullptr;
        const BulletConfig* bulletConfig = nullptr;
        FindBulletConfig(bl->skill_id(), bl->active_skill_hit(), skill, bulletConfig, globalConfigConsts->skill_configs());
        if (nullptr == skill || nullptr == bulletConfig) {
            continue;
        }
        elapse1RdfForBl(currRdfId, bl, skill, bulletConfig);
    }

    for (int i = 0; i < nextRdf->dynamic_trap_count(); i++) {
        auto tp = nextRdf->mutable_dynamic_traps(i);
        if (globalPrimitiveConsts->terminating_trap_id() == tp->id()) break;
        elapse1RdfForTrap(currRdfId, tp);
    }

    for (int i = 0; i < nextRdf->trigger_count(); i++) {
        auto tr = nextRdf->mutable_triggers(i);
        if (globalPrimitiveConsts->terminating_trigger_id() == tr->id()) break;
        elapse1RdfForTrigger(tr);
    }

    for (int i = 0; i < nextRdf->pickable_count(); i++) {
        auto pk = nextRdf->mutable_pickables(i);
        if (globalPrimitiveConsts->terminating_pickable_id() == pk->id()) break;
        elapse1RdfForPickable(pk);
    }
}

void BaseBattle::elapse1RdfForPlayerChd(const int currRdfId, PlayerCharacterDownsync* playerChd, const CharacterConfig* cc) {
    auto chd = playerChd->mutable_chd();
    const uint64_t ud = calcUserData(*playerChd);
    auto* chOverride = getChOverride(ud);
    elapse1RdfForChd(currRdfId, ud, chd, cc, chOverride);
    playerChd->set_not_enough_mp_hint_rdf_countdown(0 < playerChd->not_enough_mp_hint_rdf_countdown() ? playerChd->not_enough_mp_hint_rdf_countdown() - 1 : 0);
}

void BaseBattle::elapse1RdfForNpcChd(const int currRdfId, NpcCharacterDownsync* npcChd, const CharacterConfig* cc) {
    auto chd = npcChd->mutable_chd();
    const uint64_t ud = calcUserData(*npcChd);
    auto* chOverride = getChOverride(ud);
    elapse1RdfForChd(currRdfId, ud, chd, cc, chOverride);
    npcChd->set_frames_in_patrol_cue(0 < npcChd->frames_in_patrol_cue() ? npcChd->frames_in_patrol_cue() - 1 : 0);
    if (0 < npcChd->revenge_rdf_countdown()) {
        npcChd->set_revenge_rdf_countdown(npcChd->revenge_rdf_countdown() - 1);
    } else {
        npcChd->set_to_revenge_ud(0);
        npcChd->set_revenge_rdf_countdown(0);
    }
}

void BaseBattle::elapse1RdfForChd(const int currRdfId, const uint64_t ud, CharacterDownsync* cd, const CharacterConfig* cc, const CharacterBattleSpecificConfig* characterOverride) {
    if (0 < cd->hit_self_stun_frames()) {
        int newHitSelfStunFrames = cd->hit_self_stun_frames() - 1;
/*
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << " characterUd=" << ud << " setting hit_self_stun_frames to " << newHitSelfStunFrames;
        Debug::Log(oss.str(), DColor::Orange);
#endif
*/
        cd->set_hit_self_stun_frames(newHitSelfStunFrames);
    } else {
        cd->set_hit_self_stun_frames(0);
    }
    
    int newFramesInChState = cd->frames_in_ch_state();
    if (globalPrimitiveConsts->magic_rdf_cnt_infinite() > cd->frames_to_recover()) {
        // The regular case
        cd->set_frames_to_recover((0 < cd->frames_to_recover() ? cd->frames_to_recover() - 1 : 0));
        ++newFramesInChState; // Regardless of "MagicRdfCntInfinite <= newFramesInChState" or not, this is for playing cooldown animation of GroundImpact or WallImpact skills.
    } else {
        // "cd->frames_to_recover()" remains unchanged
        if (globalPrimitiveConsts->magic_rdf_cnt_infinite() > newFramesInChState) {
            ++newFramesInChState;
        } // Otherwise saturates but no need to rotate
    }
    cd->set_frames_in_ch_state(newFramesInChState);

    int oldDef1BrokenRdfCountdown = cd->def1_broken_rdf_countdown();
    int newDef1BrokenRdfCountdown = oldDef1BrokenRdfCountdown - 1;
    if (0 > newDef1BrokenRdfCountdown) {
        newDef1BrokenRdfCountdown = 0;
    }
    cd->set_def1_broken_rdf_countdown(newDef1BrokenRdfCountdown);
    if (0 < oldDef1BrokenRdfCountdown && 0 >= newDef1BrokenRdfCountdown) {
        if (cc->always_def1()) {
            cd->set_remaining_def1_quota(cc->default_def1_quota());
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", character ud=" << ud << ", replenished remaining_def1_quota=" << cd->remaining_def1_quota() << " due to Def1Broken countdown finsihed" << std::endl;
            Debug::Log(oss.str(), DColor::Yellow);
        } else {
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", character ud=" << ud << ", Def1Broken countdown finsihed" << std::endl;
            Debug::Log(oss.str(), DColor::Yellow);
#endif
        }
        
    }

    if (globalPrimitiveConsts->terminating_lower_part_rdf_cnt() != cd->lower_part_rdf_cnt()) {  
        int newLowerPartRdfCnt = cd->lower_part_rdf_cnt();
        if (globalPrimitiveConsts->magic_rdf_cnt_infinite() > cd->frames_to_recover()) {
            // The regular case
            ++newLowerPartRdfCnt;
        } else {
            if (globalPrimitiveConsts->magic_rdf_cnt_infinite() > newLowerPartRdfCnt) {
                ++newLowerPartRdfCnt;
            } // Otherwise saturates but no need to rotate
        }

        cd->set_lower_part_rdf_cnt(newLowerPartRdfCnt);
    }

    cd->set_walkstopping_rdf_countdown(0 < cd->walkstopping_rdf_countdown() ? cd->walkstopping_rdf_countdown() - 1 : 0);
    cd->set_fallstopping_rdf_countdown(0 < cd->fallstopping_rdf_countdown() ? cd->fallstopping_rdf_countdown() - 1 : 0);
    // [REMINDER] "magic_rdf_cnt_infinite" is a saturation sentinel for "frames_invincible" too (e.g. the
    // Wolverine1 summoner's windup grant, which the wall-impact branch later hands over to CooldownFrames).
    if (globalPrimitiveConsts->magic_rdf_cnt_infinite() > cd->frames_invincible()) {
        cd->set_frames_invincible(0 < cd->frames_invincible() ? cd->frames_invincible() - 1 : 0);
    }
    cd->set_frames_to_omit_soft_pushback(0 < cd->frames_to_omit_soft_pushback() ? cd->frames_to_omit_soft_pushback() - 1 : 0);

    cd->set_parry_prep_rdf_cnt_down(0 < cd->parry_prep_rdf_cnt_down() ? cd->parry_prep_rdf_cnt_down() - 1 : 0);
    cd->set_mp_regen_rdf_countdown(0 < cd->mp_regen_rdf_countdown() ? cd->mp_regen_rdf_countdown() - 1 : 0);
    auto mp = cd->mp();
    if (0 >= cd->mp_regen_rdf_countdown() && 0 < cc->mp_regen_per_interval()) {
        mp += cc->mp_regen_per_interval();
        if (mp >= cc->mp()) {
            mp = cc->mp();
        }
        cd->set_mp_regen_rdf_countdown(cc->mp_regen_interval());
    }
    cd->set_mp(mp);
    cd->set_new_birth_rdf_countdown((0 < cd->new_birth_rdf_countdown() ? cd->new_birth_rdf_countdown() - 1 : 0));
    cd->set_damaged_hint_rdf_countdown((0 < cd->damaged_hint_rdf_countdown() ? cd->damaged_hint_rdf_countdown() - 1 : 0));
    if (0 >= cd->damaged_hint_rdf_countdown()) {
        cd->set_damaged_elemental_attrs(0);
    }
    cd->set_combo_frames_remained((0 < cd->combo_frames_remained() ? cd->combo_frames_remained() - 1 : 0));
    if (0 >= cd->combo_frames_remained()) {
        cd->set_combo_hit_cnt(0);
    }

    cd->set_flying_rdf_countdown((globalPrimitiveConsts->max_flying_rdf_cnt() == cc->flying_quota_rdf_cnt() ? globalPrimitiveConsts->max_flying_rdf_cnt() : (0 < cd->flying_rdf_countdown() ? cd->flying_rdf_countdown() - 1 : 0)));
 
    for (int i = 0; i < cd->bir_count(); ++i) {
        auto cand = cd->mutable_bullet_immune_records(i);
        if (globalPrimitiveConsts->terminating_bullet_id() == cand->bullet_id()) break;
        if (0 >= cand->remaining_lifetime_rdf_count()) {
            continue;
        }
        auto newRemainingLifetimeRdfCount = cand->remaining_lifetime_rdf_count() - 1;
        cand->set_remaining_lifetime_rdf_count(newRemainingLifetimeRdfCount);
    }

    const uint64_t skillTreeState = cd->skill_tree_state();

    if (cd->has_atk1_magazine()) {
        if (const InventorySlotConfig* atk1MagazineConfig = resolveAtk1MagazineConfig(cc, skillTreeState)) {
            elapse1RdfForIvSlot(cd->mutable_atk1_magazine(), atk1MagazineConfig);
        }
    }

    if (cd->has_super_atk_gauge()) {
        if (const InventorySlotConfig* superAtkGaugeConfig = resolveSuperAtkGaugeConfig(cc, skillTreeState)) {
            elapse1RdfForIvSlot(cd->mutable_super_atk_gauge(), superAtkGaugeConfig);
        }
    }

    /*
    [WARNING] An empty "InventorySlot" is "NoneIv" and KEEPS its fixed index for the whole battle, hence "continue" instead of "break" here.

    Moreover "ivs_count" can exceed either config array (see "FillInventoryFromConfig"), hence the per-index fallback below.
    */
    for (int i = 0; i < cd->ivs_count(); ++i) {
        InventorySlot* cand = cd->mutable_inventory_slots(i);
        if (InventorySlotStockType::NoneIv == cand->stock_type()) continue;
        const InventorySlotConfig* ivsConfig = nullptr;
        if (characterOverride && i < characterOverride->init_inventory_slots_size()) {
            ivsConfig = &(characterOverride->init_inventory_slots(i));
        } else if (i < cc->init_inventory_slots_size()) {
            ivsConfig = &(cc->init_inventory_slots(i));
        }
        if (nullptr == ivsConfig) continue;
        elapse1RdfForIvSlot(cand, ivsConfig);
    }

    leftShiftDeadBlImmuneRecords(currRdfId, cd);
    leftShiftDeadBuffs(currRdfId, cd);
    tickTimedElementalDebuffs(cd);
    leftShiftDeadDebuffs(currRdfId, cd);
}

void BaseBattle::elapse1RdfForBl(const int currRdfId, Bullet* bl, const Skill* skill, const BulletConfig* bulletConfig) {
    int newFramesInBlState = bl->frames_in_bl_state() + 1;
    switch (bl->bl_state())
    {
    case BulletState::StartUp:
        if (newFramesInBlState > bulletConfig->startup_frames()) {
            bl->set_bl_state(BulletState::Active);
            if (bulletConfig->spawn_at_vision_target_ground()) {
                // StartUp sits on the raycast-hit ground; the tornado hitbox is centred over it on Active.
                bl->set_y(bl->y() + bulletConfig->hitbox_half_size_y());
            }
            newFramesInBlState = 0;
/*
#ifndef  NDEBUG
            if (BulletType::MechanicalBouncerSpherical == bulletConfig->b_type()) {
                std::ostringstream oss;
                oss << "bulletId=" << bl->id() << ", b_type=" << (int) bulletConfig->b_type() << ", originatedRenderFrameId=" << bl->originated_render_frame_id() << " just became active at currRdfId=" << currRdfId+1 << ", pos=(" << bl->x() << ", " << bl->y() << ", " << bl->z() << "), vel=(" << bl->vel_x() << ", " << bl->vel_y() << ", " << bl->vel_z() << ")";
                Debug::Log(oss.str(), DColor::Orange);
            }
        } else {
            if (BulletType::MechanicalBouncerSpherical == bulletConfig->b_type()) {
                std::ostringstream oss;
                oss << "bulletId=" << bl->id() << ", b_type=" << (int)bulletConfig->b_type() << ", originatedRenderFrameId=" << bl->originated_render_frame_id() << " stays at StartUp at currRdfId=" << currRdfId+1 << ", pos=(" << bl->x() << ", " << bl->y() << ", " << bl->z() << "), vel=(" << bl->vel_x() << ", " << bl->vel_y() << ", " << bl->vel_z() << "), newFramesInBlState=" << newFramesInBlState;
                Debug::Log(oss.str(), DColor::Orange);
            }
#endif // ! NDEBUG
*/
        }
        break;
    case BulletState::Active:
        if (globalPrimitiveConsts->magic_rdf_cnt_infinite() != bulletConfig->active_frames() && newFramesInBlState > bulletConfig->active_frames()) {
            bl->set_bl_state(BulletState::Vanishing);
/*
#ifndef  NDEBUG
            if (BulletType::MechanicalBouncerSpherical == bulletConfig->b_type()) {     
                std::ostringstream oss;
                oss << "bulletId=" << bl->id() << ", originatedRenderFrameId=" << bl->originated_render_frame_id() << " just became vanishing at currRdfId=" << currRdfId+1 << ", pos=(" << bl->x() << ", " << bl->y() << ", " << bl->z() << "), vel=(" << bl->vel_x() << ", " << bl->vel_y() << ", " << bl->vel_z() << ")";
                Debug::Log(oss.str(), DColor::Orange);
            }
#endif // ! NDEBUG
*/
            if (!bulletConfig->vanishing_inherits_frames_in_bl_state()) newFramesInBlState = 0;
            bl->set_vel_x(0);
            bl->set_vel_y(0);
        }
        break;
    default:
        break;
    }
    if (globalPrimitiveConsts->magic_rdf_cnt_infinite() < newFramesInBlState) {
        newFramesInBlState = 0;
    } 
    bl->set_frames_in_bl_state(newFramesInBlState);
}

void BaseBattle::elapse1RdfForTrap(const int currRdfId, Trap* tp) {
    int newFramesInState = tp->frames_in_trap_state() + 1;
    if (globalPrimitiveConsts->magic_rdf_cnt_infinite() < newFramesInState) {
        newFramesInState = 0;
    } 
    tp->set_frames_in_trap_state(newFramesInState);

    tp->set_damaged_hint_rdf_countdown((0 < tp->damaged_hint_rdf_countdown() ? tp->damaged_hint_rdf_countdown() - 1 : 0));
    if (0 >= tp->damaged_hint_rdf_countdown()) {
        tp->set_damaged_elemental_attrs(0);
    }

    for (int i = 0; i < tp->bir_count(); ++i) {
        auto cand = tp->mutable_bullet_immune_records(i);
        if (globalPrimitiveConsts->terminating_bullet_id() == cand->bullet_id()) break;
        if (0 >= cand->remaining_lifetime_rdf_count()) continue;
        cand->set_remaining_lifetime_rdf_count(cand->remaining_lifetime_rdf_count() - 1);
    }
    leftShiftDeadBlImmuneRecords(currRdfId, tp);
}

void BaseBattle::elapse1RdfForTrigger(Trigger* tr) {
    int newFramesToFire = tr->frames_to_fire() - 1; 
    if (newFramesToFire < 0) {
        newFramesToFire = 0;
        if (TriggerState::TrSubCycleCoolingDown == tr->state()) {
            tr->set_state(TriggerState::TrSubCycleCooledDown);
        }
    }
    tr->set_frames_to_fire(newFramesToFire);

    int newFramesToRecover = tr->frames_to_recover() - 1; 
    if (newFramesToRecover < 0) {
        newFramesToRecover = 0;
        if (TriggerState::TrCoolingDown == tr->state()) {
            tr->set_state(TriggerState::TrCooledDown);
        }
    }
    tr->set_frames_to_recover(newFramesToRecover);

    int newFramesInState = tr->frames_in_state() + 1;
    if (globalPrimitiveConsts->magic_rdf_cnt_infinite() < newFramesInState) {
        newFramesInState = 0;
    } 
    tr->set_frames_in_state(newFramesInState);
}

void BaseBattle::elapse1RdfForPickable(Pickable* pk) {
    int newFramesInState = pk->frames_in_pk_state()+1;
    if (globalPrimitiveConsts->magic_rdf_cnt_infinite() < newFramesInState) {
        newFramesInState = 0;
    } 
    pk->set_frames_in_pk_state(newFramesInState);
    int newLifetimeRdfCount = pk->remaining_lifetime_rdf_count() - 1;
    if (0 > newLifetimeRdfCount) {
        newLifetimeRdfCount = 0;
        if (PickableState::PIdle == pk->pk_state()) {
            pk->set_pk_state(PickableState::PDisappearing);
            pk->set_remaining_lifetime_rdf_count(globalPrimitiveConsts->default_pickable_disappearing_anim_frames());
            // The state clock has been counting the whole idle lifetime; the one-shot must start at frame 0.
            pk->set_frames_in_pk_state(0);
        }
    }
    pk->set_remaining_lifetime_rdf_count(newLifetimeRdfCount);
}

void BaseBattle::elapse1RdfForIvSlot(InventorySlot* ivs, const InventorySlotConfig* ivsConfig) {
    int newFramesToRecover = ivs->frames_to_recover();
    int newQuota = ivs->quota();
    int newGaugeCharged = ivs->gauge_charged();
    switch (ivs->stock_type()) {
        case TimedIv:
            newQuota -= 1;
            if (0 > newQuota) {
                newQuota = 0;
            }
        break;
        case TimedMagazineIv:
            if (0 >= newQuota) {
                bool isToRefill = (1 == newFramesToRecover);
                newFramesToRecover -= 1;
                if (0 >= newFramesToRecover) {
                    newFramesToRecover = 0;
                }
                if (isToRefill) {
                    newQuota = ivsConfig->quota();
                } 
            }
        break;
        default:
        break;
    }
    ivs->set_frames_to_recover(newFramesToRecover);
    ivs->set_quota(newQuota);
    ivs->set_gauge_charged(newGaugeCharged);
}

InputFrameDownsync* BaseBattle::getOrPrefabInputFrameDownsync(int inIfdId, uint32_t inSingleJoinIndex, uint64_t inSingleInput, bool fromUdp, bool fromTcp, bool& outExistingInputMutated) {
    if (0 >= inSingleJoinIndex) {
        return nullptr;
    }

    if (inIfdId < ifdBuffer.StFrameId) {
        // Obsolete #1
        return nullptr;
    }

    int inSingleJoinIndexArrIdx = (inSingleJoinIndex - 1);
    uint64_t inSingleJoinMask = CalcJoinIndexMask(inSingleJoinIndex);
    auto existingInputFrame = ifdBuffer.GetByFrameId(inIfdId);
    auto previousInputFrameDownsync = ifdBuffer.GetByFrameId(inIfdId - 1);

    bool alreadyTcpConfirmed = existingInputFrame && (0 < (existingInputFrame->confirmed_list() & inSingleJoinMask));
    if (alreadyTcpConfirmed) {
        // Obsolete #2. Accepted generic forced-confirm consequence: this IFD was frozen by an owner snapshot, so
        // any late one-shot command in it (ReflectingPool open/choice/cancel bits are examples) is intentionally
        // dropped and the wish UI retries a submitted command. A forced-confirmed zero is a no-op and cannot close an
        // already-open window.
        return existingInputFrame;
    }

    // By now "false == alreadyTcpConfirmed" 
    bool alreadyUdpConfirmed = existingInputFrame && (0 < (existingInputFrame->udp_confirmed_list() & inSingleJoinMask));
    if (alreadyUdpConfirmed) {
        if (!fromTcp) {
            // [WARNING] Only Tcp incoming inputs can override UdpConfirmed inputs
            return existingInputFrame;
        }
    }

    if (nullptr != existingInputFrame) {
        auto existingSingleInputAtSameIfd = existingInputFrame->input_list(inSingleJoinIndexArrIdx);
        existingInputFrame->set_input_list(inSingleJoinIndexArrIdx, inSingleInput);
        if (fromUdp) {
            existingInputFrame->set_udp_confirmed_list(existingInputFrame->udp_confirmed_list() | inSingleJoinMask);
        }
        if (fromTcp) {
            existingInputFrame->set_confirmed_list(existingInputFrame->confirmed_list() | inSingleJoinMask);
        }
        if (existingSingleInputAtSameIfd != inSingleInput) {
            outExistingInputMutated = true;
        }

        return existingInputFrame;
    }

    JPH_ASSERT(ifdBuffer.EdFrameId <= inIfdId); // Hence any "k" suffices "playerInputFrontIds[k] < ifdBuffer.EdFrameId <= inIfdId"

    memset(prefabbedInputList.data(), 0, playersCnt * sizeof(uint64_t));
    for (int k = 0; k < playersCnt; ++k) {
        if (0 < (inactiveJoinMask & CalcJoinIndexMask(k + 1))) {
            prefabbedInputList[k] = 0;
        } else {
            prefabbedInputList[k] = playerInputFronts[k];
        }
    }

    prefabbedInputList[inSingleJoinIndexArrIdx] = inSingleInput;

    uint64_t initConfirmedList = 0;
    if (fromUdp || fromTcp) {
        initConfirmedList = inSingleJoinMask;
    }

    while (ifdBuffer.EdFrameId <= inIfdId) {
        // Fill the gap
        InputFrameDownsync* ifdHolder = ifdBuffer.DryPut();
        JPH_ASSERT(nullptr != ifdHolder);
        ifdHolder->set_confirmed_list(0u); // To avoid RingBuffer reuse contamination.
        ifdHolder->set_udp_confirmed_list(0u);
        ifdHolder->set_input_count(playersCnt);
        for (int k = 0; k < playersCnt; k++) {
            uint64_t prefabbedInput = prefabbedInputList[k];
            if (k < ifdHolder->input_list_size()) {
                ifdHolder->set_input_list(k, prefabbedInput);
            } else {
                ifdHolder->add_input_list(prefabbedInput);
            }
        }
    }

    InputFrameDownsync* ret = ifdBuffer.GetByFrameId(inIfdId);
    if (fromTcp) {
        ret->set_confirmed_list(initConfirmedList);
    }
    if (fromUdp) {
        ret->set_udp_confirmed_list(initConfirmedList);
    }

    return ret;
}

void BaseBattle::calcStartupCarryBulletPose(const CharacterDownsync& chd, const Skill* skill, const BulletConfig* bulletConfig, Vec3& outPos, Quat& outRot, const bool active, const int activeFrames, const float dt) {
    Quat chdQ;
    Vec3 chdFacing;
    BaseBattleCollisionFilter::calcChdFacing(chd, chdQ, chdFacing);
    Quat offenderEffQ = 0 < chdFacing.GetX() ? cIdentityQ : cTurnbackAroundYAxis;
    if (OnWallAtk1 == skill->bound_ch_state()) {
        offenderEffQ = cTurnbackAroundYAxis*offenderEffQ;
    }
    Quat offenderEffAimingQ = Quat(chd.aiming_q_x(), chd.aiming_q_y(), chd.aiming_q_z(), chd.aiming_q_w())*offenderEffQ;
    if (BulletType::Melee == bulletConfig->b_type() && bulletConfig->has_missile_angular_speed()) {
        /*
        An attached Melee hitbox with "missile_angular_speed" sweeps around the explicitly configured
        "spin_pivot_offset_x/y" point. Its rectangle extends forward from that pivot along local +X.
        "init_q" is the initial local rotation quaternion and the angular speed is in radians/second;
        the active-frame count resets on StartUp -> Active, so the pose is a pure function of replicated state.
        */
        const Quat initRot = bulletConfig->has_init_q()
            ? Quat(bulletConfig->init_q().x(), bulletConfig->init_q().y(), bulletConfig->init_q().z(), bulletConfig->init_q().w())
            : Quat::sIdentity();
        const float sweepRadian = active ? (bulletConfig->missile_angular_speed() * dt * activeFrames) : 0.0f;
        // Build the same local sweep for both facings, then mirror it through the offender's
        // turnback quaternion when facing left. Conjugating initRot and negating the sweep as well
        // would reverse the left-facing path: it would start on the wrong side and rotate the wrong way.
        const Quat localRot = initRot * Quat::sRotation(cZAxis, sweepRadian);
        const float halfW = bulletConfig->hitbox_half_size_x();
        const Vec3 pivot = Vec3(chd.x(), chd.y(), chd.z())
            + offenderEffAimingQ * Vec3(bulletConfig->spin_pivot_offset_x(), bulletConfig->spin_pivot_offset_y(), 0.0f);
        outRot = offenderEffAimingQ * localRot;
        outPos = pivot + outRot * Vec3(halfW, 0.0f, 0.0f);
        return;
    }
    Vec3 blInitOffset(bulletConfig->hitbox_offset_x(), bulletConfig->hitbox_offset_y(), 0);
    Vec3 blEffOffset = offenderEffAimingQ*blInitOffset;
    outPos.SetX(chd.x() + blEffOffset.GetX());
    outPos.SetY(chd.y() + blEffOffset.GetY());
    if (bulletConfig->has_init_q()) {
        auto& initQ = bulletConfig->init_q();
        outRot = Quat(initQ.x(), initQ.y(), initQ.z(), initQ.w()) * offenderEffAimingQ;
    } else {
        outRot = offenderEffAimingQ;
    }
}

void BaseBattle::batchPutIntoPhySysFromCache(const int currRdfId, const RenderFrame* currRdf, RenderFrame* nextRdf, const float dt) {
    /** [WARNING] 
    Intentionally left "bi->SetLinearVelocity(...)" to the multi-threaded "xxx-pre-physics-update" jobs, because changes to "LinearVelocity" and "AngularVelocity" DON'T induce any "BroadPhaseQuadTree AABB change". 

    Instead "biNoLock->SetPositionAndRotation(...)" is called here within this single-threaded "batchPutIntoPhySysFromCache", because they will induce "BroadPhaseQuadTree AABB change"s. My expectation is to reduce "multi-threaded randomness of BroadPhaseQuadTree AABB change" as much as possible. 
    */
    bodyIDsToActivate.clear();
    for (auto& oneSlotSeenPlayerUds : transientSeenPlayerUdsPerPkSlot) oneSlotSeenPlayerUds.clear(); // keeps the tables, see the member comment
    for (int i = 0; i < playersCnt; i++) {
        const PlayerCharacterDownsync& currPlayer = currRdf->players(i);
        const CharacterDownsync& currChd = currPlayer.chd();

        PlayerCharacterDownsync* nextPlayer = nextRdf->mutable_players(i);

        const CharacterConfig* cc = getCc(currChd.species_id());
        auto ud = calcUserData(currPlayer);
        CH_COLLIDER_T* chCollider = getOrCreateCachedPlayerCollider_NotThreadSafe(ud, currPlayer, cc, nextPlayer);
        transientUdToCollisionUdHolder[ud] = collisionUdHolderStockCache.Take_ThreadSafe();
        transientUdToInputInducedMotion[ud] = inputInducedMotionStockCache.Take_ThreadSafe();
        transientOffenderUdToSuperAtkGaugeInc[ud] = 0;
        transientOffenderUdToBeatsCntInc[ud] = 0;

        auto bodyID = chCollider->GetBodyID();
        bodyIDsToActivate.push_back(bodyID);
        // [REMINDER] "CharacterVirtual" maintains its own "mLinearVelocity" (https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Character/CharacterVirtual.h#L709) -- and experimentally setting velocity of its "mInnerBodyID" doesn't work (if "mInnerBodyID" was even set).
    }

    for (int i = 0; i < currRdf->npc_count(); i++) {
        const NpcCharacterDownsync& currNpc = currRdf->npcs(i);
        if (globalPrimitiveConsts->terminating_character_id() == currNpc.id()) break;
        NpcCharacterDownsync* nextNpc = nextRdf->mutable_npcs(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadNpcs", hence the indices of "currRdf->npcs" and "nextRdf->npcs" are FULLY ALIGNED.
        const CharacterDownsync& currChd = currNpc.chd();
        const CharacterConfig* cc = getCc(currChd.species_id());
        auto ud = calcUserData(currNpc);
        CH_COLLIDER_T* chCollider = getOrCreateCachedNpcCollider_NotThreadSafe(ud, currNpc, cc, nextNpc);
        auto& visionBulletResult = transientUdToNpcVisionBulletResult[ud];
        visionBulletResult.oppoBulletUd = 0;
        visionBulletResult.oppoAnyBulletUd = 0;
        visionBulletResult.counterRevengeOppoUd = 0;
        transientUdToCollisionUdHolder[ud] = collisionUdHolderStockCache.Take_ThreadSafe();
        transientUdToInputInducedMotion[ud] = inputInducedMotionStockCache.Take_ThreadSafe();
        transientOffenderUdToSuperAtkGaugeInc[ud] = 0;

        auto bodyID = chCollider->GetBodyID();
        bodyIDsToActivate.push_back(bodyID);
    }

    /*
    [WARNING]

    The callstack "getOrCreateCachedCharacterCollider_NotThreadSafe -> createDefaultCharacterCollider" implicitly adds the "JPH::Character.mBodyID" into "BroadPhase", therefore "bodyIDsToAdd" starts here.
    */ 
    bodyIDsToAdd.clear();
    for (int i = 0; i < currRdf->dynamic_trap_count(); i++) {
        const Trap& currTp = currRdf->dynamic_traps(i);
        if (globalPrimitiveConsts->terminating_trap_id() == currTp.id()) break;
        Trap* nextTp = nextRdf->mutable_dynamic_traps(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadDynamicTraps", hence the indices of "currRdf->bullets" and "nextRdf->bullets" are FULLY ALIGNED.
        auto ud = calcUserData(currTp);
        const TrapConfig* tpConfig = nullptr;
        const TrapConfigFromTiled* tpConfigFromTile = nullptr;
        const uint32_t tpt = currTp.tpt();
        FindTrapConfig(tpt, currTp.id(), trapConfigFromTileDict, tpConfig, tpConfigFromTile, globalConfigConsts->trap_configs());
        JPH_ASSERT(nullptr != tpConfig);
        transientUdToCurrTrap[ud] = &currTp;
        transientUdToNextTrap[ud] = nextTp;

        const TrapState currTpState = currTp.trap_state();
        if (isTrapCollidable(&currTp, tpt, currTpState)) {
            float immediateBoxHalfSizeX = (nullptr == tpConfigFromTile ? tpConfig->default_box_half_size_x() : tpConfigFromTile->box_half_size_x());
            float immediateBoxHalfSizeY = (nullptr == tpConfigFromTile ? tpConfig->default_box_half_size_y() : tpConfigFromTile->box_half_size_y()); 

            Vec3 newTrapPos(currTp.x(), currTp.y(), currTp.z());
            Quat newTrapRot(currTp.q_x(), currTp.q_y(), currTp.q_z(), currTp.q_w());
            
            Vec3 collidingSectionOverridePos(0, 0, 0);
            Quat collidingSectionOverrideRot(0, 0, 0, 1);

            const bool rigidPrecession = nullptr != tpConfigFromTile
                && globalPrimitiveConsts->tpts().rigid_toy() == tpt
                && tpConfigFromTile->has_precession_center_z()
                && (0 != tpConfigFromTile->init_precession_ang_vel_x() || 0 != tpConfigFromTile->init_precession_ang_vel_y() || 0 != tpConfigFromTile->init_precession_ang_vel_z());
            if (nullptr != tpConfigFromTile && tpConfigFromTile->has_colliding_section_override() && !rigidPrecession) {
                const SerializableConvexPolygon& collidingSection = tpConfigFromTile->colliding_section_override(); 
                if (collidingSection.is_box()) {
                    if (!transientUdToColliderShapeOverrides.count(ud)) {
                        Vec3 slopeEdgeNorm(0, 0, 0);
                        Vec3 anchorPos;
                        Quat anchorQ;
                        Shape::ShapeResult shapeResult;
                        const Shape* bodyShape = calcBodyShapeFromSerializedInput(&collidingSection, anchorPos, anchorQ, slopeEdgeNorm, shapeResult);
                        if (shapeResult.IsValid()) {
                            transientUdToColliderShapeOverrides[ud] = new RotatedTranslatedShape(anchorPos, anchorQ, bodyShape);
                        } else {
                            JPH_ASSERT(false, "calcBodyShapeFromSerializedInput failed for a trap's colliding_section_override");
                        }
                    }
                    auto itShapeOverride2 = transientUdToColliderShapeOverrides.find(ud);
                    if (itShapeOverride2 != transientUdToColliderShapeOverrides.end()) {
                        const Shape* shape = itShapeOverride2->second;
                        const RotatedTranslatedShape* castedShape = static_cast<const RotatedTranslatedShape*>(shape);
                        const BoxShape* innerShape = static_cast<const BoxShape*>(castedShape->GetInnerShape());
                        const Vec3 existingHalfExtent = innerShape->GetHalfExtent();
                        immediateBoxHalfSizeX = existingHalfExtent.GetX();               
                        immediateBoxHalfSizeY = existingHalfExtent.GetY();
/*
#ifndef NDEBUG
                        std::ostringstream oss;
                        oss << "@currRdfId=" << currRdfId << ", trap ud=" << ud << " before phySys collision, adding newTrapPos=(" << newTrapPos.GetX() << "," << newTrapPos.GetY() << ") by (" << castedShape->GetPosition().GetX() << "," << castedShape->GetPosition().GetY() << "), updated immediateBoxHalfSize=(" << immediateBoxHalfSizeX << "," << immediateBoxHalfSizeY << ")" << std::endl;
                        Debug::Log(oss.str(), DColor::Orange);
#endif
*/
                        collidingSectionOverridePos = castedShape->GetPosition();
                        collidingSectionOverrideRot = castedShape->GetRotation(); 
                    }
                }
            }

            newTrapPos += collidingSectionOverridePos;
            newTrapRot = newTrapRot*collidingSectionOverrideRot;

            TP_COLLIDER_T* tpCollider = getOrCreateCachedTrapCollider_NotThreadSafe(ud, tpConfig, tpConfigFromTile, immediateBoxHalfSizeX, immediateBoxHalfSizeY, false, newTrapPos, newTrapRot);
            auto trapBodyID = tpCollider->GetID();
            if (nullptr != tpConfigFromTile) {
                if (tpConfigFromTile->has_barrier_attr()) {
                    const BarrierColliderAttr& barrierAttr = tpConfigFromTile->barrier_attr();
                    if (barrierAttr.provides_slip_jump()) {
                        transientSlipJumpableUds.insert(ud);
                    }
                    if (barrierAttr.prohibits_wall_grabbing()) {
                        transientWallGrabProhibitingUds.insert(ud);
                    }
                }
            }

            if (!tpCollider->IsInBroadPhase()) {
                bodyIDsToAdd.push_back(trapBodyID);
            }
            bodyIDsToActivate.push_back(trapBodyID);

            if (!tpConfig->use_kinematic() && !waivingConstraintHelperTpts.count(tpt) && nullptr != tpConfigFromTile) {
                /* [REMINDER]

                To suffice "TwoBodyConstraint.IsActive()", one of the bodies MUST BE DYNAMIC;

                Moreover, in a "TwoBodyConstraint", "Body1" should be the "reference one" and "Body2" should be the "moving one".

                The "constraintHelperBody" is added into "activeTpColliders", hence it will be deactivated by "BaseBattle::batchRemoveFromPhySysAndCache" and deallocated by "BaseBattle::Clear" too.
                */
                Vec3 newHelperPos(tpConfigFromTile->init_x(), tpConfigFromTile->init_y(), tpConfigFromTile->init_z());
                Quat newHelperRot(tpConfigFromTile->init_q_x(), tpConfigFromTile->init_q_y(), tpConfigFromTile->init_q_z(), tpConfigFromTile->init_q_w());

                const bool hasPrecessionVel = (0 != tpConfigFromTile->init_precession_ang_vel_x()
                    || 0 != tpConfigFromTile->init_precession_ang_vel_y()
                    || 0 != tpConfigFromTile->init_precession_ang_vel_z());
                const bool hasPrecession = (tpConfigFromTile->has_precession_center_z()
                    && hasPrecessionVel
                    && globalPrimitiveConsts->tpts().rigid_toy() == tpt);
                if (hasPrecession) {
                    // The helper is the orbit center; the dynamic trap body stays at the cabin position.
                    newHelperPos = Vec3(tpConfigFromTile->precession_center_x(), tpConfigFromTile->precession_center_y(), tpConfigFromTile->precession_center_z());
                } else {
                    newHelperPos += collidingSectionOverridePos;
                }
                newHelperRot = newHelperRot*collidingSectionOverrideRot;

                TP_COLLIDER_T* constraintHelperBody = getOrCreateCachedTrapCollider_NotThreadSafe(ud, tpConfig, tpConfigFromTile, immediateBoxHalfSizeX, immediateBoxHalfSizeY, true, newHelperPos, newHelperRot);
                auto constraintHelperBodyID = constraintHelperBody->GetID();
                if (!constraintHelperBody->IsInBroadPhase()) {
                    bodyIDsToAdd.push_back(constraintHelperBodyID);
                }
                bodyIDsToActivate.push_back(constraintHelperBodyID);
            }

            if (globalPrimitiveConsts->tpts().spring() == tpt) {
                transientSpringUds.insert(ud);
            } else if (nullptr != tpConfigFromTile && tpConfigFromTile->destructible()) {
                transientUdToCollisionUdHolder[ud] = collisionUdHolderStockCache.Take_ThreadSafe();
            }
        }
    }

    for (int i = 0; i < currRdf->bullet_count(); i++) {
        const Bullet& currBl = currRdf->bullets(i);
        if (globalPrimitiveConsts->terminating_bullet_id() == currBl.id()) break;
        Bullet* nextBl = nextRdf->mutable_bullets(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadBullets", hence the indices of "currRdf->bullets" and "nextRdf->bullets" are FULLY ALIGNED.
        auto ud = calcUserData(currBl);
        transientUdToCurrBl[ud] = &currBl;
        transientUdToNextBl[ud] = nextBl;
        uint64_t offenderUd = currBl.offender_ud();
        uint64_t offenderUdt = getUDT(currBl.offender_ud()); 
        const Skill* skill = nullptr;
        const BulletConfig* bulletConfig = nullptr;
        FindBulletConfig(currBl.skill_id(), currBl.active_skill_hit(), skill, bulletConfig, globalConfigConsts->skill_configs());
        if (UDT_TRAP == offenderUdt && nullptr != bulletConfig && BulletType::TerrainMelee == bulletConfig->b_type()) {
            const uint64_t bulletKey = (static_cast<uint64_t>(currBl.terrain_spike_section_index()) << 32) | (offenderUd & UD_PAYLOAD_STRIPPER);
            transientTrapTerrainSpikeBulletKeys.insert(bulletKey);
        }
        if (nullptr != bulletConfig && BulletType::Summon == bulletConfig->b_type()) {
            // [REMINDER] Summon bullets don't register any Jolt Physics collider in any state. 
            continue;
        }
        if (BulletState::Active == currBl.bl_state()) {
            if (isAirLinearDampingApplicable(bulletConfig)) {
                float newVelX = nextBl->vel_x();
                float newVelY = nextBl->vel_y();
                if (!IsLengthNearZero(newVelX * dt) || !IsLengthNearZero(newVelY * dt)) {
                    DampLinearly(newVelX, newVelY, bulletConfig->air_linear_damping(), dt);
                }
                if (IsLengthNearZero(newVelX * dt) && IsLengthNearZero(newVelY * dt)) {
                    newVelX = 0;
                    newVelY = 0;
                    nextBl->set_bl_state(BulletState::Vanishing);
                    if (!bulletConfig->vanishing_inherits_frames_in_bl_state()) nextBl->set_frames_in_bl_state(0);
                }
                nextBl->set_vel_x(newVelX);
                nextBl->set_vel_y(newVelY);
            }
            Vec3 newPos(currBl.x(), currBl.y(), currBl.z());
            Quat newRot(currBl.q_x(), currBl.q_y(), currBl.q_z(), currBl.q_w());
            float effHitboxHalfSizeX = bulletConfig->hitbox_half_size_x() + bulletConfig->hitbox_size_inc_x() * static_cast<float>(currBl.frames_in_bl_state());
            float effHitboxHalfSizeY = bulletConfig->hitbox_half_size_y() + bulletConfig->hitbox_size_inc_y() * static_cast<float>(currBl.frames_in_bl_state());
            // A zero-extent Jolt box is degenerate; a hitbox that is authored to grow from zero still needs a
            // valid query shape on its first Active frames.
            if (effHitboxHalfSizeX < 1e-4f) effHitboxHalfSizeX = 1e-4f;
            if (effHitboxHalfSizeY < 1e-4f) effHitboxHalfSizeY = 1e-4f;
            const bool firstFrameInActiveAndStartupCarriesHitboxOffset = (0 == currBl.frames_in_bl_state() && true == bulletConfig->startup_carries_hitbox_offset());
            if (Melee == bulletConfig->b_type() || firstFrameInActiveAndStartupCarriesHitboxOffset) {
                const CharacterDownsync* offenderChd = (UDT_PLAYER == offenderUdt || UDT_NPC == offenderUdt) ? immutableCurrChdPtrFromUd(offenderUdt, offenderUd) : nullptr;
                if (nullptr == offenderChd) {
                    nextBl->set_bl_state(BulletState::Vanishing);
                    nextBl->set_frames_in_bl_state(bulletConfig->vanishing_anim_rdf_cnt());
                    continue;
                }
                const CharacterDownsync& currChd = *offenderChd;
                const bool spinActive = (BulletState::Active == nextBl->bl_state());
                const bool spinEnding = (BulletState::Vanishing == nextBl->bl_state());
                const int spinFrames = spinActive ? nextBl->frames_in_bl_state() : (spinEnding ? bulletConfig->active_frames() : 0);
                calcStartupCarryBulletPose(currChd, skill, bulletConfig, newPos, newRot, spinActive || spinEnding, spinFrames, dt);
            } else if (TerrainMelee == bulletConfig->b_type()) {
                // [TODO] Support other shapes (e.g. ConvexHullShape)
                if (UDT_TRAP == offenderUdt && transientUdToCurrTrap.count(offenderUd)) {
                    auto itTrapTerrainSpikeShapes = transientUdToTrapTerrainSpikeShapes.find(offenderUd);
                    JPH_ASSERT(itTrapTerrainSpikeShapes != transientUdToTrapTerrainSpikeShapes.end() && !itTrapTerrainSpikeShapes->second.empty());
                    const auto& trapTerrainSpikeShapes = itTrapTerrainSpikeShapes->second;
                    const uint32_t sectionIndex = currBl.terrain_spike_section_index();
                    const Shape* shape = trapTerrainSpikeShapes[sectionIndex < trapTerrainSpikeShapes.size() ? sectionIndex : 0];
                    const RotatedTranslatedShape* castedShape = static_cast<const RotatedTranslatedShape*>(shape);
                    const BoxShape* innerShape = static_cast<const BoxShape*>(castedShape->GetInnerShape());
                    const Vec3 existingHalfExtent = innerShape->GetHalfExtent();
                    const Trap* currTp = transientUdToCurrTrap.at(offenderUd);
                    if (globalPrimitiveConsts->tpts().rigid_toy() == currTp->tpt()) {
                        Quat currTpQ = Quat(currTp->q_x(), currTp->q_y(), currTp->q_z(), currTp->q_w());
                        newPos = Vec3(currTp->x(), currTp->y(), currTp->z()) + currTpQ*castedShape->GetPosition();
                        newRot = currTpQ * castedShape->GetRotation();
                    } else {
                        newPos = Vec3(currTp->x(), currTp->y(), currTp->z()) + castedShape->GetPosition();
                        newRot = castedShape->GetRotation();
                    }
                    effHitboxHalfSizeX = existingHalfExtent.GetX();
                    effHitboxHalfSizeY = existingHalfExtent.GetY();
                } else if (UDT_OBSTACLE == offenderUdt && staticColliderUdToBodyID.count(offenderUd)) {
                    const Shape* shape = transientUdToTerrainSpikeShape.at(offenderUd);
                    const BoxShape* castedShape = static_cast<const BoxShape*>(shape);
                    const Vec3 existingHalfExtent = castedShape->GetHalfExtent();
                    effHitboxHalfSizeX = existingHalfExtent.GetX(); 
                    effHitboxHalfSizeY = existingHalfExtent.GetY();
                }
            }
            auto blCollider = getOrCreateCachedBulletCollider_NotThreadSafe(ud, bulletConfig->b_type(), bulletConfig, effHitboxHalfSizeX, effHitboxHalfSizeY, newPos, newRot);
            transientUdToCollisionUdHolder[ud] = collisionUdHolderStockCache.Take_ThreadSafe();
            auto bodyID = blCollider->GetID();
            if (!blCollider->IsInBroadPhase()) {
                bodyIDsToAdd.push_back(bodyID);
            }
            bodyIDsToActivate.push_back(bodyID);
        }
    }

    auto& triggerConfigs = globalConfigConsts->trigger_configs();
    for (int i = 0; i < currRdf->trigger_count(); i++) {
        const Trigger& currTr = currRdf->triggers(i);
        if (globalPrimitiveConsts->terminating_trigger_id() == currTr.id()) break;
        Trigger* nextTr = nextRdf->mutable_triggers(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadTriggers", hence the indices of "currRdf->triggers" and "nextRdf->triggers" are FULLY ALIGNED.
        JPH_ASSERT(nullptr != nextTr);

        auto ud = calcUserData(currTr);
        transientUdToCurrTrigger[ud] = &currTr;
        transientUdToNextTrigger[ud] = nextTr;

        if (!triggerConfigFromTileDict.count(currTr.id())) continue;
        if (TriggerState::TrReady != currTr.state()) continue; 

        auto& triggerConfig = triggerConfigs.at(currTr.trt());
        if (!triggerConfig.collidable()) continue;
        
        auto* triggerConfigFromTile = triggerConfigFromTileDict.at(currTr.id()); 
        float immediateBoxHalfSizeX = triggerConfigFromTile->box_half_size_x();
        float immediateBoxHalfSizeY = triggerConfigFromTile->box_half_size_y(); 

        Vec3 collidingSectionOverridePos(0, 0, 0);
        Quat collidingSectionOverrideRot(0, 0, 0, 1);

        if (nullptr != triggerConfigFromTile && triggerConfigFromTile->has_colliding_section_override()) {
            const SerializableConvexPolygon& collidingSection = triggerConfigFromTile->colliding_section_override(); 
            if (collidingSection.is_box()) {
                if (!transientUdToColliderShapeOverrides.count(ud)) {
                    Vec3 slopeEdgeNorm(0, 0, 0);
                    Vec3 anchorPos;
                    Quat anchorQ;
                    Shape::ShapeResult shapeResult;
                    const Shape* bodyShape = calcBodyShapeFromSerializedInput(&collidingSection, anchorPos, anchorQ, slopeEdgeNorm, shapeResult);
                    if (shapeResult.IsValid()) {
                        transientUdToColliderShapeOverrides[ud] = new RotatedTranslatedShape(anchorPos, anchorQ, bodyShape);
                    } else {
                        JPH_ASSERT(false, "calcBodyShapeFromSerializedInput failed for a trigger's colliding_section_override");
                    }
                }
                auto itShapeOverride3 = transientUdToColliderShapeOverrides.find(ud);
                if (itShapeOverride3 != transientUdToColliderShapeOverrides.end()) {
                    const Shape* shape = itShapeOverride3->second;
                    const RotatedTranslatedShape* castedShape = static_cast<const RotatedTranslatedShape*>(shape);
                    const BoxShape* innerShape = static_cast<const BoxShape*>(castedShape->GetInnerShape());
                    const Vec3 existingHalfExtent = innerShape->GetHalfExtent();
                    immediateBoxHalfSizeX = existingHalfExtent.GetX();               
                    immediateBoxHalfSizeY = existingHalfExtent.GetY();
                    collidingSectionOverridePos = castedShape->GetPosition();
                    collidingSectionOverrideRot = castedShape->GetRotation(); 
                }
            }
        }

        Vec3 newPos(currTr.x(), currTr.y(), currTr.z());
        Quat newRot(triggerConfigFromTile->init_q_x(), triggerConfigFromTile->init_q_y(), triggerConfigFromTile->init_q_z(), triggerConfigFromTile->init_q_w());

        newPos += collidingSectionOverridePos;
        newRot = newRot*collidingSectionOverrideRot;

        auto trCollider = getOrCreateCachedTriggerCollider_NotThreadSafe(ud, currTr.trt(), immediateBoxHalfSizeX, immediateBoxHalfSizeY, newPos, newRot);
        transientUdToCollisionUdHolder[ud] = collisionUdHolderStockCache.Take_ThreadSafe();
        auto bodyID = trCollider->GetID();
        if (!trCollider->IsInBroadPhase()) {
            bodyIDsToAdd.push_back(bodyID);
        }
/*
#ifndef NDEBUG
        if (0 == (currRdf->id() & ((1 << 4) - 1))) {
            std::ostringstream oss;
            oss << "Collidable trigger with id=" << currTr.id() << ", trt=" << currTr.trt() << " added bodyId=" << bodyID.GetIndexAndSequenceNumber() << ", pos=(" << newPos.GetX() << ", " << newPos.GetY() << ")"; 
            Debug::Log(oss.str(), DColor::Orange);
        }
#endif
*/
        bodyIDsToActivate.push_back(bodyID);
    }

    for (int i = 0; i < currRdf->pickable_count(); i++) {
        const Pickable& currPk = currRdf->pickables(i);
        if (globalPrimitiveConsts->terminating_pickable_id() == currPk.id()) break;
        if (PickableState::PIdle != currPk.pk_state()) {
            continue;
        }
        if (0 >= currPk.remaining_recur_quota()) {
            continue;
        }
        Pickable* nextPk = nextRdf->mutable_pickables(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadPickables", hence the indices of "currRdf->pickables" and "nextRdf->pickables" are FULLY ALIGNED.
        JPH_ASSERT(nullptr != nextPk);

        auto ud = calcUserData(currPk);
        transientUdToCurrPickable[ud] = &currPk;
        transientUdToNextPickable[ud] = nextPk;
        
        Vec3 newPos(currPk.x(), currPk.y(), currPk.z());
        Quat newRot(0, 0, 0, 1); // No need to vary

        float pkHalfSizeX = globalPrimitiveConsts->default_pickable_hurtbox_half_size_x();
        float pkHalfSizeY = globalPrimitiveConsts->default_pickable_hurtbox_half_size_y();
        auto pkConfigIt = globalConfigConsts->pickable_configs().find(currPk.pickup_type());
        if (pkConfigIt != globalConfigConsts->pickable_configs().end()) {
            if (pkConfigIt->second.has_hurtbox_half_size_x()) {
                pkHalfSizeX = pkConfigIt->second.hurtbox_half_size_x();
            }
            if (pkConfigIt->second.has_hurtbox_half_size_y()) {
                pkHalfSizeY = pkConfigIt->second.hurtbox_half_size_y();
            }
        }
        auto pkCollider = getOrCreateCachedPickableCollider_NotThreadSafe(ud, currPk.pickup_type(), pkHalfSizeX, pkHalfSizeY, newPos, newRot);
        transientUdToCollisionUdHolder[ud] = collisionUdHolderStockCache.Take_ThreadSafe();
        auto bodyID = pkCollider->GetID();
        if (!pkCollider->IsInBroadPhase()) {
            bodyIDsToAdd.push_back(bodyID);
        }

        bodyIDsToActivate.push_back(bodyID);
    }

    if (!bodyIDsToAdd.empty()) {
        auto layerState = biNoLock->AddBodiesPrepare(bodyIDsToAdd.data(), bodyIDsToAdd.size());
        biNoLock->AddBodiesFinalize(bodyIDsToAdd.data(), bodyIDsToAdd.size(), layerState, EActivation::DontActivate);
    }

    if (!bodyIDsToActivate.empty()) {
        biNoLock->ActivateBodies(bodyIDsToActivate.data(), bodyIDsToActivate.size());
    }
}

void BaseBattle::batchNonContactConstraintsSetupFromCache(const int currRdfId, const RenderFrame* currRdf, RenderFrame* nextRdf) {
    JobSystem::Barrier* nonContactConstraintSetupMTBarrier = jobSys->CreateBarrier();
    for (int i = 0; i < currRdf->dynamic_trap_count(); i++) {
        const Trap& currTp = currRdf->dynamic_traps(i);
        if (globalPrimitiveConsts->terminating_trap_id() == currTp.id()) break;
        Trap* nextTp = nextRdf->mutable_dynamic_traps(i); // [WARNING] By reaching here, we haven't executed "leftShiftDeadDynamicTraps", hence the indices of "currRdf->bullets" and "nextRdf->bullets" are FULLY ALIGNED.
        auto ud = calcUserData(currTp);
        const TrapConfig* tpConfig = nullptr;
        const TrapConfigFromTiled* tpConfigFromTile = nullptr;
        const uint32_t tpt = currTp.tpt();
        FindTrapConfig(tpt, currTp.id(), trapConfigFromTileDict, tpConfig, tpConfigFromTile, globalConfigConsts->trap_configs());
        JPH_ASSERT(nullptr != tpConfig);

        uint32_t subscribesToTriggerId = tpConfigFromTile->subscribes_to_trigger_id();
        bool isTriggerBased = (nullptr != tpConfigFromTile && globalPrimitiveConsts->terminating_trigger_id() != subscribesToTriggerId);
       
        uint64_t subscribingToTriggerUd = 0;
        const Trigger* currSubscribingToTrigger = nullptr;
        const Trigger* nextSubscribingToTrigger = nullptr; 
        bool subscribingToTriggerMainCycleTicked = false;
        bool subscribingToTriggerSubCycleTicked = false;
        if (isTriggerBased) {
            subscribingToTriggerUd = calcTriggerUserData(subscribesToTriggerId);
            currSubscribingToTrigger = transientUdToCurrTrigger.at(subscribingToTriggerUd);
            nextSubscribingToTrigger = transientUdToNextTrigger.at(subscribingToTriggerUd);
        auto& subscribingToTriggerConfig = globalConfigConsts->trigger_configs().at(currSubscribingToTrigger->trt());
            subscribingToTriggerMainCycleTicked = (nextSubscribingToTrigger->quota() < currSubscribingToTrigger->quota());  
            subscribingToTriggerSubCycleTicked = !subscribingToTriggerConfig.mixed_cycle() && (nextSubscribingToTrigger->quota() == currSubscribingToTrigger->quota() && nextSubscribingToTrigger->sub_cycle_index() > currSubscribingToTrigger->sub_cycle_index());
        }

        const bool idleYetTriggered = (TrapState::TpIdle == currTp.trap_state() && isTriggerBased && subscribingToTriggerMainCycleTicked);
        if (globalPrimitiveConsts->tpts().boss_door() == tpt) {
            bool shouldFlip = (subscribingToTriggerMainCycleTicked);
            if (shouldFlip) {
#ifndef NDEBUG
                std::ostringstream oss;
#endif
                switch (currTp.trap_state()) {
                case TpIdle:
                case TpActivated:
                    nextTp->set_trap_state(TrapState::TpDeactivated);
                    nextTp->set_frames_in_trap_state(0);
#ifndef NDEBUG
                    oss << "@currRdfId=" << currRdfId << ", BossDoor ud=" << ud << " flipped Idle->Deactivated by trigger id=" << tpConfigFromTile->subscribes_to_trigger_id() << std::endl;
                    Debug::Log(oss.str(), DColor::Orange);
#endif
                    break;
                case TpDeactivated:
                    nextTp->set_trap_state(TrapState::TpActivated);
                    nextTp->set_frames_in_trap_state(0);
#ifndef NDEBUG
                    oss << "@currRdfId=" << currRdfId << ", BossDoor ud=" << ud << " flipped Deactivated->Idle by trigger id=" << tpConfigFromTile->subscribes_to_trigger_id() << std::endl;
                    Debug::Log(oss.str(), DColor::Orange);
#endif
                    break;
                }
            }
        } else {
            Vec3 newTpLinearVel = Vec3(nextTp->vel_x(), nextTp->vel_y(), nextTp->vel_z());
            Vec3 newTpAngVel = Vec3(nextTp->ang_vel_x(), nextTp->ang_vel_y(), nextTp->ang_vel_z());
            auto itTpCollider = transientUdToTpCollider.find(ud);
            TP_COLLIDER_T* tpMainCollider = (itTpCollider != transientUdToTpCollider.end()) ? itTpCollider->second : nullptr;

            if (globalPrimitiveConsts->tpts().rigid_toy() == tpt) {
                JPH_ASSERT(nullptr != tpConfigFromTile);
                JPH_ASSERT(nullptr != tpMainCollider);
                Body* constraintHelperBody = transientUdToConstraintHelperBody.at(ud);

                const Vec3 initLinearVel(tpConfigFromTile->init_linear_vel_x(), tpConfigFromTile->init_linear_vel_y(), tpConfigFromTile->init_linear_vel_z());
                const Vec3 initSpinVel(tpConfigFromTile->init_spin_ang_vel_x(), tpConfigFromTile->init_spin_ang_vel_y(), tpConfigFromTile->init_spin_ang_vel_z());
                const Vec3 initPrecessionVel(tpConfigFromTile->init_precession_ang_vel_x(), tpConfigFromTile->init_precession_ang_vel_y(), tpConfigFromTile->init_precession_ang_vel_z());
                const bool hasPrecession = tpConfigFromTile->has_precession_center_z() && 0 != initPrecessionVel.Length();
                const bool hasLinear = !hasPrecession && 0 != initLinearVel.Length();
                const bool hasComMotion = hasPrecession || hasLinear;
                const bool hasSpin = 0 != initSpinVel.Length();
                const bool triggerTick = isTriggerBased && subscribingToTriggerMainCycleTicked;

                Vec3 precessionAuthoredRadiusVec = Vec3::sZero();
                float precessionRadius = 0.0f;
                if (hasPrecession) {
                    precessionAuthoredRadiusVec = Vec3(
                        tpConfigFromTile->init_x() - tpConfigFromTile->precession_center_x(),
                        tpConfigFromTile->init_y() - tpConfigFromTile->precession_center_y(),
                        tpConfigFromTile->init_z() - tpConfigFromTile->precession_center_z());
                    precessionRadius = precessionAuthoredRadiusVec.Length();
                }

                MovementWithSpinConstraint* rigidConstraint = nullptr;
                if (hasLinear || hasSpin || hasPrecession) {
                    MovementWithSpinConstraintSettings settings;
                    settings.mHasLinear = hasLinear;
                    settings.mHasSpin = hasSpin;
                    settings.mHasDistance = hasPrecession;
                    settings.mHasLinearLimits = tpConfigFromTile->has_linear_limit_1() && tpConfigFromTile->has_linear_limit_2();
                    settings.mHasSpinLimits = tpConfigFromTile->has_limit_1() && tpConfigFromTile->has_limit_2();
                    if (hasLinear) {
                        settings.mLinearAxisWorld = initLinearVel.Normalized();
                        settings.mLinearLimitMin = settings.mHasLinearLimits ? tpConfigFromTile->linear_limit_1() : -FLT_MAX;
                        settings.mLinearLimitMax = settings.mHasLinearLimits ? tpConfigFromTile->linear_limit_2() : FLT_MAX;
                    }
                    if (hasSpin) {
                        settings.mSpinAxisWorld = initSpinVel.Normalized();
                        settings.mSpinLimitMin = settings.mHasSpinLimits ? tpConfigFromTile->limit_1() : -JPH_PI;
                        settings.mSpinLimitMax = settings.mHasSpinLimits ? tpConfigFromTile->limit_2() : JPH_PI;
                    }
                    if (hasPrecession) {
                        settings.mDistance = precessionRadius;
                    }
                    settings.mInitialRot1 = constraintHelperBody->GetRotation();
                    settings.mInitialRot2 = constraintHelperBody->GetRotation();
                    NON_CONTACT_CONSTRAINT_T* cachedConstraint = getOrCreateCachedNonContactConstraint_NotThreadSafe(EConstraintType::TwoBodyConstraint, EConstraintSubType::MvSpin, constraintHelperBody, tpMainCollider, &settings);
                    JPH_ASSERT(nullptr != cachedConstraint);
                    JPH::Constraint* constraint = cachedConstraint->c;
                    rigidConstraint = static_cast<MovementWithSpinConstraint*>(constraint);
                }

                Vec3 comVel = Vec3::sZero();
                bool keepWalking = false;
                if (hasLinear) {
                    const Vec3 axis = initLinearVel.Normalized();
                    const bool hasLimits = tpConfigFromTile->has_linear_limit_1() && tpConfigFromTile->has_linear_limit_2();
                    const Vec3 curVel(currTp.vel_x(), currTp.vel_y(), currTp.vel_z());
                    const float along = curVel.Dot(axis);
                    const bool moving = std::fabs(along) > 1.0e-6f;
                    bool active = false, reversed = along < 0.0f;
                    int limitPushDir = 0;
                    const int effCooldown = tpConfigFromTile->cooldown_rdf_count();
                    const bool canCooldown = effCooldown < globalPrimitiveConsts->magic_rdf_cnt_infinite();
                    if (hasLimits) {
                        const float mD = rigidConstraint->GetCurrentPosition();
                        const bool atLower = mD <= tpConfigFromTile->linear_limit_1() + 1.0e-5f;
                        const bool atUpper = mD >= tpConfigFromTile->linear_limit_2() - 1.0e-5f;
                        const bool atLimit = atLower || atUpper;
                        if (atLimit) {
                            if (TrapState::TpWalking == currTp.trap_state() && canCooldown && effCooldown <= currTp.frames_in_trap_state()) {
                                nextTp->set_frames_in_trap_state(0);
                            } else if (TrapState::TpIdle == currTp.trap_state()) {
                                if (triggerTick || (!isTriggerBased && canCooldown && effCooldown <= currTp.frames_in_trap_state())) {
                                    nextTp->set_frames_in_trap_state(0);
                                    active = true;
                                    reversed = atUpper;
                                }
                            } else {
                                // Still in the limit dwell window; keep the state alive until cooldown elapses.
                                keepWalking = true;
                                active = true;
                                limitPushDir = atUpper ? 1 : -1;
                            }
                        } else {
                            active = !tpConfigFromTile->init_not_com_move() || moving || triggerTick;
                            if (triggerTick && moving) reversed = !reversed;
                        }
                    } else {
                        active = !tpConfigFromTile->init_not_com_move() || moving || triggerTick;
                        if (triggerTick && moving) reversed = !reversed;
                    }
                    if (active) comVel = reversed ? -initLinearVel : initLinearVel;
                    if (0 != limitPushDir) comVel = axis * (limitPushDir * initLinearVel.Length());
                } else if (hasPrecession) {
                    const Vec3& authoredRadiusVec = precessionAuthoredRadiusVec;
                    const float radius = precessionRadius;
                    Vec3 radiusVec = tpMainCollider->GetCenterOfMassPosition() - constraintHelperBody->GetCenterOfMassPosition();
                    const float lengthEps = globalPrimitiveConsts->length_eps();
                    if (radiusVec.Length() <= lengthEps) radiusVec = authoredRadiusVec;

                    const Vec3 baseVel = initPrecessionVel.Cross(radiusVec);
                    const Vec3 curVel(currTp.vel_x(), currTp.vel_y(), currTp.vel_z());
                    const bool moving = curVel.Length() > 1.0e-6f;
                    bool active = false, reversed = curVel.Dot(baseVel) < 0.0f;
                    const bool hasLimits = tpConfigFromTile->has_precession_limit_1() && tpConfigFromTile->has_precession_limit_2();
                    if (hasLimits && radius > lengthEps) {
                        const Vec3 axis = initPrecessionVel.Normalized();
                        const Vec3 refPerp = authoredRadiusVec - axis * authoredRadiusVec.Dot(axis);
                        const Vec3 curPerp = radiusVec - axis * radiusVec.Dot(axis);
                        if (refPerp.Length() > lengthEps && curPerp.Length() > lengthEps) {
                            const float angle = std::atan2(axis.Dot(refPerp.Cross(curPerp)), refPerp.Dot(curPerp));
                            const bool atLower = angle <= tpConfigFromTile->precession_limit_1() + 1.0e-5f;
                            const bool atUpper = angle >= tpConfigFromTile->precession_limit_2() - 1.0e-5f;
                            if (atLower || atUpper) {
                                if (triggerTick) {
                                    active = true;
                                    reversed = atUpper;
                                }
                            } else {
                                active = !tpConfigFromTile->init_not_com_move() || moving || triggerTick;
                                if (triggerTick && moving) reversed = !reversed;
                            }
                        } else {
                            active = !tpConfigFromTile->init_not_com_move() || moving || triggerTick;
                            if (triggerTick && moving) reversed = !reversed;
                        }
                    } else {
                        active = !tpConfigFromTile->init_not_com_move() || moving || triggerTick;
                        if (triggerTick && moving) reversed = !reversed;
                    }
                    if (active) comVel = reversed ? -baseVel : baseVel;
                }

                Vec3 spinVel = Vec3::sZero();
                if (hasSpin) {
                    const Vec3 spinAxis = initSpinVel.Normalized();
                    const bool hasSpinLimits = tpConfigFromTile->has_limit_1() && tpConfigFromTile->has_limit_2();
                    const Vec3 curAng(currTp.ang_vel_x(), currTp.ang_vel_y(), currTp.ang_vel_z());
                    const bool moving = curAng.Length() > 1.0e-6f;
                    bool active = false, reversed = curAng.Dot(initSpinVel) < 0.0f;
                    if (hasSpinLimits) {
                        float angle = 0.0f;
                        if (nullptr != rigidConstraint) {
                            angle = rigidConstraint->GetCurrentAngle();
                        } else {
                            Quat initQ(tpConfigFromTile->init_q_x(), tpConfigFromTile->init_q_y(), tpConfigFromTile->init_q_z(), tpConfigFromTile->init_q_w());
                            if (0 == tpConfigFromTile->init_q_x() && 0 == tpConfigFromTile->init_q_y() && 0 == tpConfigFromTile->init_q_z() && 0 == tpConfigFromTile->init_q_w()) {
                                initQ = Quat::sIdentity();
                            }
                            const Quat currQ(currTp.q_x(), currTp.q_y(), currTp.q_z(), currTp.q_w());
                            const Quat relQ = currQ * initQ.Conjugated();
                            const Vec3 v(relQ.GetX(), relQ.GetY(), relQ.GetZ());
                            angle = 2.0f * std::atan2(v.Dot(spinAxis), relQ.GetW());
                        }
                        const bool atLower = angle <= tpConfigFromTile->limit_1() + 1.0e-5f;
                        const bool atUpper = angle >= tpConfigFromTile->limit_2() - 1.0e-5f;
                        if (atLower || atUpper) {
                            const int effCooldown = tpConfigFromTile->cooldown_rdf_count();
                            const bool canCooldown = effCooldown < globalPrimitiveConsts->magic_rdf_cnt_infinite();
                            if (!hasComMotion && nullptr != rigidConstraint) {
                                if (TrapState::TpWalking == currTp.trap_state() && canCooldown && effCooldown <= currTp.frames_in_trap_state()) {
                                    nextTp->set_frames_in_trap_state(0);
                                } else if (TrapState::TpIdle == currTp.trap_state()) {
                                    if (triggerTick || (!isTriggerBased && canCooldown && effCooldown <= currTp.frames_in_trap_state())) {
                                        nextTp->set_frames_in_trap_state(0);
                                        active = true;
                                        reversed = atUpper;
                                    }
                                } else {
                                    keepWalking = true;
                                }
                            } else if (triggerTick) {
                                active = true;
                                reversed = atUpper;
                            }
                        } else {
                            active = !tpConfigFromTile->init_not_spin() || moving || triggerTick;
                            if (triggerTick && moving && tpConfigFromTile->trigger_reverse_spin()) reversed = !reversed;
                        }
                    } else {
                        active = !tpConfigFromTile->init_not_spin() || moving || triggerTick;
                        if (triggerTick && moving && tpConfigFromTile->trigger_reverse_spin()) reversed = !reversed;
                    }
                    if (active) spinVel = reversed ? -initSpinVel : initSpinVel;
                }

                newTpLinearVel = comVel;
                newTpAngVel = spinVel;
                nextTp->set_trap_state((keepWalking || 0 != comVel.Length() || 0 != spinVel.Length()) ? TrapState::TpWalking : TrapState::TpIdle);
            } else if (globalPrimitiveConsts->tpts().spring() == tpt) {
                JPH_ASSERT(nullptr != tpConfigFromTile);
                JPH_ASSERT(nullptr != tpMainCollider);
                if (TpWalking == currTp.trap_state() && tpConfigFromTile->cooldown_rdf_count() < currTp.frames_in_trap_state()) {
                    nextTp->set_trap_state(TpIdle);
                    nextTp->set_frames_in_trap_state(0);
                }
            }

            /*
            [REMINDER]

            Unlike "BodyInterface::SetPositionAndRotation", "BodyInterface::SetLinearAndAngularVelocity" WOULDN'T cause "BroadPhaseQuadTree AABB change", hence it's relatively cheap to be executed in a single-threaded traversal here.

            */
            if (nullptr != tpMainCollider) {
                biNoLock->SetLinearAndAngularVelocity(tpMainCollider->GetID(), newTpLinearVel, newTpAngVel);
            }
        }
    }

    jobSys->WaitForJobs(nonContactConstraintSetupMTBarrier);
    jobSys->DestroyBarrier(nonContactConstraintSetupMTBarrier);

    if (!activeNonContactConstraints.empty()) {
        for (int i = 0; i < activeNonContactConstraints.size(); i++) {
            NON_CONTACT_CONSTRAINT_T* single = activeNonContactConstraints[i]; 
            JPH::Constraint* singleC = single->c;
            // It's O(1) time, see https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/ConstraintManager.cpp#L17
            phySys->AddConstraint(singleC);
        }
    }
}

static JPH::BodyID invalidBodyID;
static JPH::SubShapeID emptySubShapeID;
void BaseBattle::batchRemoveFromPhySysAndCache(const int currRdfId, const RenderFrame* currRdf) {
    // Remove "NonContactConstraint"s first, just like what we do in databases :)
    while (!activeNonContactConstraints.empty()) {
        NON_CONTACT_CONSTRAINT_T* single = activeNonContactConstraints.back();
        activeNonContactConstraints.pop_back();
        JPH::Constraint* singleC = single->c;
        auto nonContactConstraintType = single->theType; 
        auto nonContactConstraintSubType = single->theSubType;
        auto ud1 = single->ud1;
        auto ud2 = single->ud2;
        NON_CONTACT_CONSTRAINT_CACHE_KEY_T k(nonContactConstraintType, nonContactConstraintSubType, ud1, ud2);

        auto it = cachedNonContactConstraints.find(k);
        if (it == cachedNonContactConstraints.end()) {
            NON_CONTACT_CONSTRAINT_Q q = { single };
            cachedNonContactConstraints.emplace(k, q);
        } else {
            auto& cacheQue = it->second;
            cacheQue.push_back(single);
        }
        /* [REMINDER]

        ["ConstraintManager.Remove(...)"](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/ConstraintManager.cpp#L51) is very efficient due to the use of "Constraint.mConstraintIndex & swapping to tail & pop_back" trick, therefore unlike "Body"s, it's totally OK if we choose to call "phySys->RemoveConstraint(...)" on each single "activeNonContactConstraints.back()".
        */
        phySys->RemoveConstraint(singleC);
    }

    bodyIDsToClear.clear();
    while (!activeChColliders.empty()) {
        CH_COLLIDER_T* single = activeChColliders.back();
        activeChColliders.pop_back();
        auto bodyID = single->GetBodyID();
        uint64_t ud = biNoLock->GetUserData(bodyID);
        uint64_t udt = getUDT(ud);
        const CharacterDownsync& currChd = immutableCurrChdFromUd(udt, ud);
        const CharacterConfig* cc = getCc(currChd.species_id());

        calcChCacheKey(cc, chCacheKeyHolder); // [WARNING] Don't use the "immediate shape" attached to "single" for capsuleKey forming, it's different from the values of corresponding "CharacterConfig*".
        auto it = cachedChColliders.find(chCacheKeyHolder);
        if (it == cachedChColliders.end()) {
            // [REMINDER] Lifecycle of this stack-variable "q" will end after exiting the current closure, thus if "cachedChColliders" is to retain it out of the current closure, some extra space is to be used.
            CH_COLLIDER_Q q = { single };
            cachedChColliders.emplace(chCacheKeyHolder, q);
        } else {
            auto& cacheQue = it->second;
            cacheQue.push_back(single);
        }
        biNoLock->SetFriction(bodyID, globalPrimitiveConsts->default_ch_friction()); // ALWAYS resume friction here, single-threaded
        single->SetGroundBodyID(invalidBodyID, emptySubShapeID);
        single->SetGroundBodyPosition(Vec3::sZero(), Vec3::sZero());
        single->SetGroundState(JPH::CharacterBase::EGroundState::InAir);
        single->SetGroundBodyUd(JPH::PhysicsMaterial::sDefault, Vec3::sZero(), 0);
        single->SetPositionAndRotation(safeDeactiviatedPosition, Quat::sIdentity(), EActivation::DontActivate, true); // [WARNING] To avoid spurious awakening. See "RuleOfThumb.md" for details.
        single->SetLinearAndAngularVelocity(Vec3::sZero(), Vec3::sZero(), true);
        bodyIDsToClear.push_back(bodyID);
    }

    while (!activeBlColliders.empty()) { 
        BL_COLLIDER_T* single = activeBlColliders.back();
        activeBlColliders.pop_back();
        auto ud = single->GetUserData();
        JPH_ASSERT(0 < transientUdToCurrBl.count(ud));
        const Bullet& bl = *(transientUdToCurrBl.at(ud));
        JPH_ASSERT(globalPrimitiveConsts->terminating_bullet_id() != bl.id());
        const Skill* skill = nullptr;
        const BulletConfig* bc = nullptr;
        FindBulletConfig(bl.skill_id(), bl.active_skill_hit(), skill, bc, globalConfigConsts->skill_configs());
        const BulletType blType = bc->b_type();
        EMotionType immediateMotionType = calcBlMotionType(blType);
        bool immediateIsSensor = calcBlIsSensor(blType);
        calcBlCacheKey(blType, immediateMotionType, immediateIsSensor, MyObjectLayers::MOVING, blCacheKeyHolder);
        auto it = cachedBlColliders.find(blCacheKeyHolder);

        if (it == cachedBlColliders.end()) {
            BL_COLLIDER_Q q = { single };
            cachedBlColliders.emplace(blCacheKeyHolder, q);
        } else {
            auto& cacheQue = it->second;
            cacheQue.push_back(single);
        }

        biNoLock->SetPositionAndRotation(single->GetID()
            , safeDeactiviatedPosition // [WARNING] To avoid spurious awakening. See "RuleOfThumb.md" for details.
            , Quat::sIdentity()
            , EActivation::DontActivate);
        biNoLock->SetLinearAndAngularVelocity(single->GetID(), Vec3::sZero(), Vec3::sZero());
        bodyIDsToClear.push_back(single->GetID());
    }

    while (!activeTpColliders.empty()) { 
        TP_COLLIDER_T* single = activeTpColliders.back();
        activeTpColliders.pop_back();
        auto ud = single->GetUserData();
        JPH_ASSERT(0 < transientUdToCurrTrap.count(ud));
        if (transientSpringUds.count(ud)) {
            transientSpringUds.erase(ud);
        }
        if (transientSlipJumpableUds.count(ud)) {
            transientSlipJumpableUds.erase(ud);
        }
        if (transientUdToSlope.count(ud)) {
            transientUdToSlope.erase(ud);
        }
        if (transientUdToStairsP.count(ud)) {
            transientUdToStairsP.erase(ud);
        }
        if (transientUdToStairsN.count(ud)) {
            transientUdToStairsN.erase(ud);
        }
        if (transientWallGrabProhibitingUds.count(ud)) {
            transientWallGrabProhibitingUds.erase(ud);
        }
        const Trap& tp = *(transientUdToCurrTrap.at(ud));
        JPH_ASSERT(globalPrimitiveConsts->terminating_trap_id() != tp.id());
        const TrapConfig* tpConfig = nullptr;
        const TrapConfigFromTiled* tpConfigFromTile = nullptr;
        FindTrapConfig(tp.tpt(), tp.id(), trapConfigFromTileDict, tpConfig, tpConfigFromTile, globalConfigConsts->trap_configs());
        JPH_ASSERT(nullptr != tpConfig);
        if (nullptr == tpConfigFromTile) {
            calcTpCacheKey(tpConfig->tpt(), single->GetMotionType(), single->IsSensor(), single->GetObjectLayer(), tpCacheKeyHolder);
        } else {
            const bool hasExtraCollidingSections = (!single->IsSensor() && 0 < tpConfigFromTile->extra_colliding_sections_size());
            const uint64_t compoundGeometrySignature = hasExtraCollidingSections ? calcCompoundTrapGeometrySignature(tpConfigFromTile) : 0;
            calcTpCacheKey(tpConfigFromTile->tpt(), single->GetMotionType(), single->IsSensor(), single->GetObjectLayer(), tpCacheKeyHolder, hasExtraCollidingSections, compoundGeometrySignature);
        }
        auto it = cachedTpColliders.find(tpCacheKeyHolder);

        if (it == cachedTpColliders.end()) {
            TP_COLLIDER_Q q = { single };
            cachedTpColliders.emplace(tpCacheKeyHolder, q);
        } else {
            auto& cacheQue = it->second;
            cacheQue.push_back(single);
        }

        biNoLock->SetPositionAndRotation(single->GetID()
            , safeDeactiviatedPosition // [WARNING] To avoid spurious awakening. See "RuleOfThumb.md" for details.
            , Quat::sIdentity()
            , EActivation::DontActivate);
        biNoLock->SetLinearAndAngularVelocity(single->GetID(), Vec3::sZero(), Vec3::sZero());
        bodyIDsToClear.push_back(single->GetID());
    }

    while (!activeTrColliders.empty()) { 
        TR_COLLIDER_T* single = activeTrColliders.back();
        activeTrColliders.pop_back();
        auto ud = single->GetUserData();
        JPH_ASSERT(0 < transientUdToCurrTrigger.count(ud));
        const Trigger& tr = *(transientUdToCurrTrigger.at(ud));
        JPH_ASSERT(globalPrimitiveConsts->terminating_trigger_id() != tr.id());
        JPH_ASSERT(0 < triggerConfigFromTileDict.count(tr.id()));
        auto* triggerConfigFromTile = triggerConfigFromTileDict.at(tr.id());

        calcTrCacheKey(tr.trt(), EMotionType::Static, true, MyObjectLayers::NON_MOVING, trCacheKeyHolder);
        auto it = cachedTrColliders.find(trCacheKeyHolder);

        if (it == cachedTrColliders.end()) {
            TR_COLLIDER_Q q = { single };
            cachedTrColliders.emplace(trCacheKeyHolder, q);
        } else {
            auto& cacheQue = it->second;
            cacheQue.push_back(single);
        }

        biNoLock->SetPositionAndRotation(single->GetID()
            , safeDeactiviatedPosition // [WARNING] To avoid spurious awakening. See "RuleOfThumb.md" for details.
            , Quat::sIdentity()
            , EActivation::DontActivate);
        biNoLock->SetLinearAndAngularVelocity(single->GetID(), Vec3::sZero(), Vec3::sZero());
        bodyIDsToClear.push_back(single->GetID());
    }

    while (!activePickableColliders.empty()) {
        PK_COLLIDER_T* single = activePickableColliders.back();
        activePickableColliders.pop_back();
        auto ud = single->GetUserData();
        JPH_ASSERT(0 < transientUdToCurrPickable.count(ud));
        const Pickable& pk = *(transientUdToCurrPickable.at(ud));
        JPH_ASSERT(globalPrimitiveConsts->terminating_pickable_id() != pk.id());

        const BoxShape* shape = static_cast<const BoxShape*>(single->GetShape());
        const Vec3 existingHalfExtent = shape->GetHalfExtent();
        calcPkCacheKey(pk.pickup_type(), EMotionType::Dynamic, false, MyObjectLayers::MOVING, pkCacheKeyHolder);
        auto it = cachedPickableColliders.find(pkCacheKeyHolder);

        if (it == cachedPickableColliders.end()) {
            PK_COLLIDER_Q q = { single };
            cachedPickableColliders.emplace(pkCacheKeyHolder, q);
        } else {
            auto& cacheQue = it->second;
            cacheQue.push_back(single);
        }

        biNoLock->SetPositionAndRotation(single->GetID()
            , safeDeactiviatedPosition // [WARNING] To avoid spurious awakening. See "RuleOfThumb.md" for details.
            , Quat::sIdentity()
            , EActivation::DontActivate);
        biNoLock->SetLinearAndAngularVelocity(single->GetID(), Vec3::sZero(), Vec3::sZero());
        bodyIDsToClear.push_back(single->GetID());
    }

    while (!activeHbSbColliders.empty()) {
        HB_SB_COLLIDER_T* single = activeHbSbColliders.back();
        activeHbSbColliders.pop_back();
        auto ud = single->GetUserData();

        const BoxShape* shape = static_cast<const BoxShape*>(single->GetShape());
        const Vec3 existingHalfExtent = shape->GetHalfExtent();

        calcHbSbCacheKey(existingHalfExtent.GetX(), existingHalfExtent.GetY(), hbSbCacheKeyHolder);
        auto it = cachedHbSbColliders.find(hbSbCacheKeyHolder);

        if (it == cachedHbSbColliders.end()) {
            HB_SB_COLLIDER_Q q = { single };
            cachedHbSbColliders.emplace(hbSbCacheKeyHolder, q);
        } else {
            auto& cacheQue = it->second;
            cacheQue.push_back(single);
        }

        biNoLock->SetPositionAndRotation(single->GetID()
            , safeDeactiviatedPosition // [WARNING] To avoid spurious awakening. See "RuleOfThumb.md" for details.
            , Quat::sIdentity()
            , EActivation::DontActivate);
        biNoLock->SetLinearAndAngularVelocity(single->GetID(), Vec3::sZero(), Vec3::sZero());
        bodyIDsToClear.push_back(single->GetID());
    }

    /*
    [WARNING]

    Unlike "BodyInterface::RemoveBodies", the cheaper "BodyInterface::DeactivateBodies" saves (potential) operations of "QuadTree nodes", e.g.
    - merging "QuadTree nodes", or
    - splitting "QuadTree nodes", or
    - moving bodies across "QuadTree nodes".

    In terms of Jolt implementation,
    - [BodyInterface::DeactivateBodies](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Body/BodyInterface.cpp#L249) doesn't even touch "BodyInterface.mBroadPhase" (thus no operation on the QuadTree), and
    - [BodyInterface::RemoveBodies](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Body/BodyInterface.cpp#L202) contains "BodyInterface::DeactivateBodies".
    */
    if (!bodyIDsToClear.empty()) {
        biNoLock->DeactivateBodies(bodyIDsToClear.data(), bodyIDsToClear.size());
    }

    // This function will remove or deactivate all bodies attached to "phySys", so this mapping cache will certainly become invalid.
    transientTrapTerrainSpikeBulletKeys.clear();
    transientUdToChCollider.clear();
    transientUdToBodyID.clear();
    transientUdToTpCollider.clear();
    transientUdToConstraintHelperBodyID.clear();
    transientUdToConstraintHelperBody.clear();
    transientUdToCollisionUdHolder.clear();
    collisionUdHolderStockCache.Clear_ThreadSafe();
    transientUdToInputInducedMotion.clear();
    inputInducedMotionStockCache.Clear_ThreadSafe();

    transientUdToCurrPlayer.clear();
    transientUdToNextPlayer.clear();

    transientUdToCurrNpc.clear();
    transientUdToNextNpc.clear();
    transientUdToNpcVisionBulletResult.clear();

    transientUdToCurrBl.clear();
    transientUdToNextBl.clear();

    transientUdToCurrTrap.clear();
    transientUdToNextTrap.clear();

    transientUdToCurrTrigger.clear();
    transientUdToNextTrigger.clear();

    transientUdToCurrPickable.clear();
    transientUdToNextPickable.clear();
    for (auto& oneSlotSeenPlayerUds : transientSeenPlayerUdsPerPkSlot) oneSlotSeenPlayerUds.clear(); 

    transientOffenderUdToSuperAtkGaugeInc.clear();
    transientOffenderUdToBeatsCntInc.clear();
    
    mNextRdfBulletIdCounter = 1;
    mNextRdfBulletCount = 0;

    mNextRdfNpcIdCounter = 1;
    mNextRdfNpcCount = 0;

    mNextRdfPickableIdCounter = 1;
    mNextRdfPickableCount = 0;

    mNextRdfTrapIdCounter = 1;
    mNextRdfTriggerCount = 0;

    mNextRdfDynamicTrapCount = 0;

    mNextRdfAimingRayCount = 0;
    mNextRdfFulfilledTriggerCount = 0;
    mNextRdfPreparedTriggerUdCnt = 0;
    mNextRdfShopOpenCnt.store(0, std::memory_order_relaxed);
}

void BaseBattle::deriveCharacterOpPattern(const int currRdfId, const CharacterDownsync& currChd, const Vec3& currChdFacing, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CharacterDownsync* nextChd, bool currEffInAir, bool notDashing, const InputFrameDecoded& ifDecoded, int& outPatternId, int& outEffDx, int& outEffDy) {
    outEffDx = 0;
    outEffDy = 0;

    updateBtnHoldingByInput(currChd, ifDecoded, nextChd);

    const DebuffConfig* activeElementalDebuff = findActiveElementalDebuffConfig(currChd);
    if (nullptr != activeElementalDebuff && DebuffType::FrozenPositionLocked == activeElementalDebuff->type()) {
        outPatternId = globalPrimitiveConsts->pattern_id_unable_to_op();
        return;
    }

    if (1 >= currChd.frames_to_recover()) {
        outEffDx = ifDecoded.dx();
        outEffDy = ifDecoded.dy();
    } else if (WalkingAtk1 == currChd.ch_state() || WalkingAtk4 == currChd.ch_state()) {
        outEffDx = ifDecoded.dx();
    } else if (isInBlockStun(currChd)) {
        // Reserve only "effDy" for later use by "useSkill", e.g. to break free from block-stun by certain skills.
        outEffDy = ifDecoded.dy();
    }

    outPatternId = globalPrimitiveConsts->pattern_id_no_op();
    int effFrontOrBack = (ifDecoded.dx() * currChdFacing.GetX()); // [WARNING] Deliberately using "ifDecoded.dx()" instead of "effDx (which could be 0 in block stun)" here!

    if (globalPrimitiveConsts->pattern_id_no_op() == outPatternId) {
        if (0 < ifDecoded.btn_b_level()) {
            if (0 == currChd.btn_b_holding_rdf_cnt()) {
                if (0 < ifDecoded.btn_c_level()) {
                    outPatternId = globalPrimitiveConsts->pattern_inventory_slot_bc();
                } else if (0 > ifDecoded.dy()) {
                    outPatternId = globalPrimitiveConsts->pattern_down_b();
                } else if (0 < ifDecoded.dy()) {
                    outPatternId = globalPrimitiveConsts->pattern_up_b();
                } else {
                    outPatternId = globalPrimitiveConsts->pattern_b();
                }
            } else {
                outPatternId = globalPrimitiveConsts->pattern_hold_b();
            }
        } else {
            // 0 >= ifDecoded.btn_b_level()
            if (globalPrimitiveConsts->btn_b_holding_rdf_cnt_threshold_2() <= currChd.btn_b_holding_rdf_cnt()) {
                outPatternId = globalPrimitiveConsts->pattern_released_b();
            }
        }
    }

    if (globalPrimitiveConsts->pattern_hold_b() == outPatternId || globalPrimitiveConsts->pattern_id_no_op() == outPatternId) {
        if (0 < ifDecoded.btn_e_level()) {
            // E is consulted only while "outPatternId" is still "pattern_hold_b" or "no_op", so a fresh B
            // press (or B+direction / B-release) this tick takes precedence; when E does produce a pattern,
            // the C/D/F/L/R chain below (gated on "no_op") is skipped. Whether that pattern starts a
            // dash/slide is left to "useSkill" via the transit table, the single source of truth for it.
            if (0 == currChd.btn_e_holding_rdf_cnt()) {
                if (notDashing) {
                    if (0 < effFrontOrBack) {
                        outPatternId = (globalPrimitiveConsts->pattern_hold_b() == outPatternId ? globalPrimitiveConsts->pattern_front_e_hold_b() : globalPrimitiveConsts->pattern_front_e());
                    } else if (0 > effFrontOrBack) {
                        outPatternId = (globalPrimitiveConsts->pattern_hold_b() == outPatternId ? globalPrimitiveConsts->pattern_back_e_hold_b() : globalPrimitiveConsts->pattern_back_e());
                        outEffDx = 0; // [WARNING] Otherwise the character will turn around
                    } else if (0 > ifDecoded.dy()) {
                        outPatternId = (globalPrimitiveConsts->pattern_hold_b() == outPatternId ? globalPrimitiveConsts->pattern_down_e_hold_b() : globalPrimitiveConsts->pattern_down_e());
                    } else if (0 < ifDecoded.dy()) {
                        outPatternId = (globalPrimitiveConsts->pattern_hold_b() == outPatternId ? globalPrimitiveConsts->pattern_up_e_hold_b() : globalPrimitiveConsts->pattern_up_e());
                    } else {
                        outPatternId = (globalPrimitiveConsts->pattern_hold_b() == outPatternId ? globalPrimitiveConsts->pattern_e_hold_b() : globalPrimitiveConsts->pattern_e());
                    }
                }
            } else {
                outPatternId = (globalPrimitiveConsts->pattern_hold_b() == outPatternId ? globalPrimitiveConsts->pattern_hold_e_hold_b() : globalPrimitiveConsts->pattern_hold_e());
            }
        }
    }

    if (globalPrimitiveConsts->pattern_id_no_op() == outPatternId) {
        if (0 < ifDecoded.btn_c_level()) {
            if (0 == currChd.btn_c_holding_rdf_cnt()) {
                outPatternId = globalPrimitiveConsts->pattern_inventory_slot_c();
                if (0 < ifDecoded.btn_b_level()) {
                    outPatternId = globalPrimitiveConsts->pattern_inventory_slot_bc();
                } 
            } else {
                outPatternId = globalPrimitiveConsts->pattern_hold_inventory_slot_c();
                if (0 < ifDecoded.btn_b_level() && 0 == currChd.btn_b_holding_rdf_cnt()) {
                    outPatternId = globalPrimitiveConsts->pattern_inventory_slot_bc();
                }
            }
        } else if (0 < ifDecoded.btn_d_level()) {
            if (0 == currChd.btn_d_holding_rdf_cnt()) {
                outPatternId = globalPrimitiveConsts->pattern_inventory_slot_d();
            } else {
                outPatternId = globalPrimitiveConsts->pattern_hold_inventory_slot_d();
            }
        } else if (0 < ifDecoded.btn_f_level()) {
            if (0 == currChd.btn_f_holding_rdf_cnt()) {
                outPatternId = globalPrimitiveConsts->pattern_f();
            }
        } else if (0 < ifDecoded.btn_l_level()) {
            if (0 == currChd.btn_l_holding_rdf_cnt()) {
                outPatternId = globalPrimitiveConsts->pattern_l();
            }
        } else if (0 < ifDecoded.btn_r_level()) {
            if (0 == currChd.btn_r_holding_rdf_cnt()) {
                outPatternId = globalPrimitiveConsts->pattern_r();
            }
        }
    }

    /*
    The A press is decided LAST because it is the only press that can displace another pattern: only a held attack
    ("pattern_hold_b") or an otherwise idle tick yields to it, so any B/E/C/D/F/L/R press or release suppresses the
    jump. The kind of jump then picks the pattern, which is what "prepareJumpStartup" reads back.
    */
    if ((globalPrimitiveConsts->pattern_hold_b() == outPatternId || globalPrimitiveConsts->pattern_id_no_op() == outPatternId)
        && 0 < ifDecoded.btn_a_level()
        && 0 == currChd.btn_a_holding_rdf_cnt()
        && BaseBattleCollisionFilter::chCanJumpWithInertia(currChd, cc, notDashing, isInJumpStartup(currChd, cc))) {
        const bool downPressed = (0 > ifDecoded.dy() && 0 == ifDecoded.dx());
        const bool notCrouching = !isCrouching(currChd.ch_state(), cc);
        const bool slidingOrDashing = !notDashing;
        if (!currEffInAir && downPressed
            && (transientSlipJumpableUds.count(currChd.ground_ud()) || transientUdToStairsP.count(currChd.ground_ud()) || transientUdToStairsN.count(currChd.ground_ud()))) {
            outPatternId = globalPrimitiveConsts->pattern_down_a();
        } else if (currEffInAir && currChd.omit_gravity() && !cc->omit_gravity() && downPressed) {
            outPatternId = globalPrimitiveConsts->pattern_down_a();
        } else if (currEffInAir && 0 < currChd.remaining_air_jump_quota()) {
            outPatternId = globalPrimitiveConsts->pattern_a();
        } else if (!currEffInAir && (notCrouching || slidingOrDashing)) {
            outPatternId = globalPrimitiveConsts->pattern_a();
        } else if (OnWallIdle1 == currChd.ch_state()) {
            // Wall jumps do not spend the air-jump quota, hence the fallback past the quota test above.
            outPatternId = globalPrimitiveConsts->pattern_a();
        }
    }
}

void BaseBattle::processSingleCharacterInput(const int currRdfId, float dt, int patternId, int effDx, int effDy, bool slowDownToAvoidOverlap, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, uint64_t ud, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking, bool currInBlockStun, bool currAtked, bool currParalyzed, const bool currIsFlying, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CharacterDownsync* nextChd, RenderFrame* nextRdf, bool& usedSkill, const CH_COLLIDER_T* chCollider, InputInducedMotion* ioInputInducedMotion, bool& ioGravityDirty, bool& ioFrictionDirty) {
    if (globalPrimitiveConsts->jump_holding_rdf_cnt_threshold_2() > currChd.btn_a_holding_rdf_cnt() && globalPrimitiveConsts->jump_holding_rdf_cnt_threshold_2() <= nextChd->btn_a_holding_rdf_cnt() && !currChd.omit_gravity() && cc->jump_holding_to_fly() && proactiveJumpingSet.count(currChd.ch_state())) {
        /*
           (a.) The original "hold-only-to-fly" is prone to "falsely predicted flying" due to not being edge-triggered;
           (b.) However, "releasing BtnA at globalPrimitiveConsts->jump_holding_rdf_cnt_threshold_2() <= currChd.btn_a_holding_rdf_cnt()" makes it counter-intuitive to use when playing, the trade-off is not easy for me...
         */
        nextChd->set_omit_gravity(true);
        nextChd->set_flying_rdf_countdown(cc->flying_quota_rdf_cnt());
    }

    /*
    Charge maintenance belongs to the "B is held" input, not to a pattern: an A rising edge takes the pattern slot for
    its jump, an E press takes it for a dash, and a slot-routed press never reaches "useSkill" at all. Keying off the
    holding counter keeps the recovery timer armed on every such tick, and a skill that starts later in this function
    still overwrites the timer with its own value.
    */
    if (0 < nextChd->btn_b_holding_rdf_cnt()) {
        const Skill* chargingSkillConfig = nullptr;
        const BulletConfig* chargingBulletConfig = nullptr;
        FindBulletConfig(currChd.active_skill_id(), currChd.active_skill_hit(), chargingSkillConfig, chargingBulletConfig, globalConfigConsts->skill_configs());
        armChargingRecoveryIfNeeded(currChd, nextChd, chargingSkillConfig, cc);
    }

    int outSkillId = globalPrimitiveConsts->no_skill();
    const Skill* outSkillConfig = nullptr;
    const BulletConfig* outPivotBc = nullptr;

    int slotArrIdx = -1;
    auto slotIdxIt = inputPatternToSlotIndex.find(patternId);
    if (slotIdxIt != inputPatternToSlotIndex.end()) {
        slotArrIdx = slotIdxIt->second;
    }

    if (0 <= slotArrIdx) {
        usedSkill = useInventorySlot(currRdfId, nextRdf, slotArrIdx, currChd, currChdFacing, ud, cc, chOverride, nextChd, currEffInAir, currParalyzed, outSkillId, outSkillConfig, outPivotBc);
    } else {
        usedSkill = useSkill(currRdfId, nextRdf, currChd, currChdFacing, ud, cc, chOverride, nextChd, effDx, effDy, patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking, currInBlockStun, currAtked, currParalyzed, outSkillId, outSkillConfig, outPivotBc);
    }

    const BodyID chBodyID = chCollider->GetBodyID(); 
    /*
    if (cc->btn_b_auto_unhold_ch_states().contains(nextChd->ch_state())) {
        // [WARNING] For "autofire" skills.
        nextChd->set_btn_b_holding_rdf_cnt(0);
    }
    */

    if (usedSkill) {
        if (!currIsFlying) {
            bi->SetFriction(chBodyID, globalPrimitiveConsts->default_ch_friction());
            ioFrictionDirty = true;
            if (!outPivotBc->allows_walking()) {
                if (globalPrimitiveConsts->no_lock_vel() != outPivotBc->self_lock_vel_x()) {
                    ioInputInducedMotion->velCOM.SetX(currChd.ground_vel_x());
                }
                if (globalPrimitiveConsts->no_lock_vel() != outPivotBc->self_lock_vel_y()) {
                    ioInputInducedMotion->velCOM.SetY(currChd.ground_vel_y());
                }
            } else {
                if (0 != effDx) {
                    int xfac = (0 < effDx ? 1 : -1);
                    ioInputInducedMotion->forceCOM.SetX(xfac * (cc->acc_mag_x() * massProps.mMass));
                }
            }

            bool nextNotDashing = BaseBattleCollisionFilter::chIsNotDashing(*nextChd);
            if (!nextNotDashing) {
                addVfxAsBlHitToNextFrame(currRdfId, nextRdf, outSkillId, Vec3(nextChd->x(), nextChd->y(), nextChd->z()), Quat(nextChd->q_x(), nextChd->q_y(), nextChd->q_z(), nextChd->q_w()));
            }

            if (InAirDashing == outSkillConfig->bound_ch_state()) {
                // The quota cost itself lives on the skill ("Skill.air_dash_quota_delta", applied in "applySkillById"); only the physics of
                // floating through an air dash stays here, keyed on the bound state.
                bi->SetGravityFactor(chBodyID, 0);
                ioGravityDirty = true;
            } else {
                if (!nextNotDashing) {
                    bi->SetFriction(chBodyID, globalPrimitiveConsts->ground_dashing_ch_friction());
                    ioFrictionDirty = true;
                }
            }
        } else {
        }
        if (currParalyzed) {
            // PositionLockedOnly lets the skill start while keeping its horizontal movement at zero.
            ioInputInducedMotion->velCOM.SetX(0);
            ioInputInducedMotion->forceCOM.SetX(0);
        }
/*
#ifndef NDEBUG
        std::ostringstream oss1;
        oss1 << "@currRdfId=" << currRdfId << ", set nextChd ch_state=" << nextChd->ch_state() << " and frames_in_ch_state=" << nextChd->frames_in_ch_state();
        Debug::Log(oss1.str(), DColor::Orange);
#endif // !NDEBUG
*/
    } else {
        bool currInJumpStartup = isInJumpStartup(currChd, cc); 
        prepareJumpStartup(currRdfId, currChd, currIsFlying, ud, massProps, currChdFacing, patternId, nextChd, currEffInAir, cc, chOverride, currParalyzed, chCollider, currInJumpStartup, currDashing, ioInputInducedMotion);
        if (InAirIdle2ByJump == nextChd->ch_state() && 0 == nextChd->frames_in_ch_state()) {
            addVfxAsBlHitToNextFrame(currRdfId, nextRdf, cc->air_jump_skill_id(), Vec3(nextChd->x(), nextChd->y(), nextChd->z()), Quat(nextChd->q_x(), nextChd->q_y(), nextChd->q_z(), nextChd->q_w()));
        }
        bool nextInJumpStartup = isInJumpStartup(*nextChd, cc); 

        if (!currIsFlying) {
            // [WARNING] This is a necessary cleanup before "processInertiaWalking"!
            if (1 == currChd.frames_to_recover() && 0 == nextChd->frames_to_recover() && atkedSet.count(currChd.ch_state())) {
                ioInputInducedMotion->velCOM.Set(currChd.ground_vel_x(), currChd.ground_vel_y(), 0);
            }

            processInertiaWalking(currRdfId, dt, currChd, massProps, currChdFacing, nextChd, currEffInAir, effDx, effDy, cc, chOverride, currParalyzed, currInBlockStun, ud, chCollider, currInJumpStartup, nextInJumpStartup, currDashing, ioInputInducedMotion, ioGravityDirty, ioFrictionDirty);
        } else {
            processInertiaFlying(currRdfId, dt, currChd, massProps, currChdFacing, nextChd, effDx, effDy, cc, chOverride, currParalyzed, currInBlockStun, ud, chCollider, currInJumpStartup, nextInJumpStartup, currDashing, ioInputInducedMotion, ioGravityDirty, ioFrictionDirty);

            if (!currParalyzed && globalPrimitiveConsts->pattern_id_unable_to_op() != patternId && 0 == currChd.locking_on_ud() && cc->anti_gravity_when_idle() && 0 >= currChd.frames_to_recover() && InAirIdle1NoJump != currChd.ch_state() && cc->anti_gravity_frames_lingering() < currChd.frames_in_ch_state()) {
#ifndef NDEBUG
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", flying characterUd=" << ud << " turning anit-gravity idle: currChS=" << currChd.ch_state() << ", currFc=" << currChd.frames_in_ch_state();
                Debug::Log(oss.str(), DColor::Orange);
#endif
                nextChd->set_ch_state(InAirIdle1NoJump);
                nextChd->set_frames_in_ch_state(InAirIdle1NoJump);
                float newVelX = 0;
                float newVelY = cc->speed();
                ioInputInducedMotion->velCOM.Set(newVelX, newVelY, currChd.vel_z());
            }
        }
            
        Quat currChdQRaw(currChd.q_x(), currChd.q_y(), currChd.q_z(), currChd.q_w());
        const Quat newYRot = Quat::sRotation(cYAxis, dt*ioInputInducedMotion->angVelCOM.GetY()); 
        Quat nextChdQ = newYRot*currChdQRaw; 
/*
#ifndef NDEBUG 
        if (onWallSet.count(currChd.ch_state()) && 0 != effDx) {
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", characterUd=" << ud << ": on wall nextQ=(" << nextChdQ.GetX() << ", " << nextChdQ.GetY() << ", " << nextChdQ.GetZ() << ", " << nextChdQ.GetW() << "), effDx=" << effDx << ", angVelCOM=(" << ioInputInducedMotion->angVelCOM.GetX() << ", " << ioInputInducedMotion->angVelCOM.GetY() << ", " << ioInputInducedMotion->angVelCOM.GetZ() << ") #2";
            Debug::Log(oss.str(), DColor::Orange);
        }
#endif
*/
        clampChdQ(nextChdQ, effDx);
        nextChd->set_q_x(nextChdQ.GetX());
        nextChd->set_q_y(nextChdQ.GetY());
        nextChd->set_q_z(nextChdQ.GetZ());
        nextChd->set_q_w(nextChdQ.GetW());
/*
#ifndef NDEBUG 
        if (onWallSet.count(currChd.ch_state()) && 0 != effDx) {
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", characterUd=" << ud << ": on wall nextQ=(" << nextChdQ.GetX() << ", " << nextChdQ.GetY() << ", " << nextChdQ.GetZ() << ", " << nextChdQ.GetW() << "), effDx=" << effDx << ", angVelCOM=(" << ioInputInducedMotion->angVelCOM.GetX() << ", " << ioInputInducedMotion->angVelCOM.GetY() << ", " << ioInputInducedMotion->angVelCOM.GetZ() << ") #3";
            Debug::Log(oss.str(), DColor::Orange);
        }
#endif
*/
        bool nextNotDashing = BaseBattleCollisionFilter::chIsNotDashing(*nextChd);
        bool nextEffInAir = isEffInAir(*nextChd, nextNotDashing);
        processDelayedBulletSelfVel(currRdfId, currChd, massProps, currChdFacing, nextChd, cc, chOverride, currParalyzed, nextEffInAir, ioInputInducedMotion);

        if (0 >= currChd.frames_to_recover()) {
            if (slowDownToAvoidOverlap) {
                ioInputInducedMotion->velCOM *= 0.25;
            }
        }

        if (!currIsFlying && currDashing) {
            if (InAirDashing == currChd.ch_state()) {
                bi->SetGravityFactor(chBodyID, 0);
                ioGravityDirty = true;
            } else {
                bi->SetFriction(chBodyID, globalPrimitiveConsts->ground_dashing_ch_friction());
                ioFrictionDirty = true;
            }
        }

        if (globalPrimitiveConsts->pattern_f() == patternId) {
            ioInputInducedMotion->patternFTriggered = true;
        }

        if (0 < effDy) {
            // [WARNING] Experimental.
            ioInputInducedMotion->stairsIntended = true;
        }
    }

    if (transientSpringUds.count(currChd.ground_ud())) {
        const Trap* currTp = transientUdToCurrTrap.at(currChd.ground_ud());
        if (TpWalking == currTp->trap_state()) {
            const TrapConfig* tpConfig = nullptr;
            const TrapConfigFromTiled* tpConfigFromTile = nullptr;
            FindTrapConfig(currTp->tpt(), currTp->id(), trapConfigFromTileDict, tpConfig, tpConfigFromTile, globalConfigConsts->trap_configs());
            Vec3 sliderAxisPositive(tpConfigFromTile->init_linear_vel_x(), tpConfigFromTile->init_linear_vel_y(), tpConfigFromTile->init_linear_vel_z());
            sliderAxisPositive = 0 == sliderAxisPositive.Length() ? Vec3::sZero() : sliderAxisPositive.Normalized();
            ioInputInducedMotion->forceCOM += sliderAxisPositive * ((tpConfigFromTile->limit_3() - phySys->GetGravity().GetY()) * massProps.mMass);
        } else if (TpIdle == currTp->trap_state()) {
            Trap* nextTp = transientUdToNextTrap.at(currChd.ground_ud());
            if (nullptr != nextTp && TpIdle == nextTp->trap_state()) {
                nextTp->set_trap_state(TpWalking);
                nextTp->set_frames_in_trap_state(0);
            }
        }
    }

    if (AdhocBomb == nextChd->ch_state()) {
        // The ad-hoc bomb throw is a stationary cast, usable from walking/idle on the ground and in air: hold
        // the caster's velocity at zero for the whole state. An airborne throw also cancels gravity, so it hangs
        // in place instead of falling through the animation.
        ioInputInducedMotion->velCOM.Set(0, 0, 0);
        ioInputInducedMotion->forceCOM.Set(0, 0, 0);
        if (currEffInAir || 0 == nextChd->ground_ud()) {
            bi->SetGravityFactor(chBodyID, 0);
            ioGravityDirty = true;
        }
    }
}


void BaseBattle::processDelayedBulletSelfVel(const int currRdfId, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, CharacterDownsync* nextChd, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, const bool currParalyzed, const bool nextEffInAir, InputInducedMotion* ioInputInducedMotion) {
    const Skill* skill = nullptr;
    const BulletConfig* bulletConfig = nullptr;
    if (globalPrimitiveConsts->no_skill() == currChd.active_skill_id() || globalPrimitiveConsts->no_skill_hit() == currChd.active_skill_hit()) return;
    FindBulletConfig(currChd.active_skill_id(), currChd.active_skill_hit(), skill, bulletConfig, globalConfigConsts->skill_configs());
    if (nullptr == skill || nullptr == bulletConfig) {
        return;
    }
    if (currChd.ch_state() != skill->bound_ch_state()) {
        // This shouldn't happen, but if it does, we don't proceed to set "selfLockVel"
        return;
    }
    if (currParalyzed) {
        return;
    }

    if (bulletConfig->delay_self_vel_to_active()) {
        const bool sustainThruActive = (globalPrimitiveConsts->magic_rdf_cnt_infinite() == bulletConfig->active_frames());
        if (sustainThruActive) {
            if (bulletConfig->startup_frames() > currChd.frames_in_ch_state()) {
                return;
            }
        } else {
            if (bulletConfig->startup_frames() != currChd.frames_in_ch_state()) {
                return;
            }
        }
    } else {
        if (0 != currChd.frames_in_ch_state()) {
            return;
        } 
    }

    int xfac = (0 < currChdFacing.GetX() ? 1 : -1);
    // A character standing on another character's body must not inherit that body's velocity: the victim's knockback
    // is not a moving platform, and adding it here would drag a self-locked character (e.g. a LeapSlam landing) along.
    const bool groundIsCharacter = isCharacterGroundUd(currChd.ground_ud());
    if (globalPrimitiveConsts->no_lock_vel() != bulletConfig->self_lock_vel_x()) {
        ioInputInducedMotion->velCOM.SetX(xfac * bulletConfig->self_lock_vel_x() + (groundIsCharacter ? 0.0f : currChd.ground_vel_x()));
    }
    if (globalPrimitiveConsts->no_lock_vel() != bulletConfig->self_lock_vel_y()) {
        if (0 <= bulletConfig->self_lock_vel_y() || nextEffInAir) {
            ioInputInducedMotion->velCOM.SetY(bulletConfig->self_lock_vel_y() + (groundIsCharacter ? 0.0f : currChd.ground_vel_y()));
        }
    }
}

/*
WallImpact/GroundImpact handover: the recovery is cut from the configured skill length to "CooldownFrames".
When the bullet's "ActiveFrames" is the infinite sentinel, timers that were armed to span it are re-anchored
to the new cooldown so they cover the post-impact recovery instead of lingering for the sentinel window
(finite "ActiveFrames" keep their existing handling):
- "frames_to_omit_soft_pushback" was armed from "Skill.recovery_frames" because the bullet sets
  "OmitSoftPushback"; set it to the new cooldown.
- "frames_invincible" was armed from "StartupInvincibleFrames"; when that was configured to the same infinite
  sentinel as "ActiveFrames" (Wolverine1Summon1's windup), set it to the new cooldown too. Subtracting the
  recovery shift would overshoot by StartupFrames + CooldownFrames and end invincibility before the cooldown.
*/
void BaseBattle::handoverImpactCooldown(CharacterDownsync* nextChd, const BulletConfig* activeBulletConfig) {
    const int newFramesToRecover = activeBulletConfig->cooldown_frames();
    nextChd->set_frames_to_recover(newFramesToRecover);
    if (globalPrimitiveConsts->magic_rdf_cnt_infinite() != activeBulletConfig->active_frames()) return;
    if (activeBulletConfig->omit_soft_pushback()) {
        nextChd->set_frames_to_omit_soft_pushback(newFramesToRecover);
    }
    if (activeBulletConfig->active_frames() == activeBulletConfig->startup_invincible_frames()) {
        nextChd->set_frames_invincible(newFramesToRecover);
    }
}

void BaseBattle::postStepSingleChdStateCorrection(const int currRdfId, const uint64_t udt, const uint64_t ud, const CH_COLLIDER_T* chCollider, const CharacterDownsync& currChd, const bool currIsFlying, CharacterDownsync* nextChd, const Quat nextChdQ, const Vec3 nextChdFacing, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, bool cvSupported, bool cvInAir, bool cvOnWall, bool currNotDashing, bool currEffInAir, bool oldNextNotDashing, bool oldNextEffInAir, bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const InputInducedMotion* inputInducedMotion, StepResult* stepResult) {
    // A gravity-omitting character (e.g. jump-holding-to-fly taking effect this tick) uses the in-air state transitions
    // even when support was still reported.
    cvInAir = (cvInAir || nextChd->omit_gravity());

    /*
    Claim-keyed slots are re-materialized here rather than in "elapse1RdfForChd": this runs per character AFTER the
    input phase, so a "skill_tree_state" change made this frame is already visible, and comparing the two masks means
    no resolved claim has to be remembered in the snapshot. A mask edit that leaves the claim alone costs nothing.
    */
    if (currChd.skill_tree_state() != nextChd->skill_tree_state()) {
        const uint64_t currState = currChd.skill_tree_state();
        const uint64_t nextState = nextChd->skill_tree_state();

        const int plainPatternB = static_cast<int>(EncodePatternForInitSkill(globalPrimitiveConsts->pattern_b(), false, false, false, false, false, false, false, false));
        if (claimKey(claimMaskForPattern(cc, plainPatternB), currState) != claimKey(claimMaskForPattern(cc, plainPatternB), nextState)) {
            // The claim changed: the old slot's ammo does not carry over, and the new one arrives empty with its
            // reload timer armed, so a switch costs a reload instead of granting one.
            ClearInventorySlot(nextChd->mutable_atk1_magazine());
            if (const InventorySlotConfig* newConfig = resolveAtk1MagazineConfig(cc, nextState)) {
                FillInventorySlotFromConfig(newConfig, nextChd->mutable_atk1_magazine());
                nextChd->mutable_atk1_magazine()->set_quota(0);
                nextChd->mutable_atk1_magazine()->set_frames_to_recover(newConfig->frames_to_recover());
            }
        }

        const int plainInventorySlotC = static_cast<int>(EncodePatternForInitSkill(globalPrimitiveConsts->pattern_inventory_slot_c(), false, false, false, false, false, false, false, false));
        if (claimKey(claimMaskForPattern(cc, plainInventorySlotC), currState) != claimKey(claimMaskForPattern(cc, plainInventorySlotC), nextState)) {
            ClearInventorySlot(nextChd->mutable_super_atk_gauge());
            if (const InventorySlotConfig* newConfig = resolveSuperAtkGaugeConfig(cc, nextState)) {
                FillInventorySlotFromConfig(newConfig, nextChd->mutable_super_atk_gauge());
                // A new gauge starts empty and has to be charged again on kills.
                nextChd->mutable_super_atk_gauge()->set_quota(0);
            }
        }

        /*
        A raised cap grants the difference immediately (an unlock takes effect in the same frame, mid-air included),
        a lowered cap clamps the remainder so no orphaned quota outlives a downgrade.
        */
        const int32_t oldAirJumpCap = static_cast<int32_t>(resolveAirJumpQuotaCap(cc, currState));
        const int32_t newAirJumpCap = static_cast<int32_t>(resolveAirJumpQuotaCap(cc, nextState));
        if (oldAirJumpCap != newAirJumpCap) {
            int32_t newRemaining = static_cast<int32_t>(nextChd->remaining_air_jump_quota());
            if (newAirJumpCap > oldAirJumpCap) newRemaining += (newAirJumpCap - oldAirJumpCap);
            if (newRemaining > newAirJumpCap) newRemaining = newAirJumpCap;
            if (0 > newRemaining) newRemaining = 0;
            nextChd->set_remaining_air_jump_quota(static_cast<uint32_t>(newRemaining));
        }

        const int32_t oldAirDashCap = static_cast<int32_t>(resolveAirDashQuotaCap(cc, currState));
        const int32_t newAirDashCap = static_cast<int32_t>(resolveAirDashQuotaCap(cc, nextState));
        if (oldAirDashCap != newAirDashCap) {
            int32_t newRemaining = static_cast<int32_t>(nextChd->remaining_air_dash_quota());
            if (newAirDashCap > oldAirDashCap) newRemaining += (newAirDashCap - oldAirDashCap);
            if (newRemaining > newAirDashCap) newRemaining = newAirDashCap;
            if (0 > newRemaining) newRemaining = 0;
            nextChd->set_remaining_air_dash_quota(static_cast<uint32_t>(newRemaining));
        }
    }

    CharacterState oldNextChState = nextChd->ch_state();

    uint32_t activeSkillId = currChd.active_skill_id();
    int activeSkillHit = currChd.active_skill_hit();
    const Skill* activeSkill = nullptr;
    const BulletConfig* activeBulletConfig = nullptr;
    FindBulletConfig(activeSkillId, activeSkillHit, activeSkill, activeBulletConfig, globalConfigConsts->skill_configs());
   
    const BuffConfig* activeSkillBuff = nullptr;
    if (nullptr != activeSkill && activeSkill->has_self_non_stock_buff()) {
        const BuffConfig& cand = activeSkill->self_non_stock_buff();
        if (globalPrimitiveConsts->terminating_buff_species_id() != cand.species_id()) {
            activeSkillBuff = &(cand);
        }
    }

    if (cvInAir) {
        if (!oldNextEffInAir) {
            switch (oldNextChState) {
            case Idle1:
            case CrouchIdle1:
            case CrouchWalking:
            case Def1:
            case Walking:
                if (Walking == oldNextChState) {
                    if (cc->omit_gravity()) {
                        // [WARNING] No need to distinguish in this case.
                        break;
                    } else if (nextChd->omit_gravity()) {
                        if (cc->has_in_air_walking_anim()) {
                            nextChd->set_ch_state(InAirWalking);
                        }
                        break;
                    }
                }
                if (Idle1 == oldNextChState) {
                    if (cc->omit_gravity()) {
                        return;
                    } else if (nextChd->omit_gravity()) {
                        auto defaultInAirIdleChState = cc->use_idle1_as_flying_idle() ? Idle1 : InAirWalking;
                        nextChd->set_ch_state(defaultInAirIdleChState);
                        break;
                    }
                }
                /*
                Only the continuation survives here: a jump is entered during startup and this block is unreachable on
                that tick, so what remains is whatever in-air variant "currChd" still carries.
                */
                if (InAirIdle1ByWallJump == currChd.ch_state()) {
                    nextChd->set_ch_state(InAirIdle1ByWallJump);
                } else if (InAirIdle1ByJump == currChd.ch_state()) {
                    nextChd->set_ch_state(InAirIdle1ByJump);
                } else if (InAirIdle2ByJump == currChd.ch_state()) {
                    nextChd->set_ch_state(InAirIdle2ByJump);
                } else {
                    nextChd->set_ch_state(InAirIdle1NoJump);
                }
                if (Def1 == oldNextChState) {
                    // [REMINDER] There's no "air-defense" by design
                    nextChd->set_remaining_def1_quota(0);
                }
                break;
            }
        }
    } else {
        // next frame NOT in air
        if (oldNextEffInAir && nonAttackingSet.count(oldNextChState) && !onWallSet.count(oldNextChState) && BlownUp1 != oldNextChState) {
            switch (oldNextChState) {
            case InAirIdle1NoJump:
            case InAirIdle2ByJump:
                if (0 != inputInducedMotion->forceCOM.GetX()) {
                    nextChd->set_ch_state(Walking);
                } else {
                    nextChd->set_ch_state(Idle1);
                }
                break;
            case InAirIdle1ByJump:
            case InAirIdle1ByWallJump:
                if (isJumpStartupJustEnded(currChd, nextChd, cc) || isInJumpStartup(*nextChd, cc)) {
                    // [WARNING] Don't change CharacterState in this special case!
                    break;
                }
                if (0 != inputInducedMotion->forceCOM.GetX()) {
                    nextChd->set_ch_state(Walking);
                } else {
                    nextChd->set_ch_state(Idle1);
                }
                break;
            case InAirIdle1BySlipJump:
                if (isCrouching(currChd.ch_state(), cc)) {
                    // An edge case, the character might be trying to slip jump on a non-slippable platform
                    nextChd->set_ch_state(currChd.ch_state());
                } else {
                    if (0 != inputInducedMotion->forceCOM.GetX()) {
                        nextChd->set_ch_state(Walking);
                    } else {
                        nextChd->set_ch_state(Idle1);
                    }
                }
                break;
            case LayDown1:
            case GetUp1:
            case Def1:
                // Not changing anything.
                break;
            case InAirWalking:
                nextChd->set_ch_state(Walking);
                break;
            default:
                if (0 != inputInducedMotion->forceCOM.GetX()) {
                    nextChd->set_ch_state(Walking);
                } else {
                    nextChd->set_ch_state(Idle1);
                }
                break;
            }
        }

        const CharacterState oldNextChStateLv2 = nextChd->ch_state();
        bool crouchingForcedOrCommanded = (inputInducedMotion->crouchForcedWhileSupported || (0 == inputInducedMotion->forceCOM.GetX() && 0 > inputInducedMotion->forceCOM.GetY()));
        if (cc->crouching_enabled() && crouchingForcedOrCommanded && !isCrouching(oldNextChStateLv2, cc)) {
            switch (oldNextChStateLv2) {
            case Idle1:
            case InAirIdle1ByJump:
            case InAirIdle2ByJump:
            case InAirIdle1NoJump:
            case InAirIdle1ByWallJump:
            case Walking:
            case GetUp1:
                nextChd->set_ch_state(CrouchIdle1);
                nextChd->set_vel_x(nextChd->ground_vel_x());
                nextChd->set_vel_y(nextChd->ground_vel_y());
                break;
            case Atked1:
                nextChd->set_ch_state(CrouchAtked1);
                nextChd->set_vel_x(nextChd->ground_vel_x());
                nextChd->set_vel_y(nextChd->ground_vel_y());
                break;
            case BlownUp1:
            case LayDown1:
            case Dying:
                break;
            default:
                break;
            }

        }
    }

    // Reset "FramesInChState" if "CharacterState" is changed
    if (nextChd->ch_state() != currChd.ch_state()) {
        nextChd->set_frames_in_ch_state(0);
    }
    if (lowerPartForwardTransitionSet.count(std::make_pair<CharacterState, CharacterState>(currChd.ch_state(), nextChd->ch_state()))) {
        nextChd->set_lower_part_rdf_cnt(currChd.frames_in_ch_state() + 1);
    } else if (lowerPartReverseTransitionSet.count(std::make_pair<CharacterState, CharacterState>(currChd.ch_state(), nextChd->ch_state()))) {
        nextChd->set_frames_in_ch_state(currChd.lower_part_rdf_cnt() + 1);
        nextChd->set_lower_part_rdf_cnt(globalPrimitiveConsts->terminating_lower_part_rdf_cnt());
    } else if (
              lowerPartInheritTransitionSet.count(std::make_pair<CharacterState, CharacterState>(currChd.ch_state(), nextChd->ch_state())) 
                || 
              (currChd.ch_state() == nextChd->ch_state() && walkingAtkSet.count(currChd.ch_state()))
              ) {
        // [REMINDER] Already handled by "elapse1RdfForChd".
    } else {
        nextChd->set_lower_part_rdf_cnt(globalPrimitiveConsts->terminating_lower_part_rdf_cnt());
    }

    // Remove any active skill if not attacking
    bool notDashing = BaseBattleCollisionFilter::chIsNotDashing(*nextChd);
    if (nonAttackingSet.count(nextChd->ch_state()) && notDashing) {
/*
#ifndef NDEBUG
        if (UDT_PLAYER == udt) {
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << " characterUd=" << ud << " setting hit_self_stun_frames 0 because original nextChdChState=" << nextChd->ch_state() << ", nextFc=" << nextChd->frames_in_ch_state();
            Debug::Log(oss.str(), DColor::Yellow);
        }
#endif
*/
        nextChd->set_hit_self_stun_frames(0);
        nextChd->set_active_skill_id(globalPrimitiveConsts->no_skill());
        nextChd->set_active_skill_hit(globalPrimitiveConsts->no_skill_hit());
    }

    if (atkedSet.count(nextChd->ch_state()) 
        && (globalPrimitiveConsts->magic_rdf_cnt_infinite() >> 1) < nextChd->frames_to_recover()
    ) {
        nextChd->set_ch_state(BlownUp1);
        if (nextChd->omit_gravity()) {
            if (cc->omit_gravity()) {
                nextChd->set_frames_to_recover(globalPrimitiveConsts->default_blownup_frames_for_flying());
            } else {
                nextChd->set_omit_gravity(false);
            }
        }
    }

    if (Def1 != nextChd->ch_state() && !cc->always_def1()) {
        nextChd->set_remaining_def1_quota(0);
    } else {
        if (Def1 != currChd.ch_state() && !cc->always_def1() && !atkedSet.count(currChd.ch_state())) {
            nextChd->set_damaged_hint_rdf_countdown(0); // Clean up for correctly animating "Def1Atked1"
            nextChd->set_damaged_elemental_attrs(0);
        }
    }

    if (cvInAir) {
        bool omitGravity = (currChd.omit_gravity() || cc->omit_gravity());
        if (!omitGravity && globalPrimitiveConsts->no_skill() != currChd.active_skill_id()) {
            if (nullptr != activeSkill) {
                omitGravity |= (nullptr != activeSkillBuff && activeSkillBuff->omit_gravity());
            }
        }
    }

    const bool nextGroundIsCharacter = isCharacterGroundUd(nextChd->ground_ud());
    const bool fallStopping = (0 != nextChd->ground_ud() && 0 == currChd.ground_ud());
    const bool wallStopping = (0 != nextChd->wall_ud() && 0 == currChd.wall_ud());
    // A ground-launched GroundImpact skill still has ground_ud set on its first startup frames and takeoff tick;
    // only ground contact after Active begins is a landing, otherwise the leap stamps straight into cooldown.
    // "elapse1RdfForBl" enters Active on "frames_in_bl_state > startup_frames", so equality is still the last
    // StartUp frame. Allowing equality here stamped the cooldown (and moved "frames_in_ch_state" past magic)
    // while a LeapSlam's hit1 was still StartUp; that hit then became Active with the one-shot guard already
    // consumed and stayed active after landing, re-hitting every bullet-immunity window. Requiring orig > 0
    // keeps the landing stamp strictly on/after the first Active frame.
    const int origGroundImpactFrames = (nullptr == activeBulletConfig ? -1 : nextChd->frames_in_ch_state() - activeBulletConfig->startup_frames());
    if (0 != nextChd->ground_ud() && nullptr != activeSkill && activeSkill->bound_ch_state() == nextChd->ch_state() && nullptr != activeBulletConfig && activeBulletConfig->ground_impact_melee_collision() && 0 < origGroundImpactFrames) {
        const int origFramesInActiveState = origGroundImpactFrames;
        auto shiftedRdfCnt = (activeBulletConfig->active_frames() - origFramesInActiveState);
        if (0 < shiftedRdfCnt) {
            // This block is executed ONCE ONLY per finishing. 
            nextChd->set_frames_in_ch_state(nextChd->frames_in_ch_state() + shiftedRdfCnt); // To play "cooldown" animation, this assignment is correct even for "MagicRdfCntInfinite == activeBulletConfig.ActiveFrames".
            handoverImpactCooldown(nextChd, activeBulletConfig);
            // Not sure if it's guaranteed that "true == fallStopping" here, but this recovery works in all cases.
            if (!nextGroundIsCharacter) {
                // Landing this ground-impact skill on a character's body must not refund either quota.
                nextChd->set_remaining_air_jump_quota(resolveAirJumpQuotaCap(cc, nextChd->skill_tree_state()));
                nextChd->set_remaining_air_dash_quota(resolveAirDashQuotaCap(cc, nextChd->skill_tree_state()));
            }
        }
        // [WARNING] Leave velocity handling to other code snippets.
    } else if (0 != nextChd->wall_ud() && nullptr != activeSkill && activeSkill->bound_ch_state() == nextChd->ch_state() && nullptr != activeBulletConfig && activeBulletConfig->wall_impact_melee_collision() && (0 <= (nextChd->frames_in_ch_state() - activeBulletConfig->startup_frames()))) {
        int origFramesInActiveState = (nextChd->frames_in_ch_state() - activeBulletConfig->startup_frames());
        int shiftedRdfCnt = (activeBulletConfig->active_frames() - origFramesInActiveState);
        if (0 < shiftedRdfCnt) {
            // This block is executed ONCE ONLY per finishing.
            nextChd->set_frames_in_ch_state(nextChd->frames_in_ch_state() + shiftedRdfCnt);
            handoverImpactCooldown(nextChd, activeBulletConfig);
        }
        if (0 > origFramesInActiveState) {
            nextChd->set_active_skill_id(globalPrimitiveConsts->no_skill());
            nextChd->set_active_skill_hit(globalPrimitiveConsts->no_skill_hit());
        }
        // [WARNING] Leave velocity handling to other code snippets.
    }

    if (fallStopping && !inJumpStartupOrJustEnded) {
/*
#ifndef NDEBUG
        std::ostringstream oss;
        switch (udt) {
        case UDT_PLAYER:
            auto joinIndex = getUDPayload(ud);
            if (1 == joinIndex) {
                
                oss << "@currRdfId=" << currRdfId << " player joinIndex=" << joinIndex << " at currPos=(" << currChd.x() <<  ", " << currChd.y() << "), ch_state=" << (int)currChd.ch_state() << ", vel=(" << currChd.vel_x() << ", " << currChd.vel_y() << ")" << " just landed; about to set nextVel=(" << nextChd->vel_x() << ", " << nextChd->vel_y() << "), nextPos=(" << nextChd->x() << ", " << nextChd->y() << ")";
                Debug::Log(oss.str(), DColor::Orange);
            }
        break;
        }
#endif
*/
        // A character's body is a supported foothold (landing/fall-stopping runs on it), not a quota-refill
        // surface: refilling there lets a player hop an enemy's head for unlimited air jumps/dashes.
        if (!nextGroundIsCharacter) {
            nextChd->set_remaining_air_jump_quota(resolveAirJumpQuotaCap(cc, nextChd->skill_tree_state()));
            nextChd->set_remaining_air_dash_quota(resolveAirDashQuotaCap(cc, nextChd->skill_tree_state()));
        }
        int effInertiaRdfCountdown = cc->fallstopping_inertia_rdf_count();
        if (0 >= effInertiaRdfCountdown) {
            effInertiaRdfCountdown = 8;
        }
        nextChd->set_fallstopping_rdf_countdown(effInertiaRdfCountdown);
    } else if (onWallSet.count(nextChd->ch_state()) && !onWallSet.count(currChd.ch_state())) {
        nextChd->set_remaining_air_jump_quota(resolveAirJumpQuotaCap(cc, nextChd->skill_tree_state()));
        nextChd->set_remaining_air_dash_quota(resolveAirDashQuotaCap(cc, nextChd->skill_tree_state()));
    }

    if (cc->anti_gravity_when_idle() && currIsFlying && InAirIdle1NoJump == nextChd->ch_state() && 0 != nextChd->vel_x()) {
        nextChd->set_vel_x(0);
    }

    if (0 < nextChd->def1_broken_rdf_countdown()) {
        bool stillInBrokenStun = atkedSet.count(nextChd->ch_state()); // [REMINDER] Intentionally excluding "BlownUp1"
        if (!stillInBrokenStun) {
            nextChd->set_def1_broken_rdf_countdown(0);
            if (cc->always_def1()) {
                nextChd->set_remaining_def1_quota(cc->default_def1_quota());
            }
            /*
            A death is a clean slate for the per-life resources, so the air quotas come back at their claim-keyed caps
            exactly the way a terrain landing refills them. "FillInventoryFromConfig" below only clamps them down, so
            without this a character that died with its air jump spent would revive without one.
            */
            nextChd->set_remaining_air_jump_quota(resolveAirJumpQuotaCap(cc, nextChd->skill_tree_state()));
            nextChd->set_remaining_air_dash_quota(resolveAirDashQuotaCap(cc, nextChd->skill_tree_state()));
        }
    }


    calcAimingRay(udt, ud, *nextChd, nextChdFacing, chCollider->GetBodyID(), stepResult);
#ifndef NDEBUG
    /*
    if (UDT_TRAP == nextChd->ground_ud()) {
        std::ostringstream oss1;
        oss1 << "@currRdfId=" << currRdfId << ", postStepSingleChdStateCorrection/ud=" << ud << ", set nextVel=(" << nextChd->vel_x() << "," << nextChd->vel_y() << "), groundVel=(" << nextChd->ground_vel_x() << "," << nextChd->ground_vel_y() << "), nextCs = " << nextChd->ch_state() << " and nextFc = " << nextChd->frames_in_ch_state() << "; while oldNextCs = " << oldNextChState << ", oldNextEffInAir = " << oldNextEffInAir << ", cvInAir = " << cvInAir << ", currGroundUd = " << currChd.ground_ud() << ", nextGroundUd = " << nextChd->ground_ud();
        Debug::Log(oss1.str(), DColor::Orange);
    }
    */
    /*
    if (InAirIdle1BySlipJump == oldNextChState) {
        std::ostringstream oss1;
        oss1 << "@currRdfId=" << currRdfId << ", postStepSingleChdStateCorrection/ud=" << ud << ", set nextVel=(" << nextChd->vel_x() << "," << nextChd->vel_y() << "), nextCs=" << nextChd->ch_state() << " and nextFc=" << nextChd->frames_in_ch_state() << "; while oldNextCs=" << oldNextChState << ", oldNextEffInAir=" << oldNextEffInAir << ", cvInAir=" << cvInAir << ", currGroundUd=" << currChd.ground_ud() << ", nextGroundUd=" << nextChd->ground_ud();
        Debug::Log(oss1.str(), DColor::Orange);
    }
    */
    /*
    if (Atk7 == nextChd->ch_state() ) {
        std::ostringstream oss1;
        oss1 << "@currRdfId=" << currRdfId << ", postStepSingleChdStateCorrection/set nextChd ch_state=" << nextChd->ch_state() << " and frames_in_ch_state=" << nextChd->frames_in_ch_state() << "; while vel=(" << nextChd->vel_x() << ", " << nextChd->vel_y() << "), currChState=" << currChd.ch_state() << ", currFramesInChState=" << currChd.frames_in_ch_state();
        Debug::Log(oss1.str(), DColor::Orange);
    }

    if (Atk1 == oldNextChState || WalkingAtk1 == oldNextChState || InAirAtk1 == oldNextChState) {
        if (oldNextChState != nextChd->ch_state()) {
            std::ostringstream oss1;
            oss1 << "@currRdfId=" << currRdfId << ", postStepSingleChdStateCorrection/set nextChd ch_state=" << nextChd->ch_state() << " and frames_in_ch_state=" << nextChd->frames_in_ch_state() << "; while oldNextChState=" << oldNextChState;
            Debug::Log(oss1.str(), DColor::Orange);
        }
    }

    if (OnWallAtk1 == nextChd->ch_state() || OnWallIdle1 == nextChd->ch_state()) {
        std::ostringstream oss1;
        oss1 << "@currRdfId=" << currRdfId << ", postStepSingleChdStateCorrection/set nextChd ch_state=" << nextChd->ch_state() << " and frames_in_ch_state=" << nextChd->frames_in_ch_state() << "; while currChState=" << currChd.ch_state() << ", currFramesInChState=" << currChd.frames_in_ch_state() << ", oldNextChState=" << oldNextChState << "; cvSupported=" << cvSupported << ", cvInAir=" << cvInAir << ", cvOnWall=" << cvOnWall << ", currNotDashing=" << currNotDashing << ", currEffInAir=" << currEffInAir << ", oldNextNotDashing=" << oldNextNotDashing << ", oldNextEffInAir=" << oldNextEffInAir << ", inJumpStartupOrJustEnded=" << inJumpStartupOrJustEnded << ", cvGroundState=" << CharacterBase::sToString(cvGroundState);
        Debug::Log(oss1.str(), DColor::Orange);
    }
    
    if (globalPrimitiveConsts->ch_species().wolverine1() == nextChd->species_id()) {
        switch (nextChd->ch_state()) {
        case Walking:
        case Atked1:
            std::ostringstream oss1;
            oss1 << "@currRdfId=" << currRdfId << ", postStepSingleChdStateCorrection/set nextChState=" << nextChd->ch_state() << " and nextFramesInChState=" << nextChd->frames_in_ch_state() << "; while oldNextChState=" << oldNextChState << ", currChState=" << currChd.ch_state() << ", currFramesInChState=" << currChd.frames_in_ch_state();
            Debug::Log(oss1.str(), DColor::Orange);
            break;
        }
    }
    */
#endif // !NDEBUG
}

void BaseBattle::leftShiftDeadNpcs(const int currRdfId, RenderFrame* nextRdf) {
    int aliveI = 0, candI = 0;
    auto& characterConfigs = globalConfigConsts->character_configs();
    auto& triggerConfigs = globalConfigConsts->trigger_configs();
    int mNextRdfNpcCountVal = mNextRdfNpcCount.load();

    while (candI < mNextRdfNpcCountVal) {
        const NpcCharacterDownsync* candidate = &(nextRdf->npcs(candI));
        if (globalPrimitiveConsts->terminating_character_id() == candidate->id()) break;
        const CharacterDownsync* chd = &(candidate->chd());
        const CharacterConfig& candidateConfig = characterConfigs.at(chd->species_id());

        while (candI < mNextRdfNpcCountVal && globalPrimitiveConsts->terminating_character_id() != candidate->id() && isNpcDeadToDisappear(chd)) {
            
            if (globalPrimitiveConsts->terminating_trigger_id() != candidate->publishing_to_trigger_id_upon_exhausted()) {
                uint64_t triggerUd = calcPublishingToTriggerUd(*candidate);
                Trigger* targetTriggerInNextFrame = transientUdToNextTrigger[triggerUd];
                const TriggerConfig& targetTriggerConfig = triggerConfigs.at(targetTriggerInNextFrame->trt());
                if (0 == chd->last_damaged_by_ud() && globalPrimitiveConsts->terminating_bullet_team_id() == chd->last_damaged_by_bullet_team_id()) {
                    if (1 == playersCnt) {
                        publishToTrigger(currRdfId, candidate->publishing_mask_upon_exhausted(), 1, 1, targetTriggerInNextFrame, targetTriggerConfig);
#ifndef NDEBUG
                        std::ostringstream oss;
                        oss << "@currRdfId=" << currRdfId << ", leftShiftDeadNpcs/#1, NPC id=" << candidate->id() << " is dead with hp=" << chd->hp() << ", published mask=" << candidate->publishing_mask_upon_exhausted() << " to receivingTriggerId=" << targetTriggerInNextFrame->id();
                        Debug::Log(oss.str(), DColor::Orange);
#endif
                    } else {
                        publishToTrigger(currRdfId, candidate->publishing_mask_upon_exhausted(), chd->last_damaged_by_ud(), chd->last_damaged_by_bullet_team_id(), targetTriggerInNextFrame, targetTriggerConfig);
#ifndef NDEBUG
                        std::ostringstream oss;
                        oss << "@currRdfId=" << currRdfId << ", leftShiftDeadNpcs/#2, offenderUd=" << chd->last_damaged_by_ud() << " published mask=" << candidate->publishing_mask_upon_exhausted() << " to receivingTriggerId=" << targetTriggerInNextFrame->id();
                        Debug::Log(oss.str(), DColor::Orange);
#endif
                    }
                } else {
                    publishToTrigger(currRdfId, candidate->publishing_mask_upon_exhausted(), chd->last_damaged_by_ud(), chd->last_damaged_by_bullet_team_id(), targetTriggerInNextFrame, targetTriggerConfig);
#ifndef NDEBUG
                    std::ostringstream oss;
                    oss << "@currRdfId=" << currRdfId << ", leftShiftDeadNpcs/#3, offenderUd=" << chd->last_damaged_by_ud() << " published mask=" << candidate->publishing_mask_upon_exhausted() << " to receivingTriggerId=" << targetTriggerInNextFrame->id();
                    Debug::Log(oss.str(), DColor::Orange);
#endif
                }
            }
            candI++;
            if (candI >= mNextRdfNpcCountVal) break;
            candidate = &(nextRdf->npcs(candI));
            chd = &(candidate->chd());
        }

        if (candI >= mNextRdfNpcCountVal || globalPrimitiveConsts->terminating_character_id() == nextRdf->npcs(candI).id()) {
            break;
        }

        if (candI != aliveI) {
            const NpcCharacterDownsync& src = nextRdf->npcs(candI);
            NpcCharacterDownsync* dst = nextRdf->mutable_npcs(aliveI);
            CopyNpcChd(&src, dst);
        }

        candI++;
        aliveI++;
    }
    if (aliveI < nextRdf->npcs_size()) {
        auto terminatingCand = nextRdf->mutable_npcs(aliveI);
        terminatingCand->set_id(globalPrimitiveConsts->terminating_character_id());
    }

    mNextRdfNpcCount = aliveI;
}

void BaseBattle::calcFallenDeath(const RenderFrame* currRdf, RenderFrame* nextRdf) {
    auto& chConfigs = globalConfigConsts->character_configs();

    int currRdfId = currRdf->id();
    for (int i = 0; i < nextRdf->players_size(); i++) {
        if (i >= currRdf->players_size()) break;
        const PlayerCharacterDownsync& currPlayer = currRdf->players(i);
        auto nextPlayer = nextRdf->mutable_players(i);
        auto chd = nextPlayer->mutable_chd();
        auto chConfig = chConfigs.at(chd->species_id());
        float chTop = chd->y() + 2*chConfig.capsule_half_height();
        if (fallenDeathHeight > chTop && Dying != chd->ch_state()) {
            if (transitToDying(currRdfId, currPlayer, true, nextPlayer)) {
                nextPlayer->set_beaten_cnt(nextPlayer->beaten_cnt() + 1);
                creditKillerOf(*chd, calcUserData(currPlayer));
            }
        }
    }

    for (int i = 0; i < nextRdf->npc_count(); i++) {
        const NpcCharacterDownsync& currNpc = currRdf->npcs(i);
        if (globalPrimitiveConsts->terminating_character_id() == currNpc.id()) break;
        auto nextNpc = nextRdf->mutable_npcs(i);
        auto chd = nextNpc->mutable_chd();
        const CharacterConfig& chConfig = chConfigs.at(chd->species_id());
        float chTop = chd->y() + 2 * chConfig.capsule_half_height();
        if (fallenDeathHeight > chTop && Dying != chd->ch_state()) {
            if (transitToDying(currRdfId, currNpc, true, nextNpc)) {
                creditKillerOf(*chd, calcUserData(currNpc));
            }
        }
    }

    for (int i = 0; i < nextRdf->pickable_count(); i++) {
        auto nextPickable = nextRdf->mutable_pickables(i);
        if (globalPrimitiveConsts->terminating_pickable_id() == nextPickable->id()) break;
        auto pickableTop = nextPickable->y() + globalPrimitiveConsts->default_pickable_hurtbox_half_size_y();
        if (fallenDeathHeight > pickableTop && PickableState::PIdle == nextPickable->pk_state()) {
            nextPickable->set_pk_state(PickableState::PDisappearing);
            nextPickable->set_frames_in_pk_state(0);
            nextPickable->set_remaining_lifetime_rdf_count(globalPrimitiveConsts->default_pickable_disappearing_anim_frames());
        }
    }
}

bool BaseBattle::isBulletAlive(const Bullet* bullet, const BulletConfig* bc, const int currRdfId) const {
    if (BulletState::Vanishing == bullet->bl_state()) {
        return bullet->frames_in_bl_state() < bc->vanishing_anim_rdf_cnt();
    }
    if (BulletState::Hit == bullet->bl_state()) {
        return bullet->frames_in_bl_state() < bc->hit_anim_rdf_cnt();
    }
    uint64_t offenderUd = bullet->offender_ud();
    uint64_t offenderUdt = getUDT(offenderUd);
    bool res = true;
    bool isOffenderUdtCharacter = (UDT_PLAYER == offenderUdt || UDT_NPC == offenderUdt);
    if (isOffenderUdtCharacter) {
        CharacterDownsync* nextOffenderChd = mutableNextChdFromUd(offenderUdt, offenderUd);
        if (BulletState::StartUp == bullet->bl_state() && isOffenderUdtCharacter) {
            if (nullptr == nextOffenderChd) {
                return false; // The offender might've been dead
            }
            if (atkedSet.count(nextOffenderChd->ch_state()) || noOpSet.count(nextOffenderChd->ch_state())) {
                return false; // The bullet should be no longer active
            }
        }
        res = (currRdfId < bullet->originated_render_frame_id() + bc->startup_frames() + bc->active_frames() + bc->cooldown_frames());
    } else {
        if (TerrainMelee == bc->b_type()) {
            if (UDT_TRAP == offenderUdt) {
                auto itNextTrap = transientUdToNextTrap.find(offenderUd);
                if (itNextTrap == transientUdToNextTrap.end()) {
                    return false;
                } 
                Trap* nextOffenderTp = itNextTrap->second;
                if (!terrainSpikeAllowedTrapStateSet.count(nextOffenderTp->trap_state())) {
                    return false;
                } 
                if (globalPrimitiveConsts->magic_rdf_cnt_infinite() != bc->active_frames()) {
                    res = (currRdfId < bullet->originated_render_frame_id() + bc->startup_frames() + bc->active_frames() + bc->cooldown_frames());
                }
            }
        }
    }
/*
#ifndef  NDEBUG
    if (false == res && BulletType::MechanicalBouncerSpherical == bc->b_type()) {
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << ", bulletId=" << bullet->id() << " is no longer alive with bl_state=" << bullet->bl_state() << ", frames_in_bl_state=" << bullet->frames_in_bl_state() << ".";
        Debug::Log(oss.str(), DColor::Orange);
     } 
#endif // ! NDEBUG
*/
    return res;
}

void BaseBattle::leftShiftDeadBullets(const int currRdfId, RenderFrame* nextRdf) {
    int aliveI = 0, candI = 0;
    int mNextRdfBulletCountVal = mNextRdfBulletCount.load();
    while (candI < mNextRdfBulletCountVal) {
        const Bullet* candidate = &(nextRdf->bullets(candI));
        if (globalPrimitiveConsts->terminating_bullet_id() == candidate->id()) {
            break;
        }
        uint32_t skillId = candidate->skill_id();
        int skillHit = candidate->active_skill_hit();
        const Skill* skillConfig = nullptr;
        const BulletConfig* bulletConfig = nullptr;
        FindBulletConfig(skillId, skillHit, skillConfig, bulletConfig, globalConfigConsts->skill_configs());

        while (candI < mNextRdfBulletCountVal && globalPrimitiveConsts->terminating_bullet_id() != candidate->id() && !isBulletAlive(candidate, bulletConfig, currRdfId)) {
/*
#ifndef NDEBUG
            if (BulletType::MechanicalBouncerSpherical == bulletConfig->b_type()) {
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", MechanicalBouncerSpherical bullet with bulletId=" << candidate->id() << ", pos=(" << candidate->x() << ", " << candidate->y() << ", " << candidate->z() << "), vel=(" << candidate->vel_x() << ", " << candidate->vel_y() << ", " << candidate->vel_z() << ") is dead at bl_state=" << (int) candidate->bl_state() << ", frames_in_bl_state=" << candidate->frames_in_bl_state();
                Debug::Log(oss.str(), DColor::Orange);
            }
#endif

#ifndef NDEBUG
            if (BulletType::TerrainMelee == bulletConfig->b_type()) {
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", TerrainMelee bullet with bulletId=" << candidate->id() << ", pos=(" << candidate->x() << ", " << candidate->y() << ", " << candidate->z() << "), vel=(" << candidate->vel_x() << ", " << candidate->vel_y() << ", " << candidate->vel_z() << ") is dead at bl_state=" << (int)candidate->bl_state() << ", frames_in_bl_state=" << candidate->frames_in_bl_state();
                Debug::Log(oss.str(), DColor::Orange);
            }
#endif
*/
            candI++;
            if (candI >= mNextRdfBulletCountVal) break;
            candidate = &(nextRdf->bullets(candI));
            skillId = candidate->skill_id();
            skillHit = candidate->active_skill_hit();
            FindBulletConfig(skillId, skillHit, skillConfig, bulletConfig, globalConfigConsts->skill_configs());
        }

        if (candI >= mNextRdfBulletCountVal || globalPrimitiveConsts->terminating_bullet_id() == nextRdf->bullets(candI).id()) {
            break;
        }

        if (candI != aliveI) {
            auto src = nextRdf->bullets(candI);
            Bullet* dst = nextRdf->mutable_bullets(aliveI);
            CopyBullet(&src, dst);
        }

        candI++;
        aliveI++;
    }
    if (aliveI < nextRdf->bullets_size()) {
        auto* terminatingCand = nextRdf->mutable_bullets(aliveI);
        ClearBullet(terminatingCand);
    }
    mNextRdfBulletCount = aliveI;
}

void BaseBattle::leftShiftDeadPickables(const int currRdfId, RenderFrame* nextRdf) {
    int aliveI = 0, candI = 0;
    int mNextRdfPickableCountVal = mNextRdfPickableCount.load();
    while (candI < mNextRdfPickableCountVal) {
        const Pickable* cand = &(nextRdf->pickables(candI));
        if (globalPrimitiveConsts->terminating_pickable_id() == cand->id()) {
            break;
        }
        while (candI < mNextRdfPickableCountVal && globalPrimitiveConsts->terminating_pickable_id() != cand->id() && !isPickableAlive(cand, currRdfId)) {
            candI++;
            if (candI >= mNextRdfPickableCountVal) break;
            cand = &(nextRdf->pickables(candI));
        }

        if (candI >= mNextRdfPickableCountVal || globalPrimitiveConsts->terminating_pickable_id() == nextRdf->pickables(candI).id()) {
            break;
        }

        if (candI != aliveI) {
            const Pickable& src = nextRdf->pickables(candI);
            Pickable* dst = nextRdf->mutable_pickables(aliveI);
            CopyPickable(&src, dst);
        }

        candI++;
        aliveI++;
    }
    if (aliveI < nextRdf->pickables_size()) {
        auto* terminatingCand = nextRdf->mutable_pickables(aliveI);
        ClearPickable(terminatingCand);
    }
#ifndef NDEBUG
    if (mNextRdfPickableCountVal != aliveI) {
        std::ostringstream oss;
        oss << "leftShiftDeadPickables/@currRdfId=" << currRdfId << ", changing mNextRdfPickableCount from " << mNextRdfPickableCountVal << " to " << aliveI << std::endl;
        Debug::Log(oss.str(), DColor::Yellow);
    }
#endif // !NDEBUG
    mNextRdfPickableCount = aliveI;
}

void BaseBattle::leftShiftDeadDynamicTraps(const int currRdfId, RenderFrame* nextRdf) {
    int aliveI = 0, candI = 0;
    int mNextRdfDynamicTrapCountVal = mNextRdfDynamicTrapCount.load();
    auto isFallenSpawnedTrap = [&](const Trap* tp) {
        const uint32_t tpt = tp->tpt();
        return (globalPrimitiveConsts->tpts().brick() == tpt || globalPrimitiveConsts->tpts().powder_bucket() == tpt)
            && tp->y() < -10.0f;
    };
    while (candI < mNextRdfDynamicTrapCountVal) {
        const Trap* cand = &(nextRdf->dynamic_traps(candI));
        if (globalPrimitiveConsts->terminating_trap_id() == cand->id()) {
            break;
        }
        while (candI < mNextRdfDynamicTrapCountVal && globalPrimitiveConsts->terminating_trap_id() != cand->id() && (!isTrapAlive(cand, currRdfId) || isFallenSpawnedTrap(cand))) {
            candI++;
            if (candI >= mNextRdfDynamicTrapCountVal) break;
            cand = &(nextRdf->dynamic_traps(candI));
        }

        if (candI >= mNextRdfDynamicTrapCountVal || globalPrimitiveConsts->terminating_trap_id() == nextRdf->dynamic_traps(candI).id()) {
            break;
        }

        if (candI != aliveI) {
            const Trap& src = nextRdf->dynamic_traps(candI);
            Trap* dst = nextRdf->mutable_dynamic_traps(aliveI);
            CopyTrap(&src, dst);
        }

        candI++;
        aliveI++;
    }
    if (aliveI < nextRdf->dynamic_traps_size()) {
        auto* terminatingCand = nextRdf->mutable_dynamic_traps(aliveI);
        ClearDynamicTrap(terminatingCand);
    }
    mNextRdfDynamicTrapCount = aliveI;
}

void BaseBattle::leftShiftDeadTriggers(const int currRdfId, RenderFrame* nextRdf) {
    int aliveI = 0, candI = 0;
    int mNextRdfTriggerCountVal = mNextRdfTriggerCount.load();
    while (candI < mNextRdfTriggerCountVal) {
        const Trigger* cand = &(nextRdf->triggers(candI));
        if (globalPrimitiveConsts->terminating_trigger_id() == cand->id()) {
            break;
        }
        while (candI < mNextRdfTriggerCountVal && globalPrimitiveConsts->terminating_trigger_id() != cand->id() && !isTriggerAlive(cand, currRdfId)) {
            candI++;
            if (candI >= mNextRdfTriggerCountVal) break;
            cand = &(nextRdf->triggers(candI));
        }

        if (candI >= mNextRdfTriggerCountVal || globalPrimitiveConsts->terminating_trigger_id() == nextRdf->triggers(candI).id()) {
            break;
        }

        if (candI != aliveI) {
            const Trigger& src = nextRdf->triggers(candI);
            Trigger* dst = nextRdf->mutable_triggers(aliveI);
            CopyTrigger(&src, dst);
        }

        candI++;
        aliveI++;
    }
    if (aliveI < nextRdf->triggers_size()) {
        auto* terminatingCand = nextRdf->mutable_triggers(aliveI);
        ClearTrigger(terminatingCand);
    }
    mNextRdfTriggerCount = aliveI;
}

void BaseBattle::leftShiftDeadBuffs(const int currRdfId, CharacterDownsync* nextChd) {
    int aliveI = 0, candI = 0;
    while (candI < nextChd->buff_count()) {
        const Buff* cand = &(nextChd->buff_list(candI));
        if (globalPrimitiveConsts->terminating_buff_species_id() == cand->species_id()) {
            break;
        }

        while (globalPrimitiveConsts->terminating_buff_species_id() != cand->species_id() && 0 >= cand->stock()) {
            candI++;
            if (candI >= nextChd->buff_count()) break;
            cand = &(nextChd->buff_list(candI));
        }

        if (candI >= nextChd->buff_count() || globalPrimitiveConsts->terminating_buff_species_id() == nextChd->buff_list(candI).species_id()) {
            break;
        }

        if (candI != aliveI) {
            const Buff& src = nextChd->buff_list(candI);
            Buff* dst = nextChd->mutable_buff_list(aliveI);
            dst->CopyFrom(src); // Cheap because all fields of "Buff" are primitive types
        }

        candI++;
        aliveI++;
    }

    if (aliveI < nextChd->buff_list_size()) {
        auto* terminatingCand = nextChd->mutable_buff_list(aliveI);
        ClearBuff(terminatingCand);
    }
    
    nextChd->set_buff_count(aliveI);
}

void BaseBattle::leftShiftDeadDebuffs(const int currRdfId, CharacterDownsync* nextChd) {
    int aliveI = 0, candI = 0;
    while (candI < nextChd->debuff_count()) {
        const Debuff* cand = &(nextChd->debuff_list(candI));
        if (globalPrimitiveConsts->terminating_debuff_species_id() == cand->species_id()) {
            break;
        }

        while (globalPrimitiveConsts->terminating_debuff_species_id() != cand->species_id() && 0 >= cand->stock()) {
            candI++;
            if (candI >= nextChd->debuff_count()) break;
            cand = &(nextChd->debuff_list(candI));
        }

        if (candI >= nextChd->debuff_count() || globalPrimitiveConsts->terminating_debuff_species_id() == nextChd->debuff_list(candI).species_id()) {
            break;
        }

        if (candI != aliveI) {
            const Debuff& src = nextChd->debuff_list(candI);
            Debuff* dst = nextChd->mutable_debuff_list(aliveI);
            dst->CopyFrom(src); // Cheap because all fields of "Debuff" are primitive types
        }

        candI++;
        aliveI++;
    }

    if (aliveI < nextChd->debuff_list_size()) {
        auto* terminatingCand = nextChd->mutable_debuff_list(aliveI);
        ClearDebuff(terminatingCand);
    }

    nextChd->set_debuff_count(aliveI);
}

void BaseBattle::ClearChd(CharacterDownsync* chd) {
    // [WARNING] Recursively clear "RepeatedPtrField<>" members, would NOT free memory immediately to save CPU time REGARDLESS OF whether or not pb-arena is used. 
    ClearBuffList(chd);
    ClearDebuffList(chd);
    ClearInventory(chd);
    ClearBulletImmuneRecords(chd);
    
    chd->set_kk_count(0);

    chd->set_x(0);
    chd->set_y(0);
    chd->set_z(0);

    chd->set_q_x(0);
    chd->set_q_y(0);
    chd->set_q_z(0);
    chd->set_q_w(1);

    chd->set_vel_x(0);
    chd->set_vel_y(0);
    chd->set_vel_z(0);

    chd->set_ground_vel_x(0);
    chd->set_ground_vel_y(0);
    chd->set_ground_vel_z(0);

    chd->set_ground_norm_x(0);
    chd->set_ground_norm_y(0);
    chd->set_ground_norm_z(0);

    chd->set_aiming_q_x(0);
    chd->set_aiming_q_y(0);
    chd->set_aiming_q_z(0);
    chd->set_aiming_q_w(1);

    chd->set_walkstopping_rdf_countdown(0);
    chd->set_fallstopping_rdf_countdown(0);
    chd->set_hit_self_stun_frames(0);

    chd->set_omit_gravity(false);

    chd->set_species_id(globalPrimitiveConsts->ch_species().none());

    chd->set_ground_ud(0);

    chd->set_wall_ud(0);

    chd->set_crouch_forcer_ud(0);

    chd->set_frames_to_recover(0);

    chd->set_new_birth_rdf_countdown(0);

    chd->set_def1_broken_rdf_countdown(0);

    chd->set_frames_invincible(0);

    chd->set_frames_to_omit_soft_pushback(0);

    chd->set_bullet_team_id(globalPrimitiveConsts->terminating_bullet_team_id());
    chd->set_remaining_air_jump_quota(0);
    chd->set_remaining_air_dash_quota(0);

    chd->set_damaged_hint_rdf_countdown(0);
    chd->set_damaged_elemental_attrs(0);

    chd->set_remaining_def1_quota(0);

    chd->set_combo_hit_cnt(0);
    chd->set_combo_frames_remained(0);

    chd->set_last_damaged_by_ud(0);
    chd->set_last_damaged_by_bullet_team_id(globalPrimitiveConsts->terminating_bullet_team_id());
    
    chd->set_active_skill_id(globalPrimitiveConsts->no_skill());
    chd->set_active_skill_hit(globalPrimitiveConsts->no_skill_hit());

    chd->set_btn_a_holding_rdf_cnt(0);
    chd->set_btn_b_holding_rdf_cnt(0);
    chd->set_btn_c_holding_rdf_cnt(0);
    chd->set_btn_d_holding_rdf_cnt(0);
    chd->set_btn_e_holding_rdf_cnt(0);
    chd->set_btn_f_holding_rdf_cnt(0);
    chd->set_btn_l_holding_rdf_cnt(0);
    chd->set_btn_r_holding_rdf_cnt(0);

    chd->set_parry_prep_rdf_cnt_down(0);
    chd->set_mp_regen_rdf_countdown(0);

    chd->set_flying_rdf_countdown(0);

    chd->set_locking_on_ud(0);

    chd->set_ch_collision_team_id(globalPrimitiveConsts->terminating_bullet_team_id());
    chd->set_speed(0);

    chd->set_hp(0);
    chd->set_mp(0);

    chd->set_ch_state(CharacterState::Idle1);
    chd->set_frames_in_ch_state(0);   
    chd->set_lower_part_rdf_cnt(0);

    chd->set_skill_tree_state(0);
    chd->set_attr_powerup_state(0);
}

void BaseBattle::ClearNpcChd(NpcCharacterDownsync* npc) {
    npc->set_id(globalPrimitiveConsts->terminating_character_id());

    npc->set_activated_rdf_id(globalPrimitiveConsts->terminating_render_frame_id());
    npc->set_cached_cue_cmd(0);

    npc->set_goal_as_npc(NpcGoal::NIdle);
    npc->set_last_fled_rdf_id(globalPrimitiveConsts->terminating_render_frame_id());
    npc->set_last_lock_changed_rdf_id(globalPrimitiveConsts->terminating_render_frame_id());

    npc->set_publishing_mask_upon_exhausted(0); 
    npc->set_publishing_to_trigger_id_upon_exhausted(globalPrimitiveConsts->terminating_trigger_id());

    npc->set_subscribes_to_trigger_id(globalPrimitiveConsts->terminating_trigger_id()); 

    npc->set_to_revenge_ud(0);
    npc->set_revenge_rdf_countdown(0);

    npc->set_captured_by_patrol_cue(0);
    npc->set_frames_in_patrol_cue(0);

    npc->set_is_main_tower_of_team(false);
    npc->set_waiving_patrol_cue_id(0);

    ClearChd(npc->mutable_chd());
}

void BaseBattle::ensureResolvedDropOptions() {
    if (resolvedDropOptionsReady) return;
    resolvedDropBySpecies.clear();
    resolvedDropByUd.clear();
    if (nullptr == globalConfigConsts) {
        // Leave the tables empty: "calcDeterministicExhaustedDropPkt" then always answers "pkts().none()".
        resolvedDropOptionsReady = true;
        return;
    }

    const uint32_t nonePkt = globalPrimitiveConsts->pkts().none();
    const auto& characterConfigs = globalConfigConsts->character_configs();
    const auto* perSpeciesOverride = (nullptr == battleSpecificConfig ? nullptr : &battleSpecificConfig->per_species_drop_options_override());

    /*
    Builds one table per list. Index 0 is always the "None" candidate (summing every authored "none" entry into
    it), so callers only need "0 == idx" to mean "drops nothing". The rest keep their AUTHORED order -- entries
    are appended as read, never sorted -- and each carries the running weight sum, so a zero weight lands on the
    same bound as its predecessor and can never be drawn.
    */
    auto buildTable = [&](const google::protobuf::RepeatedPtrField<DropOption>& entries) {
        uint32_t noneWeight = 0;
        for (const auto& entry : entries) {
            if (nonePkt == entry.pickup_type()) noneWeight += entry.weight();
        }

        ResolvedDropTable table;
        table.reserve(entries.size() + 1);
        table.push_back({ nonePkt, noneWeight });
        uint32_t running = noneWeight;
        for (const auto& entry : entries) {
            if (nonePkt == entry.pickup_type()) continue;
            running += entry.weight();
            table.push_back({ entry.pickup_type(), running });
        }
        // "running" is now the table total; with no weight anywhere nothing can be drawn, so do not store it.
        if (0 == running) return ResolvedDropTable();
        return table;
    };

    for (const auto& pair : characterConfigs) {
        const uint32_t speciesId = pair.first;
        // The level's per-species override replaces the species' authored list WHOLESALE.
        const DropOptionList* chosenList = nullptr;
        if (nullptr != perSpeciesOverride) {
            auto overrideIt = perSpeciesOverride->find(speciesId);
            if (perSpeciesOverride->end() != overrideIt) chosenList = &(overrideIt->second);
        }
        if (nullptr == chosenList) chosenList = &(pair.second.drop_options());
        ResolvedDropTable table = buildTable(chosenList->entries());
        if (!table.empty()) resolvedDropBySpecies[speciesId] = std::move(table);
    }

    /*
    Per-character overrides are keyed by "ud" (see "characterOverrides"), which is what lets one map-placed NPC
    have its own drop list without any per-NPC rdf field. A species reached only by the map (no
    "CharacterConfig" entry) still gets its table, so a level can configure a species the base config omits.
    */
    if (nullptr != perSpeciesOverride) {
        for (const auto& pair : *perSpeciesOverride) {
            if (resolvedDropBySpecies.end() != resolvedDropBySpecies.find(pair.first)) continue;
            ResolvedDropTable table = buildTable(pair.second.entries());
            if (!table.empty()) resolvedDropBySpecies[pair.first] = std::move(table);
        }
    }
    if (nullptr != characterOverrides) {
        for (const auto& pair : *characterOverrides) {
            if (!pair.second.has_drop_options_override()) continue;
            ResolvedDropTable table = buildTable(pair.second.drop_options_override().entries());
            if (!table.empty()) resolvedDropByUd[pair.first] = std::move(table);
        }
    }
    resolvedDropOptionsReady = true;
}

const BaseBattle::ResolvedDropTable* BaseBattle::findResolvedDropTable(const uint64_t ud, const uint32_t speciesId) const {
    auto udIt = resolvedDropByUd.find(ud);
    if (resolvedDropByUd.end() != udIt) return &(udIt->second);
    auto speciesIt = resolvedDropBySpecies.find(speciesId);
    return (resolvedDropBySpecies.end() == speciesIt ? nullptr : &(speciesIt->second));
}

uint32_t BaseBattle::pickDropOptionIdx(const ResolvedDropTable& table, const uint64_t h) {
    if (table.empty()) return 0;
    const uint32_t total = table.back().cumulativeWeight;
    if (0 == total) return 0;
    const uint32_t r = (uint32_t)(h % total);
    // "cumulativeWeight" ascends over the authored order, so the first bound above "r" owns that interval.
    auto bound = std::upper_bound(table.begin(), table.end(), r, [](const uint32_t lhs, const ResolvedDropOption& rhs) {
        return lhs < rhs.cumulativeWeight;
    });
    if (table.end() == bound) return 0;
    return (uint32_t)(bound - table.begin());
}

static uint64_t exhaustedDropPktHashFinalizer(uint64_t x) {
    // SplitMix64-style finalizer: cheap integer mixing, stable across platforms (no floats), so peers recompute the identical value for identical agreed inputs.
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

uint32_t BaseBattle::calcDeterministicExhaustedDropPkt(const uint64_t ud, const uint32_t speciesId, const int currRdfId) {
    ensureResolvedDropOptions();
    const ResolvedDropTable* table = findResolvedDropTable(ud, speciesId);
    if (nullptr == table) return globalPrimitiveConsts->pkts().none();
    // Only peer-agreed quantities feed the draw: the death frame and "ud" (which is derived from the npc id).
    const uint64_t h = exhaustedDropPktHashFinalizer(((uint64_t)(uint32_t)currRdfId * 0x9E3779B97F4A7C15ull) ^ (ud * 0xBF58476D1CE4E5B9ull));
    const uint32_t idx = pickDropOptionIdx(*table, h);
    if (0 == idx) return globalPrimitiveConsts->pkts().none();
    return (*table)[idx].pickupType;
}

void BaseBattle::CopyIfd(const InputFrameDownsync* from, InputFrameDownsync* to) {
    to->set_confirmed_list(from->confirmed_list());
    to->set_udp_confirmed_list(from->udp_confirmed_list());
    to->set_input_count(from->input_count());
    for (int k = 0; k < from->input_list_size(); k++) {
        if (k < to->input_list_size()) {
            to->set_input_list(k, from->input_list(k));
        } else {
            to->add_input_list(from->input_list(k));
        }
    }
}

void BaseBattle::CopyRdf(const RenderFrame* from, RenderFrame* to) {
    to->set_id(from->id());
    to->set_countdown_nanos(from->countdown_nanos());
    to->set_bullet_id_counter(from->bullet_id_counter());
    to->set_npc_id_counter(from->npc_id_counter());
    to->set_pickable_id_counter(from->pickable_id_counter());
    to->set_trap_id_counter(from->trap_id_counter());

    const uint32_t npcCount = std::min(from->npc_count(), static_cast<uint32_t>(to->npcs_size()));
    if (from->npc_count() > to->npcs_size()) { reportPreallocationOverflow("Npc"); }
    to->set_npc_count(npcCount);

    const uint32_t bulletCount = std::min(from->bullet_count(), static_cast<uint32_t>(to->bullets_size()));
    if (from->bullet_count() > to->bullets_size()) { reportPreallocationOverflow("Bullet"); }
    to->set_bullet_count(bulletCount);

    const uint32_t triggerCount = std::min(from->trigger_count(), static_cast<uint32_t>(to->triggers_size()));
    if (from->trigger_count() > to->triggers_size()) { reportPreallocationOverflow("Trigger"); }
    to->set_trigger_count(triggerCount);

    const uint32_t pickableCount = std::min(from->pickable_count(), static_cast<uint32_t>(to->pickables_size()));
    if (from->pickable_count() > to->pickables_size()) { reportPreallocationOverflow("Pickable"); }
    to->set_pickable_count(pickableCount);

    const uint32_t dynamicTrapCount = std::min(from->dynamic_trap_count(), static_cast<uint32_t>(to->dynamic_traps_size()));
    if (from->dynamic_trap_count() > to->dynamic_traps_size()) { reportPreallocationOverflow("Trap"); }
    to->set_dynamic_trap_count(dynamicTrapCount);

    for (int i = 0; i < from->players_size(); i++) {
        const PlayerCharacterDownsync* fromSingle = &(from->players(i));
        PlayerCharacterDownsync * toSingle = to->mutable_players(i);
        CopyPlayerChd(fromSingle, toSingle);
    }
    if (from->players_size() < to->players_size()) {
        PlayerCharacterDownsync* toSingle = to->mutable_players(from->players_size());
        toSingle->set_join_index(globalPrimitiveConsts->magic_join_index_invalid());
    }

    for (uint32_t i = 0; i < npcCount; i++) {
        const NpcCharacterDownsync* fromSingle = &(from->npcs(i));
        NpcCharacterDownsync* toSingle = to->mutable_npcs(i);
        CopyNpcChd(fromSingle, toSingle);
    }
    if (npcCount < to->npcs_size()) {
        NpcCharacterDownsync* toSingle = to->mutable_npcs(npcCount);
        toSingle->set_id(globalPrimitiveConsts->terminating_character_id());
    }

    for (uint32_t i = 0; i < bulletCount; i++) {
        const Bullet* fromSingle = &(from->bullets(i));
        Bullet* toSingle = to->mutable_bullets(i);
        CopyBullet(fromSingle, toSingle);
    }
    if (bulletCount < to->bullets_size()) {
        Bullet* toSingle = to->mutable_bullets(bulletCount);
        toSingle->set_id(globalPrimitiveConsts->terminating_bullet_id());
    }

    for (uint32_t i = 0; i < dynamicTrapCount; i++) {
        const Trap* fromSingle = &(from->dynamic_traps(i));
        Trap* toSingle = to->mutable_dynamic_traps(i);
        CopyTrap(fromSingle, toSingle);
    }
    if (dynamicTrapCount < to->dynamic_traps_size()) {
        Trap* toSingle = to->mutable_dynamic_traps(dynamicTrapCount);
        toSingle->set_id(globalPrimitiveConsts->terminating_trap_id());
    }

    for (uint32_t i = 0; i < triggerCount; i++) {
        const Trigger* fromSingle = &(from->triggers(i));
        Trigger* toSingle = to->mutable_triggers(i);
        CopyTrigger(fromSingle, toSingle);
    }
    if (triggerCount < to->triggers_size()) {
        Trigger* toSingle = to->mutable_triggers(triggerCount);
        toSingle->set_id(globalPrimitiveConsts->terminating_trigger_id());
    }

    for (uint32_t i = 0; i < pickableCount; i++) {
        const Pickable* fromSingle = &(from->pickables(i));
        Pickable* toSingle = to->mutable_pickables(i);
        CopyPickable(fromSingle, toSingle);
    }
    if (pickableCount < to->pickables_size()) {
        Pickable* toSingle = to->mutable_pickables(pickableCount);
        toSingle->set_id(globalPrimitiveConsts->terminating_pickable_id());
    }
}

void BaseBattle::CopyPlayerChd(const PlayerCharacterDownsync* from, PlayerCharacterDownsync* to) {
    to->set_join_index(from->join_index());

    to->set_beats_cnt(from->beats_cnt());
    to->set_beaten_cnt(from->beaten_cnt());

    to->set_revival_x(from->revival_x());
    to->set_revival_y(from->revival_y());
    to->set_revival_z(from->revival_z());

    to->set_revival_q_x(from->revival_q_x());
    to->set_revival_q_y(from->revival_q_y());
    to->set_revival_q_z(from->revival_q_z());
    to->set_revival_q_w(from->revival_q_w());

    to->set_not_enough_mp_hint_rdf_countdown(from->not_enough_mp_hint_rdf_countdown());

    to->set_cached_cue_cmd(from->cached_cue_cmd());
    to->set_goal_as_npc(from->goal_as_npc());

    CopyChd(&(from->chd()), to->mutable_chd());
}

void BaseBattle::CopyNpcChd(const NpcCharacterDownsync* from, NpcCharacterDownsync* to) {

    to->set_id(from->id());

    to->set_activated_rdf_id(from->activated_rdf_id());
    to->set_cached_cue_cmd(from->cached_cue_cmd());

    to->set_goal_as_npc(from->goal_as_npc());
    to->set_last_fled_rdf_id(from->last_fled_rdf_id());
    to->set_last_lock_changed_rdf_id(from->last_lock_changed_rdf_id());

    to->set_publishing_mask_upon_exhausted(from->publishing_mask_upon_exhausted()); 
    to->set_publishing_to_trigger_id_upon_exhausted(from->publishing_to_trigger_id_upon_exhausted());

    to->set_subscribes_to_trigger_id(from->subscribes_to_trigger_id()); 

    to->set_to_revenge_ud(from->to_revenge_ud());
    to->set_revenge_rdf_countdown(from->revenge_rdf_countdown());

    to->set_captured_by_patrol_cue(from->captured_by_patrol_cue());
    to->set_frames_in_patrol_cue(from->frames_in_patrol_cue());

    to->set_is_main_tower_of_team(from->is_main_tower_of_team());
    to->set_waiving_patrol_cue_id(from->waiving_patrol_cue_id());

    CopyChd(&(from->chd()), to->mutable_chd());
}

void BaseBattle::CopyChd(const CharacterDownsync* from, CharacterDownsync* to) {
    // After checking its field types, I don't have a better choice at the moment

    // Buff list
    to->set_buff_count(from->buff_count());
    for (int i = 0; i < from->buff_count(); i++) {
        const Buff* fromSingle = &(from->buff_list(i));
        Buff* toSingle = i < to->buff_list_size() ? to->mutable_buff_list(i) : to->add_buff_list();
        toSingle->CopyFrom(*fromSingle); // All primitive types, no memory alloc/free would happen
    }
    if (0 < to->buff_list_size() && to->buff_count() < to->buff_list_size()) {
        Buff* toSingle = to->mutable_buff_list(to->buff_count());
        ClearBuff(toSingle);
    }

    // Debuff list
    to->set_debuff_count(from->debuff_count());
    for (int i = 0; i < from->debuff_count(); i++) {
        const Debuff* fromSingle = &(from->debuff_list(i));
        Debuff* toSingle = i < to->debuff_list_size() ? to->mutable_debuff_list(i) : to->add_debuff_list();
        toSingle->CopyFrom(*fromSingle); // All primitive types, no memory alloc/free would happen
    }
    if (0 < to->debuff_list_size() && to->debuff_count() < to->debuff_list_size()) {
        Debuff* toSingle = to->mutable_debuff_list(to->debuff_count());
        ClearDebuff(toSingle);
    }

    // Inventory slots

    /*
    [REMINDER] Fields "atk1_magazine" and "super_atk_gauge" are why merely "to->CopyFrom(*from)" is not used, I'd like to avoid any "delete" or "re-assign and leave the old field object maintained by pb-arena" behavior.
    */
    if (to->has_atk1_magazine()) {
        ClearInventorySlot(to->mutable_atk1_magazine());
    }
    if (from->has_atk1_magazine()) {
        to->mutable_atk1_magazine()->CopyFrom(from->atk1_magazine());
    }

    if (to->has_super_atk_gauge()) {
        ClearInventorySlot(to->mutable_super_atk_gauge());
    }
    if (from->has_super_atk_gauge()) {
        to->mutable_super_atk_gauge()->CopyFrom(from->super_atk_gauge());
    }

    to->set_ivs_count(from->ivs_count());
    for (int i = 0; i < from->ivs_count(); i++) {
        const InventorySlot* fromSingle = &(from->inventory_slots(i));
        InventorySlot* toSingle = i < to->inventory_slots_size() ? to->mutable_inventory_slots(i) : to->add_inventory_slots();
        toSingle->CopyFrom(*fromSingle); // All primitive types, no memory alloc/free would happen
    }
    /*
    [REMINDER] Reads are bounded by "ivs_count"; the destination's tail beyond the count is capacity and is kept, but the
    slot AT "ivs_count" is cleared to "NoneIv" as the terminator (frame-log cross-check convention, same as
    "buff_list"/"debuff_list"/"bullet_immune_records"), and "inventory_slots" is never left-shifted.
    */
    if (0 < to->inventory_slots_size() && to->ivs_count() < to->inventory_slots_size()) {
        ClearInventorySlot(to->mutable_inventory_slots(to->ivs_count()));
    }

    // Bullet immune records
    to->set_bir_count(from->bir_count());
    for (int i = 0; i < from->bir_count(); i++) {
        const BulletImmuneRecord* fromSingle = &(from->bullet_immune_records(i));
        BulletImmuneRecord* toSingle = i < to->bullet_immune_records_size() ? to->mutable_bullet_immune_records(i) : to->add_bullet_immune_records();
        toSingle->CopyFrom(*fromSingle);  // All primitive types, no memory alloc/free would happen
    }
    if (0 < to->bullet_immune_records_size() && to->bir_count() < to->bullet_immune_records_size()) {
        BulletImmuneRecord* toSingle = to->mutable_bullet_immune_records(to->bir_count());
        ClearBulletImmuneRecord(toSingle);
    }

    // Kinematic knobs
    const int fromKnobCnt = (from->kk_count() < static_cast<uint32_t>(from->kinematic_knobs_size()) ? static_cast<int>(from->kk_count()) : from->kinematic_knobs_size());
    JPH_ASSERT(static_cast<uint32_t>(fromKnobCnt) == from->kk_count()); // Otherwise "kk_count" exceeds the buffer it describes
    ensureKinematicKnobCapacity(to, fromKnobCnt);
    to->set_kk_count(static_cast<uint32_t>(fromKnobCnt));
    for (int i = 0; i < fromKnobCnt; i++) {
        to->set_kinematic_knobs(i, from->kinematic_knobs(i));
    }

    to->set_x(from->x());
    to->set_y(from->y());
    to->set_z(from->z());

    to->set_q_x(from->q_x());
    to->set_q_y(from->q_y());
    to->set_q_z(from->q_z());
    to->set_q_w(from->q_w());

    to->set_vel_x(from->vel_x());
    to->set_vel_y(from->vel_y());
    to->set_vel_z(from->vel_z());

    to->set_ground_vel_x(from->ground_vel_x());
    to->set_ground_vel_y(from->ground_vel_y());
    to->set_ground_vel_z(from->ground_vel_z());

    to->set_ground_norm_x(from->ground_norm_x());
    to->set_ground_norm_y(from->ground_norm_y());
    to->set_ground_norm_z(from->ground_norm_z());

    to->set_aiming_q_x(from->aiming_q_x());
    to->set_aiming_q_y(from->aiming_q_y());
    to->set_aiming_q_z(from->aiming_q_z());
    to->set_aiming_q_w(from->aiming_q_w());

    to->set_walkstopping_rdf_countdown(from->walkstopping_rdf_countdown());
    to->set_fallstopping_rdf_countdown(from->fallstopping_rdf_countdown());

    to->set_omit_gravity(from->omit_gravity());

    to->set_species_id(from->species_id());

    to->set_ground_ud(from->ground_ud());

    to->set_wall_ud(from->wall_ud());

    to->set_crouch_forcer_ud(from->crouch_forcer_ud());

    to->set_frames_to_recover(from->frames_to_recover());

    to->set_hit_self_stun_frames(from->hit_self_stun_frames());

    to->set_new_birth_rdf_countdown(from->new_birth_rdf_countdown());

    to->set_def1_broken_rdf_countdown(from->def1_broken_rdf_countdown());

    to->set_frames_invincible(from->frames_invincible());

    to->set_frames_to_omit_soft_pushback(from->frames_to_omit_soft_pushback());

    to->set_bullet_team_id(from->bullet_team_id());
    to->set_remaining_air_jump_quota(from->remaining_air_jump_quota());
    to->set_remaining_air_dash_quota(from->remaining_air_dash_quota());

    to->set_damaged_hint_rdf_countdown(from->damaged_hint_rdf_countdown());
    to->set_damaged_elemental_attrs(from->damaged_elemental_attrs());

    to->set_remaining_def1_quota(from->remaining_def1_quota());

    to->set_combo_hit_cnt(from->combo_hit_cnt());
    to->set_combo_frames_remained(from->combo_frames_remained());

    to->set_last_damaged_by_ud(from->last_damaged_by_ud());
    to->set_last_damaged_by_bullet_team_id(from->last_damaged_by_bullet_team_id());
    
    to->set_active_skill_id(from->active_skill_id());
    to->set_active_skill_hit(from->active_skill_hit());

    to->set_btn_a_holding_rdf_cnt(from->btn_a_holding_rdf_cnt());
    to->set_btn_b_holding_rdf_cnt(from->btn_b_holding_rdf_cnt());
    to->set_btn_c_holding_rdf_cnt(from->btn_c_holding_rdf_cnt());
    to->set_btn_d_holding_rdf_cnt(from->btn_d_holding_rdf_cnt());
    to->set_btn_e_holding_rdf_cnt(from->btn_e_holding_rdf_cnt());
    to->set_btn_f_holding_rdf_cnt(from->btn_f_holding_rdf_cnt());
    to->set_btn_l_holding_rdf_cnt(from->btn_l_holding_rdf_cnt());
    to->set_btn_r_holding_rdf_cnt(from->btn_r_holding_rdf_cnt());

    to->set_parry_prep_rdf_cnt_down(from->parry_prep_rdf_cnt_down());
    to->set_mp_regen_rdf_countdown(from->mp_regen_rdf_countdown());

    to->set_flying_rdf_countdown(from->flying_rdf_countdown());

    to->set_locking_on_ud(from->locking_on_ud());

    to->set_ch_collision_team_id(from->ch_collision_team_id());
    to->set_speed(from->speed());

    to->set_hp(from->hp());
    to->set_mp(from->mp());

    to->set_ch_state(from->ch_state());
    to->set_frames_in_ch_state(from->frames_in_ch_state());   
    to->set_lower_part_rdf_cnt(from->lower_part_rdf_cnt());

    to->set_skill_tree_state(from->skill_tree_state());
    to->set_attr_powerup_state(from->attr_powerup_state());
}

bool BaseBattle::FillInventorySlotFromConfig(const InventorySlotConfig* from, InventorySlot* to) {
    if (nullptr == from) return false;
    to->set_stock_type(from->stock_type());
    switch (from->stock_type()) {
    case InventorySlotStockType::QuotaIv:
    case InventorySlotStockType::TimedMagazineIv:
        to->set_quota(from->quota());
        break;
    default:
        to->set_quota(0);
        break;
    }
    to->set_gauge_charged(0);
    return true;
}

void BaseBattle::fillKinematicKnobsFromConfig(const CharacterConfig* cc, CharacterDownsync* mutableChd) {
    const int knobCnt = (nullptr == cc ? 0 : static_cast<int>(cc->parts_size()) * PART_KNOB_STRIDE);
    JPH_ASSERT(knobCnt <= cMaxCharacterParts * PART_KNOB_STRIDE);
    ensureKinematicKnobCapacity(mutableChd, knobCnt);
    for (int i = 0; i < knobCnt; i++) {
        mutableChd->set_kinematic_knobs(i, 0.0f);
    }
    mutableChd->set_kk_count(static_cast<uint32_t>(knobCnt));
}

bool BaseBattle::FillInventoryFromConfig(const CharacterConfig* chConfig, CharacterDownsync* mutableChd, const CharacterBattleSpecificConfig* characterOverride) {
    /*
    Slot shapes and the two quotas are claim-keyed on the character config, not per-ud: the mask they read is already
    on the chd ("ResetStartRdf" sets "skill_tree_state" before calling this), so the claim is resolved here and the
    seeded values become the baseline a later switch is detected against.
    */
    const uint64_t skillTreeState = mutableChd->skill_tree_state();

    const InventorySlotConfig* atk1MagazineConfig = resolveAtk1MagazineConfig(chConfig, skillTreeState);
    if (nullptr != atk1MagazineConfig) {
        FillInventorySlotFromConfig(atk1MagazineConfig, mutableChd->mutable_atk1_magazine());
    }

    const InventorySlotConfig* superAtkGaugeConfig = resolveSuperAtkGaugeConfig(chConfig, skillTreeState);
    if (nullptr != superAtkGaugeConfig) {
        FillInventorySlotFromConfig(superAtkGaugeConfig, mutableChd->mutable_super_atk_gauge());
    }

    /*
    Only the caps are resolved here; the starting remainder stays whatever the level/start-rdf placed (a mock or a
    level can legitimately start a character with nothing left), clamped down so it can never exceed its cap.
    */
    const uint32_t airJumpQuotaCap = resolveAirJumpQuotaCap(chConfig, skillTreeState);
    if (mutableChd->remaining_air_jump_quota() > airJumpQuotaCap) {
        mutableChd->set_remaining_air_jump_quota(airJumpQuotaCap);
    }

    const uint32_t airDashQuotaCap = resolveAirDashQuotaCap(chConfig, skillTreeState);
    if (mutableChd->remaining_air_dash_quota() > airDashQuotaCap) {
        mutableChd->set_remaining_air_dash_quota(airDashQuotaCap);
    }

    /*
    [WARNING] 

    The design of "inventory_slots" initialization:

    1. "effSlotCnt" is capped by the count of addressable slots, i.e. "inputPatternToSlotIndex.size()", so that no slot could exist without a way to activate it.
    2. The base "CharacterConfig.init_inventory_slots" is applied first, then "CharacterBattleSpecificConfig.init_inventory_slots" overrides it PER INDEX. A "NoneIv" override entry at an index means "override delete", i.e. that index becomes unusable.
    3. Trailing "NoneIv" slots are excluded from "ivs_count" afterwards (they stay in "inventory_slots" as cleared capacity), hence an index deleted by the override can NEVER be used during the whole battle, while "NoneIv" slots in the MIDDLE keep occupying their fixed index.

    See "elapse1RdfForChd" for the matching per-index config fallback.
    */
    const int cfgSlotCnt = chConfig->init_inventory_slots_size();
    const int ovrSlotCnt = (nullptr == characterOverride ? 0 : characterOverride->init_inventory_slots_size());
    const int addrSlotCnt = static_cast<int>(inputPatternToSlotIndex.size());
    int effSlotCnt = (cfgSlotCnt > ovrSlotCnt ? cfgSlotCnt : ovrSlotCnt);
    if (effSlotCnt > addrSlotCnt) {
        effSlotCnt = addrSlotCnt;
    }

    while (mutableChd->inventory_slots_size() < effSlotCnt) mutableChd->add_inventory_slots();
    for (int k = 0; k < effSlotCnt; k++) {
        ClearInventorySlot(mutableChd->mutable_inventory_slots(k));
    }

    // Base config first.
    for (int k = 0; k < cfgSlotCnt && k < effSlotCnt; k++) {
        FillInventorySlotFromConfig(&(chConfig->init_inventory_slots(k)), mutableChd->mutable_inventory_slots(k));
    }

    // Then the override, where "NoneIv" means "override delete".
    for (int k = 0; k < ovrSlotCnt && k < effSlotCnt; k++) {
        InventorySlot* mutableIv = mutableChd->mutable_inventory_slots(k);
        const InventorySlotConfig& ovrConfig = characterOverride->init_inventory_slots(k);
        if (InventorySlotStockType::NoneIv != ovrConfig.stock_type()) {
            FillInventorySlotFromConfig(&ovrConfig, mutableIv);
        } else {
            ClearInventorySlot(mutableIv);
        }
    }

    /*
    [REMINDER] Only the prefix [0, effSlotCnt) was cleared & filled by this call. The slots at [effSlotCnt,
    inventory_slots_size()) are untouched CAPACITY (possibly stale non-"NoneIv" content from a larger previous
    occupant/count or a "grantAdhocSkillToInventory" bump) and must not feed the count: scan the prepared prefix only,
    and note that "NoneIv" slots in the middle of it are kept as-is.
    */
    int lastNonEmptySlotIdx = -1;
    for (int k = effSlotCnt - 1; k >= 0; k--) {
        if (InventorySlotStockType::NoneIv != mutableChd->inventory_slots(k).stock_type()) {
            lastNonEmptySlotIdx = k;
            break;
        }
    }
    const int newSlotCnt = (lastNonEmptySlotIdx + 1);
    /*
    [WARNING] Derive "ivs_count" only; DO NOT "RemoveLast()" the trailing "NoneIv" slots. They are cleared capacity: trimming
    makes a ring cell's "inventory_slots_size()" a function of its history (a cell trimmed by 2 slots then gets rotated back
    to hold a larger inventory, so the copy from the previous rdf has to re-grow it via "add_inventory_slots()", allocating
    new slot objects on the arena every rotation). Keep the tail as capacity like the other nested arrays.
    */
    mutableChd->set_ivs_count(newSlotCnt);
    /*
    [REMINDER] Redundant boundary marker for the frame-log cross-check: the slot at "newSlotCnt" (when the array has
    capacity beyond the count) is cleared to "NoneIv", the same terminator convention as "buff_list"/"debuff_list"/
    "bullet_immune_records". It is capacity, not content.
    */
    if (newSlotCnt < mutableChd->inventory_slots_size()) {
        ClearInventorySlot(mutableChd->mutable_inventory_slots(newSlotCnt));
    }

    return true;
}

void BaseBattle::refillInventoryFromConfigPreservingAdhoc(const CharacterConfig* chConfig, CharacterDownsync* mutableChd, const CharacterBattleSpecificConfig* characterOverride) {
    struct SavedAdhocSlot {
        int slotIdx;
        InventorySlotStockType stockType;
        uint32_t quota;
        int32_t framesToRecover;
        int32_t gaugeCharged;
        uint32_t adhocSkillId;
    };
    /*
    Only the logical prefix "[0, ivs_count)" can hold a live adhoc pickup; snapshot just those slots before the
    configured baseline is rebuilt. The snapshot is local to this respawn job (no shared state, no per-frame work),
    so rollback replays the same revival deterministically.
    */
    const uint32_t noSkillId = globalPrimitiveConsts->no_skill();
    const int oldSlotCnt = (mutableChd->ivs_count() < mutableChd->inventory_slots_size() ? mutableChd->ivs_count() : mutableChd->inventory_slots_size());
    std::vector<SavedAdhocSlot> savedAdhocSlots;
    for (int k = 0; k < oldSlotCnt; k++) {
        const InventorySlot& slot = mutableChd->inventory_slots(k);
        if (InventorySlotStockType::NoneIv == slot.stock_type() || noSkillId == slot.adhoc_skill_id()) continue;
        savedAdhocSlots.push_back({k, slot.stock_type(), slot.quota(), slot.frames_to_recover(), slot.gauge_charged(), slot.adhoc_skill_id()});
    }

    FillInventoryFromConfig(chConfig, mutableChd, characterOverride);
    if (savedAdhocSlots.empty()) return;

    int newSlotCnt = mutableChd->ivs_count();
    for (const SavedAdhocSlot& saved : savedAdhocSlots) {
        while (mutableChd->inventory_slots_size() <= saved.slotIdx) {
            ClearInventorySlot(mutableChd->add_inventory_slots());
        }
        /*
        A saved adhoc slot past the configured prefix extends the logical count again; the intervening slots were
        "NoneIv" capacity before the pickup bumped the count, so clear them instead of letting ring-reuse leftovers
        feed "ivs_count".
        */
        for (int k = newSlotCnt; k < saved.slotIdx; k++) {
            ClearInventorySlot(mutableChd->mutable_inventory_slots(k));
        }
        InventorySlot* restored = mutableChd->mutable_inventory_slots(saved.slotIdx);
        ClearInventorySlot(restored);
        restored->set_stock_type(saved.stockType);
        restored->set_quota(saved.quota);
        restored->set_frames_to_recover(saved.framesToRecover);
        restored->set_gauge_charged(saved.gaugeCharged);
        restored->set_adhoc_skill_id(saved.adhocSkillId);
        if (newSlotCnt <= saved.slotIdx) {
            newSlotCnt = saved.slotIdx + 1;
        }
    }
    mutableChd->set_ivs_count(newSlotCnt);
    if (newSlotCnt < mutableChd->inventory_slots_size()) {
        ClearInventorySlot(mutableChd->mutable_inventory_slots(newSlotCnt));
    }
}

void BaseBattle::CopyBullet(const Bullet* from, Bullet* to) {
    // All primitive
    to->CopyFrom(*from);
}

void BaseBattle::CopyTrap(const Trap* from, Trap* to) {
    // Bullet immune records
    to->set_bir_count(from->bir_count());
    for (int i = 0; i < from->bir_count(); i++) {
        const BulletImmuneRecord* fromSingle = &(from->bullet_immune_records(i));
        BulletImmuneRecord* toSingle = i < to->bullet_immune_records_size() ? to->mutable_bullet_immune_records(i) : to->add_bullet_immune_records();
        toSingle->CopyFrom(*fromSingle);  // All primitive types, no memory alloc/free would happen
    }
    if (0 < to->bullet_immune_records_size() && to->bir_count() < to->bullet_immune_records_size()) {
        BulletImmuneRecord* toSingle = to->mutable_bullet_immune_records(to->bir_count());
        ClearBulletImmuneRecord(toSingle);
    }

    // Other primitives
    to->set_id(from->id()); 
    to->set_tpt(from->tpt()); 
    to->set_team_id(from->team_id());

    to->set_hp(from->hp()); 
    to->set_constraint_bias(from->constraint_bias()); 
    to->set_damaged_hint_rdf_countdown(from->damaged_hint_rdf_countdown()); 
    to->set_damaged_elemental_attrs(from->damaged_elemental_attrs()); 

    to->set_trap_state(from->trap_state());
    to->set_frames_in_trap_state(from->frames_in_trap_state());
    
    to->set_x(from->x()); 
    to->set_y(from->y());
    to->set_z(from->z());

    to->set_q_x(from->q_x()); 
    to->set_q_y(from->q_y());
    to->set_q_z(from->q_z());
    to->set_q_w(from->q_w());

    // Linear velocity.
    to->set_vel_x(from->vel_x());
    to->set_vel_y(from->vel_y());
    to->set_vel_z(from->vel_z());

    // Angular velocity.
    to->set_ang_vel_x(from->ang_vel_x());
    to->set_ang_vel_y(from->ang_vel_y());
    to->set_ang_vel_z(from->ang_vel_z());
}

void BaseBattle::CopyTrigger(const Trigger* from, Trigger* to) {
    // All primitive
    to->CopyFrom(*from);
}

void BaseBattle::CopyPickable(const Pickable* from, Pickable* to) {
    // All primitive
    to->CopyFrom(*from);
}

void BaseBattle::copyStepResult(const StepResult* from, StepResult* to) {
    /*
    [WARNING] "aiming_rays", "fulfilled_triggers" and "prepared_trigger_uds" are preallocated arrays (see
    "FrontendBattle::ArenaAllocStepResult" and "BackendBattle::ArenaAllocStepResult") whose lengths are reported by
    "aiming_ray_count"/"fulfilled_triggers_cnt"/"prepared_trigger_uds_cnt", so they are copied by slot & count --
    "clear_*"/"add_*" would grow the repeated fields instead. All "AimingRay" and "Trigger" fields are primitive, as
    are the prepared trigger userdata values. The counts are clamped to the source/destination slot capacities so an
    oversized snapshot truncates instead of writing out of bounds when JPH_ASSERT is compiled out.
    */
    if (from->aiming_ray_count() > static_cast<uint32_t>(to->aiming_rays_size())) {
        reportPreallocationOverflow("AimingRay");
    }
    const uint32_t rayCount = std::min(from->aiming_ray_count(), (uint32_t)to->aiming_rays_size());
    to->set_aiming_ray_count(rayCount);
    for (uint32_t k = 0; k < rayCount; ++k) {
        to->mutable_aiming_rays(k)->CopyFrom(from->aiming_rays(k));
    }

    if (from->fulfilled_triggers_cnt() > static_cast<uint32_t>(to->fulfilled_triggers_size())) {
        reportPreallocationOverflow("FulfilledTrigger");
    }
    const uint32_t fromTrCnt = std::min(from->fulfilled_triggers_cnt(), (uint32_t)to->fulfilled_triggers_size());
    to->set_fulfilled_triggers_cnt(fromTrCnt);
    for (uint32_t i = 0; i < fromTrCnt; ++i) {
        CopyTrigger(&(from->fulfilled_triggers(i)), to->mutable_fulfilled_triggers(i));
    }

    const uint32_t fromPreparedTriggerUdsCnt = from->prepared_trigger_uds_cnt();
    const uint32_t toPreparedTriggerUdsCapacity = static_cast<uint32_t>(to->prepared_trigger_uds_size());
    if (fromPreparedTriggerUdsCnt > toPreparedTriggerUdsCapacity) {
        reportPreallocationOverflow("PreparedTriggerUd");
    }
    const uint32_t preparedTriggerUdsCnt = std::min(fromPreparedTriggerUdsCnt, toPreparedTriggerUdsCapacity);
    to->set_prepared_trigger_uds_cnt(preparedTriggerUdsCnt);
    for (uint32_t i = 0; i < preparedTriggerUdsCnt; ++i) {
        to->set_prepared_trigger_uds(i, from->prepared_trigger_uds(i));
    }
}

const google::protobuf::Map<int32_t, uint32_t>* BaseBattle::effectiveInitSkillTransit(const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride) const {
    if (nullptr != chOverride && 0 < chOverride->init_skill_transit_size()) {
        return &(chOverride->init_skill_transit());
    }
    return &(cc->init_skill_transit());
}

int BaseBattle::skillTreeLookup(const CharacterConfig* cc, const uint64_t skillTreeState, const int encodedPattern, const int baseSkillId) const {
    const auto& claimMaskByPattern = cc->encoded_pattern_skill_tree_claim_mask();
    const auto claimIt = claimMaskByPattern.find(encodedPattern);
    if (claimIt == claimMaskByPattern.end()) return baseSkillId;

    // Bits are added in ascending order, so the owned bits are a prefix of the cell's mask and the intersection is the
    // claim key itself -- no bit scan, and a non-prefix subset simply misses and keeps the starter kit.
    const uint64_t claimKey = claimIt->second & skillTreeState;
    if (0 == claimKey) return baseSkillId;

    const auto& transitByClaimKey = cc->tree_mask_skill_transit();
    const auto transitIt = transitByClaimKey.find(claimKey);
    if (transitIt == transitByClaimKey.end()) return baseSkillId;

    return static_cast<int>(transitIt->second);
}

void BaseBattle::armChargingRecoveryIfNeeded(const CharacterDownsync& currChd, CharacterDownsync* nextChd, const Skill* activeSkillConfig, const CharacterConfig* cc) const {
    if (nullptr == activeSkillConfig) return;
    if (!cc->has_btn_b_charging() || !IsChargingAtkChState(currChd.ch_state())) return;
    if (0 < nextChd->frames_to_recover()) return;
    nextChd->set_frames_to_recover(activeSkillConfig->recovery_frames());
}

uint64_t BaseBattle::claimMaskForPattern(const CharacterConfig* cc, const int encodedPattern) {    const auto& claimMaskByPattern = cc->encoded_pattern_skill_tree_claim_mask();
    const auto claimIt = claimMaskByPattern.find(encodedPattern);
    return (claimIt == claimMaskByPattern.end() ? 0ULL : claimIt->second);
}

const InventorySlotConfig* BaseBattle::resolveAtk1MagazineConfig(const CharacterConfig* cc, const uint64_t skillTreeState) {
    const int plainPatternB = static_cast<int>(EncodePatternForInitSkill(globalPrimitiveConsts->pattern_b(), false, false, false, false, false, false, false, false));
    const uint64_t claimKeyVal = claimKey(claimMaskForPattern(cc, plainPatternB), skillTreeState);
    if (0 != claimKeyVal) {
        const auto& byClaim = cc->atk1_magazine_by_claim();
        const auto byClaimIt = byClaim.find(claimKeyVal);
        if (byClaimIt != byClaim.end()) return &(byClaimIt->second);
    }
    return (cc->has_atk1_magazine() ? &(cc->atk1_magazine()) : nullptr);
}

const InventorySlotConfig* BaseBattle::resolveSuperAtkGaugeConfig(const CharacterConfig* cc, const uint64_t skillTreeState) {
    const int plainInventorySlotC = static_cast<int>(EncodePatternForInitSkill(globalPrimitiveConsts->pattern_inventory_slot_c(), false, false, false, false, false, false, false, false));
    const uint64_t claimKeyVal = claimKey(claimMaskForPattern(cc, plainInventorySlotC), skillTreeState);
    if (0 != claimKeyVal) {
        const auto& byClaim = cc->super_atk_gauge_by_claim();
        const auto byClaimIt = byClaim.find(claimKeyVal);
        if (byClaimIt != byClaim.end()) return &(byClaimIt->second);
    }
    return (cc->has_super_atk_gauge() ? &(cc->super_atk_gauge()) : nullptr);
}

uint32_t BaseBattle::resolveAirJumpQuotaCap(const CharacterConfig* cc, const uint64_t skillTreeState) {
    /*
    Key 0 is the species baseline here, unlike the pattern-keyed slot lookups where a miss means "no override". The
    anchor is the plain A press while airborne, i.e. the air-jump cell of "encoded_pattern_skill_tree_claim_mask".
    */
    const int airPatternA = static_cast<int>(EncodePatternForInitSkill(globalPrimitiveConsts->pattern_a(), true, false, false, false, false, false, false, false));
    const uint64_t claimKeyVal = claimKey(claimMaskForPattern(cc, airPatternA), skillTreeState);
    const auto& byClaim = cc->air_jump_quota_by_claim();
    const auto byClaimIt = byClaim.find(claimKeyVal);
    return (byClaimIt == byClaim.end() ? 0 : byClaimIt->second);
}

uint32_t BaseBattle::resolveAirDashQuotaCap(const CharacterConfig* cc, const uint64_t skillTreeState) {
    const int airPatternE = static_cast<int>(EncodePatternForInitSkill(globalPrimitiveConsts->pattern_e(), true, false, false, false, false, false, false, false));
    const uint64_t claimKeyVal = claimKey(claimMaskForPattern(cc, airPatternE), skillTreeState);
    const auto& byClaim = cc->air_dash_quota_by_claim();
    const auto byClaimIt = byClaim.find(claimKeyVal);
    return (byClaimIt == byClaim.end() ? 0 : byClaimIt->second);
}

bool BaseBattle::useSkill(const int currRdfId, RenderFrame* nextRdf, const CharacterDownsync& currChd, const Vec3& currChdFacing, uint64_t ud, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CharacterDownsync* nextChd, int effDx, int effDy, int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking, bool currInBlockStun, bool currAtked, bool currParalyzed, int& outSkillId, const Skill*& outSkill, const BulletConfig*& outPivotBc) {
    /*
    The A family is not a skill input: jump is decided in "deriveCharacterOpPattern" and applied by
    "prepareJumpStartup". The charging-recovery arming that "pattern_hold_b" used to own moved to
    "processSingleCharacterInput", keyed on the holding counter rather than on the pattern.
    */
    if (globalPrimitiveConsts->pattern_a() == patternId || globalPrimitiveConsts->pattern_down_a() == patternId) {
        return false;
    }

    if (globalPrimitiveConsts->pattern_id_no_op() == patternId || globalPrimitiveConsts->pattern_id_unable_to_op() == patternId) {
        return false;
    }

    bool inJumpStartupOrJustEnded = (isInJumpStartup(*nextChd, cc) || isJumpStartupJustEnded(currChd, nextChd, cc));
    if (inJumpStartupOrJustEnded) {
        return false;
    }
    
    bool notRecovered = (0 < currChd.frames_to_recover());
    if (CharacterState::Parried == currChd.ch_state()) {
        notRecovered = (currChd.frames_in_ch_state() >= globalPrimitiveConsts->parried_frames_to_start_cancellable());
    }

    const Skill* activeSkillConfig = nullptr;
    const BulletConfig* activeBulletConfig = nullptr;
    int currActiveSkillId = currChd.active_skill_id();
    int currActiveSkillHit = currChd.active_skill_hit();
    int targetSkillId = globalPrimitiveConsts->no_skill();
    if (globalPrimitiveConsts->no_skill() != currActiveSkillId && globalPrimitiveConsts->no_skill_hit() != currActiveSkillHit) {
        FindBulletConfig(currActiveSkillId, currActiveSkillHit, activeSkillConfig, activeBulletConfig, globalConfigConsts->skill_configs());
        if (nullptr == activeSkillConfig || nullptr == activeBulletConfig) {
            return false;
        }

        if (globalPrimitiveConsts->pattern_hold_b() == patternId) {
            // Held B must never cancel or resolve; the recovery arming lives in "processSingleCharacterInput" now.
            return false;
        }

        int encodedPattern = EncodePatternForCancelTransit(patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking);
        const auto& cancelTransitDict = activeBulletConfig->cancel_transit();
        auto cancelTransitIt = cancelTransitDict.find(encodedPattern);
        if (cancelTransitIt == cancelTransitDict.end()) {
            return false;
        }
        targetSkillId = cancelTransitIt->second;

        const bool activeSkillHitCancellable = isHitCancellable(activeBulletConfig, currChd.frames_in_ch_state(), targetSkillId, globalConfigConsts->skill_configs());

        if (false == activeSkillHitCancellable) {
/*
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", character ud=" << ud << " failed to cancel transit at position=(" << currChd.x() << "," << currChd.y() << "), ch_state=" << currChd.ch_state() << ", frames_in_ch_state=" << currChd.frames_in_ch_state() << ", frames_to_recover=" << currChd.frames_to_recover() << ", currActiveSkillId=" << currActiveSkillId << ", currActiveSkillHit=" << currActiveSkillHit << ", activeBulletConfig.cancellable_st_frames=" << activeBulletConfig->cancellable_st_frame() << ", activeBulletConfig.cancellable_ed_frames=" << activeBulletConfig->cancellable_ed_frame();
            Debug::Log(oss.str(), DColor::Orange);
#endif
*/
            outSkillId = globalPrimitiveConsts->no_skill();
            outSkill = nullptr;
            outPivotBc = nullptr;
            return false; 
        }

    } else {
        if (notRecovered) {
            return false;
        }
        // The reference's FindSkillId ignored paralysis here so it can still attack in place.
        int encodedPattern = EncodePatternForInitSkill(patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking, currInBlockStun, currAtked, false);
/*
#ifndef NDEBUG
        std::ostringstream oss1;
        oss1 << "@currRdfId=" << currRdfId << ", ud=" << ud << " tries to use init skill by (patternId=" << patternId << ", effDx=" << effDx << ", effDy=" << effDy << ", encodedPattern=" << encodedPattern << ")";
        Debug::Log(oss1.str(), DColor::Orange);
#endif // !NDEBUG
*/
        auto* initSkillDict = effectiveInitSkillTransit(cc, chOverride);
        const auto initSkillIt = initSkillDict->find(encodedPattern);
        // A ladder can supply the skill for a cell the authored table omits, so the lookup runs before the miss path.
        const int baseSkillId = (initSkillIt == initSkillDict->end() ? static_cast<int>(globalPrimitiveConsts->no_skill()) : static_cast<int>(initSkillIt->second));
        targetSkillId = skillTreeLookup(cc, currChd.skill_tree_state(), encodedPattern, baseSkillId);
        if (globalPrimitiveConsts->no_skill() == targetSkillId) {
            // Nothing claims this pattern: it is neither authored in "init_skill_transit" nor unlocked by the mask.
            return false;
        }
/*
#ifndef NDEBUG
        std::ostringstream oss2;
        oss2 << "@currRdfId=" << currRdfId << ", ud=" << ud << " tries to use init skill by pos=(" << currChd.x() << ", " << currChd.y() << "), currVel=(" << currChd.vel_x() << ", " << currChd.vel_y() << "), patternId=" << patternId << ", effDx=" << effDx << ", effDy=" << effDy << ", encodedPattern=" << encodedPattern << ", targetSkillId=" << targetSkillId << " selected";
        Debug::Log(oss2.str(), DColor::Orange);
#endif // !NDEBUG
*/
    }

    return applySkillById(currRdfId, nextRdf, currChd, currChdFacing, ud, cc, chOverride, nextChd, currEffInAir, currParalyzed, targetSkillId, outSkillId, outSkill, outPivotBc);
}

bool BaseBattle::applySkillById(const int currRdfId, RenderFrame* nextRdf, const CharacterDownsync& currChd, const Vec3& currChdFacing, uint64_t ud, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CharacterDownsync* nextChd, bool currEffInAir, bool currParalyzed, int targetSkillId, int& outSkillId, const Skill*& outSkill, const BulletConfig*& outPivotBc) {
    const google::protobuf::Map<uint32, Skill>& skillConfigs = globalConfigConsts->skill_configs();
    if (!skillConfigs.count(targetSkillId)) {
#ifndef NDEBUG
         std::ostringstream oss;
         oss << "@currRdfId=" << currRdfId << ", ud=" << ud << ", skillConfigs size=" << skillConfigs.size() << " doesn't contain targetSkillId=" << targetSkillId;
         Debug::Log(oss.str(), DColor::Yellow);
#endif // !NDEBUG
        return false;
    }

    const Skill& targetSkillConfig = skillConfigs.at(targetSkillId);
    CharacterState skillBoundChState = targetSkillConfig.bound_ch_state();

    if (0 != targetSkillConfig.air_dash_quota_delta() && !currChd.omit_gravity()) {
        const int32_t newAirDashQuota = currChd.remaining_air_dash_quota() - targetSkillConfig.air_dash_quota_delta();
        if (0 > newAirDashQuota) {
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", ud=" << ud << ", not enough air dash quota to use targetSkillId=" << targetSkillId;
            Debug::Log(oss.str(), DColor::Yellow);
#endif // !NDEBUG
            return false;
        }
        nextChd->set_remaining_air_dash_quota(newAirDashQuota);
        if (!cc->isolated_air_jump_and_dash_quota() && 0 < targetSkillConfig.air_dash_quota_delta()) {
            nextChd->set_remaining_air_jump_quota(std::max<int32_t>(0, currChd.remaining_air_jump_quota() - targetSkillConfig.air_dash_quota_delta()));
        }
    }

    if (cc->atk1_uses_magazine()
        && 
        0 < targetSkillConfig.atk1_magazine_delta()
       ) {
        if (targetSkillConfig.atk1_magazine_delta() <= currChd.atk1_magazine().quota()) {
            InventorySlot* nextChdAtk1Magazine = nextChd->mutable_atk1_magazine();
            int newQuota = currChd.atk1_magazine().quota() - targetSkillConfig.atk1_magazine_delta();
            nextChdAtk1Magazine->set_quota(newQuota);
            if (0 >= newQuota) {
                const InventorySlotConfig* atk1MagazineConfig = resolveAtk1MagazineConfig(cc, currChd.skill_tree_state());
                int newFramesToRecover = (nullptr == atk1MagazineConfig ? 0 : static_cast<int>(atk1MagazineConfig->frames_to_recover()));
                if (0 >= newFramesToRecover) { newFramesToRecover = 1; }
                nextChdAtk1Magazine->set_frames_to_recover(newFramesToRecover);
            }
            /*
#ifndef NDEBUG
            std::ostringstream oss3;
            oss3 << "@currRdfId=" << currRdfId << ", ud=" << ud << " used targetSkillId=" << targetSkillId << " by [currQuota=" << currChd.atk1_magazine().quota() << ", currVel = (" << currChd.vel_x() << ", " << currChd.vel_y() << "), currChState = " << currChd.ch_state() << ", currFramesInChState = " << currChd.frames_in_ch_state() << ", currEffInAir = " << currEffInAir << "], [nextVel = (" << nextChd->vel_x() << ", " << nextChd->vel_y() << "), nextChState = " << nextChd->ch_state() << ", nextFramesInChState = " << nextChd->frames_in_ch_state() << ", nextPos = (" << nextChd->x() << ", " << nextChd->y() << ")], patternId = " << patternId << ", effDx = " << effDx << ", effDy = " << effDy;
            Debug::Log(oss3.str(), DColor::Orange);
#endif // !NDEBUG
            */
        } else {
#ifndef NDEBUG
             std::ostringstream oss;
             oss << "@currRdfId=" << currRdfId << ", ud=" << ud << ", not enough atk1 magazine to use targetSkillId=" << targetSkillId;
             Debug::Log(oss.str(), DColor::Yellow);
#endif // !NDEBUG
            return false;
        }
    } else if (0 < targetSkillConfig.super_atk_gauge_delta()) {
        if (targetSkillConfig.super_atk_gauge_delta() <= currChd.super_atk_gauge().quota()) {
            InventorySlot* nextChdSuperAtkGauge = nextChd->mutable_super_atk_gauge();
            nextChdSuperAtkGauge->set_quota(currChd.super_atk_gauge().quota() - targetSkillConfig.super_atk_gauge_delta());
        } else {
#ifndef NDEBUG
             std::ostringstream oss;
             oss << "@currRdfId=" << currRdfId << ", ud=" << ud << ", not enough super atk gauge (curr:" << currChd.super_atk_gauge().quota() << ", required:" << targetSkillConfig.super_atk_gauge_delta() << ") to use targetSkillId = " << targetSkillId;
             Debug::Log(oss.str(), DColor::Yellow);
#endif // !NDEBUG
            return false;
        }
    } else {
        if (targetSkillConfig.mp_delta() > currChd.mp()) {
            // notEnoughMp = true; // TODO
#ifndef NDEBUG
             std::ostringstream oss;
             oss << "@currRdfId=" << currRdfId << ", ud=" << ud << ", not enough mp to use targetSkillId=" << targetSkillId;
             Debug::Log(oss.str(), DColor::Yellow);
#endif // !NDEBUG
            return false;
        }
    }

 
    outSkillId = targetSkillId;
    outSkill = &(targetSkillConfig);

    nextChd->set_mp(currChd.mp() - targetSkillConfig.mp_delta());
    if (0 >= nextChd->mp()) {
        nextChd->set_mp(0);
    }

    int nextActiveSkillHit = 1;
    const BulletConfig& pivotBulletConfig = targetSkillConfig.hits(nextActiveSkillHit - 1);
    outPivotBc = &pivotBulletConfig;

    nextChd->set_active_skill_id(targetSkillId);
    nextChd->set_frames_to_recover(targetSkillConfig.recovery_frames());

    const Bullet* referenceBullet = nullptr;
    const BulletConfig* referenceBulletConfig = nullptr;
    if (addNewCharacterBulletToNextFrame(currRdfId, &currChd, currChdFacing, cc, currParalyzed, currEffInAir, outSkill, nextActiveSkillHit, outSkillId, nextRdf, referenceBullet, referenceBulletConfig, ud, currChd.bullet_team_id())) {
        nextChd->set_active_skill_hit(1 + pivotBulletConfig.simultaneous_multi_hit_cnt());
    }

    nextChd->set_ch_state(skillBoundChState);
    if (currChd.ch_state() == skillBoundChState && walkingAtkSet.count(currChd.ch_state())) {
        nextChd->set_frames_in_ch_state(pivotBulletConfig.active_anim_looping_rdf_offset()); 
    } else {
        nextChd->set_frames_in_ch_state(0); // Must reset "frames_in_ch_state()" here to handle the extreme case where a same skill, e.g. "Atk1", is used right after the previous one ended
    }
    if (nextChd->frames_invincible() < pivotBulletConfig.startup_invincible_frames()) {
        nextChd->set_frames_invincible(pivotBulletConfig.startup_invincible_frames());
    }
    {
        const int effActiveSkillHit = nextChd->active_skill_hit();
        bool omitSoftPushback = false;
        if (globalPrimitiveConsts->no_skill_hit() != effActiveSkillHit && effActiveSkillHit <= targetSkillConfig.hits_size()) {
            omitSoftPushback = targetSkillConfig.hits(effActiveSkillHit - 1).omit_soft_pushback();
        }
        if (!omitSoftPushback) {
            // Sliding/dashing pass-through is a per-character trait: putting it on the shared base dash/slide hits also
            // let BountyHunter's slide pass through opponents, which moved the TestCase14 charged shot onto the wrong side.
            switch (skillBoundChState) {
            case Sliding:
                omitSoftPushback = cc->sliding_omit_soft_pushback();
                break;
            case Dashing:
            case BackDashing:
                omitSoftPushback = cc->dashing_omit_soft_pushback();
                break;
            case InAirDashing:
            case InAirBackDashing:
                omitSoftPushback = cc->air_dashing_omit_soft_pushback();
                break;
            default:
                break;
            }
        }
        if (omitSoftPushback) {
            nextChd->set_frames_to_omit_soft_pushback(std::max(nextChd->frames_to_omit_soft_pushback(), targetSkillConfig.recovery_frames()));
        }
    }
/*
#ifndef NDEBUG
    std::ostringstream oss3;
    oss3 << "@currRdfId=" << currRdfId << ", ud=" << ud << " used targetSkillId=" << targetSkillId << " by [currVel=(" << currChd.vel_x() << "," << currChd.vel_y() << "), currMp=" << currChd.mp() << ", currChState=" << currChd.ch_state() << ", currFramesInChState=" << currChd.frames_in_ch_state() << ", currEffInAir=" << currEffInAir << "], [nextVel=(" << nextChd->vel_x() << ", " << nextChd->vel_y() << "), nextChState=" << nextChd->ch_state() << ", nextFramesInChState=" << nextChd->frames_in_ch_state() << ", nextPos=(" << nextChd->x() << ", " << nextChd->y() << ")], patternId=" << patternId << ", effDx=" << effDx << ", effDy=" << effDy;
    Debug::Log(oss3.str(), DColor::Orange);
#endif // !NDEBUG
*/
    return true;
}

bool BaseBattle::useInventorySlot(const int currRdfId, RenderFrame* nextRdf, const int slotArrIdx, const CharacterDownsync& currChd, const Vec3& currChdFacing, uint64_t ud, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CharacterDownsync* nextChd, bool currEffInAir, bool currParalyzed, int& outSkillId, const Skill*& outSkill, const BulletConfig*& outPivotBc) {
    outSkillId = globalPrimitiveConsts->no_skill();
    outSkill = nullptr;
    outPivotBc = nullptr;

    if (0 > slotArrIdx || slotArrIdx >= currChd.ivs_count()) return false;

    const InventorySlot& currSlot = currChd.inventory_slots(slotArrIdx);
    if (InventorySlotStockType::NoneIv == currSlot.stock_type()) return false;
    if (0 < currSlot.frames_to_recover()) return false;
    if (0 == currSlot.quota()) return false;

    const uint32_t adhocSkillId = currSlot.adhoc_skill_id();
    if (globalPrimitiveConsts->no_skill() == adhocSkillId) return false;

    if (!applySkillById(currRdfId, nextRdf, currChd, currChdFacing, ud, cc, chOverride, nextChd, currEffInAir, currParalyzed, adhocSkillId, outSkillId, outSkill, outPivotBc)) {
        return false;
    }

    InventorySlot* nextSlot = (slotArrIdx < nextChd->inventory_slots_size() ? nextChd->mutable_inventory_slots(slotArrIdx) : nextChd->add_inventory_slots());
    const uint32_t newQuota = (0 < nextSlot->quota() ? (nextSlot->quota() - 1) : 0);
    nextSlot->set_quota(newQuota);
    if (0 == newQuota) {
        nextSlot->set_adhoc_skill_id(globalPrimitiveConsts->no_skill());
    }

    return true;
}

bool BaseBattle::grantAdhocSkillToInventory(const uint32_t adhocSkillId, const int amount, CharacterDownsync* nextChd) {
    if (globalPrimitiveConsts->no_skill() == adhocSkillId) return false;

    auto slotIdxIt = inputPatternToSlotIndex.find(globalPrimitiveConsts->pattern_inventory_slot_d());
    if (slotIdxIt == inputPatternToSlotIndex.end()) return false;
    const int slotArrIdx = slotIdxIt->second;

    while (nextChd->inventory_slots_size() <= slotArrIdx) nextChd->add_inventory_slots();
    if (nextChd->ivs_count() <= slotArrIdx) {
        nextChd->set_ivs_count(slotArrIdx + 1);
        // [REMINDER] Redundant "NoneIv" terminator at the new count (frame-log cross-check convention).
        if (nextChd->ivs_count() < nextChd->inventory_slots_size()) {
            ClearInventorySlot(nextChd->mutable_inventory_slots(nextChd->ivs_count()));
        }
    }

    InventorySlot* slot = nextChd->mutable_inventory_slots(slotArrIdx);
    if (InventorySlotStockType::NoneIv == slot->stock_type()) {
        ClearInventorySlot(slot);
        slot->set_stock_type(InventorySlotStockType::QuotaIv);
    }

    /*
    One slot holds ONE kind of adhoc skill. Stacking the SAME skill is unbounded (each pickup adds "amount"),
    but a different skill is refused instead of silently overwriting what the player is carrying.
    */
    if (0 < slot->quota() && globalPrimitiveConsts->no_skill() != slot->adhoc_skill_id() && adhocSkillId != slot->adhoc_skill_id()) {
        return false;
    }

    slot->set_adhoc_skill_id(adhocSkillId);
    const uint32_t effAmount = static_cast<uint32_t>(0 < amount ? amount : 1);
    slot->set_quota(slot->quota() + effAmount);

    return true;
}

RefConst<Shape> BaseBattle::createCharacterCompoundShape(const CharacterConfig* cc) {
    const int32_t partCnt = cc->parts_size();
    JPH_ASSERT(0 < partCnt && partCnt <= cMaxCharacterParts);

    MutableCompoundShapeSettings settings;
    int32_t coreCapsuleCnt = 0;
    for (int32_t i = 0; i < partCnt; i++) {
        const CharacterPartConfig& part = cc->parts(i);
        JPH_ASSERT(part.part_idx() == (uint32_t)i); // [WARNING] part index MUST equal sub-shape index

        const float density = (part.has_collider_density() ? part.collider_density() : cDefaultChDensity);
        Vec3 pos(part.joint_offset_x(), part.joint_offset_y(), part.joint_offset_z());
        Quat rot(part.base_q_x(), part.base_q_y(), part.base_q_z(), part.base_q_w());
        Shape* child = nullptr;

        if (part.is_core_capsule()) {
            coreCapsuleCnt += 1;
            // The core capsule is the movement body; "core_capsule_offset_y" lifts it so that "chd.y" stays the FEET anchor.
            CapsuleShape* capsule = new CapsuleShape(cc->capsule_half_height(), cc->capsule_radius());
            capsule->SetDensity(cc->has_collider_density() ? cc->collider_density() : cDefaultChDensity);
            pos = Vec3(0, cc->core_capsule_offset_y(), 0);
            rot = Quat::sIdentity();
            child = capsule;
        } else {
            Vec3 halfExtent(part.box_half_size_x(), part.box_half_size_y(), globalPrimitiveConsts->default_half_thickness());
            float convexRadius = 0.5f * (halfExtent.GetX() + halfExtent.GetY());
            if (globalPrimitiveConsts->default_half_thickness() < convexRadius) {
                convexRadius = globalPrimitiveConsts->default_half_thickness(); // Required by the underlying body creation
            }
            BoxShape* box = new BoxShape(halfExtent, convexRadius);
            box->SetDensity(density);
            child = box;
        }

        settings.AddShape(pos, rot, child, makePartTag((uint32_t)i, tagRoleOfPartKind(part.kind())));
    }
    JPH_ASSERT(1 == coreCapsuleCnt); // exactly one part must supply the movement capsule

    Shape::ShapeResult shapeResult;
    MutableCompoundShape* compound = new MutableCompoundShape(settings, shapeResult);
    if (!shapeResult.IsValid()) {
        JPH_ASSERT(false, "createCharacterCompoundShape: invalid ShapeResult, see the comment above");
        delete compound;
        return nullptr;
    }
    return compound;
}

CH_COLLIDER_T* BaseBattle::createDefaultCharacterCollider(const CharacterConfig* cc, const Vec3Arg& newPos, const QuatArg& newRot, const uint64_t newUd, BodyInterface* inBodyInterface) {
    RefConst<Shape> chShape;
    if (0 < cc->parts_size()) {
        chShape = createCharacterCompoundShape(cc);
    }
    if (nullptr == chShape) {
        CapsuleShape* chShapeCenterAnchor = new CapsuleShape(cc->capsule_half_height(), cc->capsule_radius()); // lifecycle to be held by "RefConst<Shape> RotatedTranslatedShape::mInnerShape", will be destructed upon "~RotatedTranslatedShape()"
        RotatedTranslatedShape* chShapeRts = new RotatedTranslatedShape(Vec3(0, cc->capsule_half_height() + cc->capsule_radius(), 0), Quat::sIdentity(), chShapeCenterAnchor); // lifecycle to be held by "RefConst<Shape> CharacterBase::mShape", will be destructed upon "~CharacterBase()"
        chShape = chShapeRts;
    }

    Ref<CharacterSettings> settings = new CharacterSettings();
    settings->mMaxSlopeAngle = cMaxSlopeAngle;
    settings->mLayer = MyObjectLayers::MOVING;
    settings->mSupportingVolume = Plane(Vec3::sAxisY(), -cc->capsule_radius()); // Accept contacts that touch the lower sphere of the capsule
    settings->mEnhancedInternalEdgeRemoval = cEnhancedInternalEdgeRemoval;
    settings->mShape = chShape;
    settings->mMass = chShape->GetMassProperties().mMass;
    settings->mFriction = globalPrimitiveConsts->default_ch_friction();

    /* 
        [REMINDER] 
        
        The default "mLinearDamping" of "Character.mBodyID" is "0.05" and NOT overridable by the constructor "Character(...)" -- it doesn't bother me much because in "processInertiaWalking/processInertiaFlying" the velocity of a "Character" is constantly "re-pumped" to make "mLinearDamping = 0.05" negligible.
    */
    auto ret = new Character(settings, newPos, newRot, newUd, phySys);
	ret->AddToPhysicsSystem(EActivation::DontActivate, false);

    inBodyInterface->SetMotionQuality(ret->GetBodyID(), EMotionQuality::LinearCast);
    inBodyInterface->SetRestitution(ret->GetBodyID(), globalPrimitiveConsts->default_ch_restitution());
    if (0 < cc->parts_size()) {
        /*
        [WARNING] Manifold reduction merges contacts whose normals are close and keeps the FIRST hit's
        "mSubShapeID", so an arm plate flush with the body would report an arbitrary sub-shape. Per-part
        damage/absorb routing needs one manifold per sub-shape hit.
        */
        inBodyInterface->SetUseManifoldReduction(ret->GetBodyID(), false);
    }
    return ret;
}

BL_COLLIDER_T* BaseBattle::createDefaultBulletCollider(const BulletType blType, const ConvexShapeSettings* shapeSettings, const EMotionType immediateMotionType, const bool isSensor, const Vec3Arg& newPos, const QuatArg& newRot, BodyInterface* inBodyInterface) {
    BodyCreationSettings bodyCreationSettings(shapeSettings, safeDeactiviatedPosition, Quat::sIdentity(), immediateMotionType, MyObjectLayers::MOVING);
    bodyCreationSettings.mAllowDynamicOrKinematic = true;
    bodyCreationSettings.mLinearDamping = 0; // [TODO] The default is "0.05".
    bodyCreationSettings.mIsSensor = isSensor;
    bodyCreationSettings.mPosition = newPos;
    bodyCreationSettings.mRotation = newRot;
    bodyCreationSettings.mMotionQuality = EMotionQuality::LinearCast;
    Body* body = biNoLock->CreateBody(bodyCreationSettings);
    JPH_ASSERT(nullptr != body);
    
    return body;
}

TP_COLLIDER_T* BaseBattle::createDefaultTrapCollider(const Vec3Arg& newHalfExtent, const Vec3Arg& newPos, const QuatArg& newRot, const float newConvexRadius, const EMotionType immediateMotionType, const bool isSensor, const ObjectLayer immediateObjectLayer, BodyInterface* inBodyInterface) { 
    BoxShapeSettings* settings = new BoxShapeSettings(newHalfExtent, newConvexRadius); // transient, to be discarded after creating "body"
    BodyCreationSettings bodyCreationSettings(settings, newPos, newRot, immediateMotionType, immediateObjectLayer);
    bodyCreationSettings.mAllowDynamicOrKinematic = (EMotionType::Static == immediateMotionType ? false : true);
    bodyCreationSettings.mLinearDamping = 0; // The default is "0.05".
    bodyCreationSettings.mGravityFactor = 0; 
    bodyCreationSettings.mIsSensor = isSensor;
    bodyCreationSettings.mPosition = newPos;
    bodyCreationSettings.mRotation = newRot;
    bodyCreationSettings.mMotionQuality = EMotionQuality::Discrete;
    Body* body = biNoLock->CreateBody(bodyCreationSettings);
    JPH_ASSERT(nullptr != body);

    return body;
}

TP_COLLIDER_T* BaseBattle::createDefaultCompoundTrapCollider(const TrapConfigFromTiled* tpConfigFromTile, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const float halfThickness, const float newConvexRadius, const float newDensity, const Vec3Arg& newPos, const QuatArg& newRot, const EMotionType immediateMotionType, const bool isSensor, const ObjectLayer immediateObjectLayer) {
    auto calcAnchorAndRot = [](const SerializableConvexPolygon& poly, Vec3& outAnchor, Quat& outRot) {
        const int cnt = poly.points_size();
        float sx = 0.0f, sy = 0.0f;
        for (int i = 0; i < cnt; ++i) {
            sx += poly.points(i).x();
            sy += poly.points(i).y();
        }
        outAnchor = (0 < cnt) ? Vec3(sx / cnt, sy / cnt, 0) : Vec3::sZero();
        outRot = Quat::sIdentity();
        if (poly.is_box() && (0 != poly.box_q_x() || 0 != poly.box_q_y() || 0 != poly.box_q_z() || 0 != poly.box_q_w())) {
            outRot = Quat(poly.box_q_x(), poly.box_q_y(), poly.box_q_z(), poly.box_q_w());
        }
    };

    Vec3 primaryAnchor = Vec3::sZero();
    Quat primaryRot = Quat::sIdentity();
    if (tpConfigFromTile->has_colliding_section_override() && tpConfigFromTile->colliding_section_override().is_box()) {
        calcAnchorAndRot(tpConfigFromTile->colliding_section_override(), primaryAnchor, primaryRot);
    }

    MutableCompoundShapeSettings* compoundSettings = new MutableCompoundShapeSettings();
    BoxShapeSettings* primarySettings = new BoxShapeSettings(Vec3(immediateBoxHalfSizeX, immediateBoxHalfSizeY, halfThickness), newConvexRadius);
    primarySettings->mDensity = newDensity;
    compoundSettings->AddShape(Vec3::sZero(), Quat::sIdentity(), primarySettings);

    // Only the primary box carries mass so the body's centre of mass stays on the driven anchor;
    // the extra pieces still collide and are picked up by the trap's existing barrier attributes.
    constexpr float cExtraColliderDensity = 1.0e-4f;
    const float extraHalfThickness = std::min(halfThickness, std::max(0.01f, std::min(immediateBoxHalfSizeX, immediateBoxHalfSizeY)));
    const Quat invPrimaryRot = primaryRot.Conjugated();
    for (int i = 0; i < tpConfigFromTile->extra_colliding_sections_size(); ++i) {
        const SerializableConvexPolygon& poly = tpConfigFromTile->extra_colliding_sections(i);
        const int cnt = poly.points_size();
        if (cnt < 3) continue;

        Vec3 extraAnchor;
        Quat extraRot;
        calcAnchorAndRot(poly, extraAnchor, extraRot);
        const Vec3 relPos = invPrimaryRot * (extraAnchor - primaryAnchor);
        const Quat relRot = invPrimaryRot * extraRot;

        if (poly.is_box()) {
            float minX = FLT_MAX, maxX = -FLT_MAX, minY = FLT_MAX, maxY = -FLT_MAX;
            for (int j = 0; j < cnt; ++j) {
                minX = std::min(minX, poly.points(j).x());
                maxX = std::max(maxX, poly.points(j).x());
                minY = std::min(minY, poly.points(j).y());
                maxY = std::max(maxY, poly.points(j).y());
            }
            const float xHalfExtent = 0.5f * (maxX - minX);
            const float yHalfExtent = 0.5f * (maxY - minY);
            float convexRadius = (xHalfExtent + yHalfExtent) * 0.5f;
            if (globalPrimitiveConsts->default_barrier_half_thickness() < convexRadius) {
                convexRadius = globalPrimitiveConsts->default_barrier_half_thickness();
            }
            BoxShapeSettings* extraSettings = new BoxShapeSettings(Vec3(xHalfExtent, yHalfExtent, extraHalfThickness), convexRadius);
            extraSettings->mDensity = cExtraColliderDensity;
            compoundSettings->AddShape(relPos, relRot, extraSettings);
        } else {
            std::vector<Vec3> parsedPoints;
            parsedPoints.reserve(2 * cnt);
            for (int j = 0; j < cnt; ++j) {
                parsedPoints.push_back(Vec3(poly.points(j).x() - extraAnchor.GetX(), poly.points(j).y() - extraAnchor.GetY(), +extraHalfThickness));
            }
            for (int j = 0; j < cnt; ++j) {
                parsedPoints.push_back(Vec3(poly.points(j).x() - extraAnchor.GetX(), poly.points(j).y() - extraAnchor.GetY(), -extraHalfThickness));
            }
            ConvexHullShapeSettings* extraSettings = new ConvexHullShapeSettings(parsedPoints.data(), (int)parsedPoints.size());
            extraSettings->mDensity = cExtraColliderDensity;
            compoundSettings->AddShape(relPos, relRot, extraSettings);
        }
    }

    BodyCreationSettings bodyCreationSettings(compoundSettings, newPos, newRot, immediateMotionType, immediateObjectLayer);
    bodyCreationSettings.mAllowDynamicOrKinematic = (EMotionType::Static == immediateMotionType ? false : true);
    bodyCreationSettings.mLinearDamping = 0;
    bodyCreationSettings.mGravityFactor = 0;
    bodyCreationSettings.mIsSensor = isSensor;
    bodyCreationSettings.mPosition = newPos;
    bodyCreationSettings.mRotation = newRot;
    bodyCreationSettings.mMotionQuality = EMotionQuality::Discrete;
    Body* body = biNoLock->CreateBody(bodyCreationSettings);
    JPH_ASSERT(nullptr != body);
    return body;
}

TR_COLLIDER_T* BaseBattle::createDefaultTriggerCollider(const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const float newConvexRadius, const Vec3Arg& newPos, const QuatArg& newRot, BodyInterface* inBodyInterface) {
    Vec3 halfExtent(immediateBoxHalfSizeX, immediateBoxHalfSizeY, globalPrimitiveConsts->default_half_thickness());
    BoxShapeSettings* settings = new BoxShapeSettings(halfExtent, newConvexRadius); // transient, to be discarded after creating "body"
    BodyCreationSettings bodyCreationSettings(settings, safeDeactiviatedPosition, Quat::sIdentity(), EMotionType::Static, MyObjectLayers::NON_MOVING);
    bodyCreationSettings.mLinearDamping = 0;
    bodyCreationSettings.mGravityFactor = 0; 
    bodyCreationSettings.mIsSensor = true;
    bodyCreationSettings.mPosition = newPos;
    bodyCreationSettings.mRotation = newRot;
    Body* body = biNoLock->CreateBody(bodyCreationSettings);
    JPH_ASSERT(nullptr != body);

    inBodyInterface->SetMotionQuality(body->GetID(), EMotionQuality::Discrete);

    return body;
}

TR_COLLIDER_T* BaseBattle::createDefaultPickableCollider(const uint32_t pType, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const float newConvexRadius, const Vec3Arg& newPos, const QuatArg& newRot, BodyInterface* inBodyInterface) {
    Vec3 halfExtent(immediateBoxHalfSizeX, immediateBoxHalfSizeY, globalPrimitiveConsts->default_half_thickness());
    BoxShapeSettings* settings = new BoxShapeSettings(halfExtent, newConvexRadius); // transient, to be discarded after creating "body"
    BodyCreationSettings bodyCreationSettings(settings, safeDeactiviatedPosition, Quat::sIdentity(), EMotionType::Dynamic, MyObjectLayers::MOVING);
    bodyCreationSettings.mLinearDamping = 0;
    bodyCreationSettings.mGravityFactor = 1.0f; // [TODO] Make it customizable 
    bodyCreationSettings.mIsSensor = false;
    bodyCreationSettings.mPosition = newPos;
    bodyCreationSettings.mRotation = newRot;
    Body* body = biNoLock->CreateBody(bodyCreationSettings);
    JPH_ASSERT(nullptr != body);

    inBodyInterface->SetMotionQuality(body->GetID(), EMotionQuality::Discrete);

    return body;
}

NON_CONTACT_CONSTRAINT_T* BaseBattle::createDefaultNonContactConstraint(const EConstraintType nonContactConstraintType, const EConstraintSubType nonContactConstraintSubType, Body* inBody1, Body* inBody2, JPH::ConstraintSettings* inConstraintSettings) {
    JPH_ASSERT(nullptr != inBody1);
    JPH_ASSERT(nullptr != inBody2);
    switch (nonContactConstraintType) {
    case EConstraintType::TwoBodyConstraint: {
        switch (nonContactConstraintSubType) {
        case EConstraintSubType::MvSpin: {
            const uint64_t ud1 = inBody1->GetUserData();
            const uint64_t ud2 = inBody2->GetUserData();
            const MovementWithSpinConstraintSettings* castedInSettings = static_cast<MovementWithSpinConstraintSettings*>(inConstraintSettings);
            MovementWithSpinConstraint* constraint = new MovementWithSpinConstraint(*inBody1, *inBody2, *castedInSettings);
            NON_CONTACT_CONSTRAINT_T* ret = new NON_CONTACT_CONSTRAINT_T(constraint, ud1, ud2);
            return ret;
        }
        default:
            break;
        }
        break;
    }
    default:
        break;
    }
    return nullptr;
}

void BaseBattle::calcChdShapeByChState(const CharacterState chState, const uint64_t groundUd, const CharacterConfig* cc, float& outCapsuleRadius, float& outCapsuleHalfHeight) {
    if (0 < cc->parts_size()) {
        /*
        [REMINDER] For multipart characters the capsule is the core TORSO part and its size is fixed for the
        whole battle (the compound shape is never resized), hence the per-state variants must not apply.
        */
        outCapsuleRadius = cc->capsule_radius();
        outCapsuleHalfHeight = cc->capsule_half_height();
        return;
    }

    switch (chState) {
    case LayDown1:
    case GetUp1:
        outCapsuleRadius = cc->lay_down_capsule_radius();
        outCapsuleHalfHeight = cc->lay_down_capsule_half_height();
        break;
    case Dying:
        outCapsuleRadius = cc->dying_capsule_radius();
        outCapsuleHalfHeight = cc->dying_capsule_half_height();
        break;
    case BlownUp1:
    case InAirIdle1NoJump:
    case InAirIdle1ByJump:
    case InAirIdle2ByJump:
    case InAirIdle1ByWallJump:
    case InAirWalking:
    case InAirAtk1:
    case OnWallIdle1:
    case OnWallAtk1:
    case Sliding:
    case Dashing:
        outCapsuleRadius = cc->shrinked_capsule_radius();
        outCapsuleHalfHeight = cc->shrinked_capsule_half_height();
        break;
    case Dimmed:
        if (0 != cc->dimmed_capsule_radius() && 0 != cc->dimmed_capsule_half_height()) {
            outCapsuleRadius = cc->dimmed_capsule_radius();
            outCapsuleHalfHeight = cc->dimmed_capsule_half_height();
        } else {
            outCapsuleRadius = cc->capsule_radius();
            outCapsuleHalfHeight = cc->capsule_half_height();
        }
        break;
    case InAirIdle1BySlipJump:
        outCapsuleRadius = cc->shrinked_capsule_radius() * globalPrimitiveConsts->default_slipjump_x_shrink_factor(); // [REMINDER] Why is this needed? When a character straddles a StairsN/Slipjumpable(ground) and a regular obstacle, its slipjumping capsule should avoid colliding with the regular obstacle.
        outCapsuleHalfHeight = cc->shrinked_capsule_half_height(); 
        break;
    case CrouchIdle1:
    case CrouchAtk1:
    case CrouchAtked1:
        outCapsuleRadius = cc->shrinked_capsule_radius();
        outCapsuleHalfHeight = cc->shrinked_capsule_half_height() * globalPrimitiveConsts->default_crouching_y_shrink_factor(); // [REMINDER] Why is this needed? When slip jumping there's often no "relative y-axis velocity between character and the slippable platform", thus without a shape change we might NOT invoke the expected "OnContactValidate".
        break;
    case AdhocBomb:
        if (0 == groundUd) {
            // i.e. an air throw
            outCapsuleRadius = cc->shrinked_capsule_radius();
            outCapsuleHalfHeight = cc->shrinked_capsule_half_height();
        } else {
            outCapsuleRadius = cc->capsule_radius();
            outCapsuleHalfHeight = cc->capsule_half_height();
        }
        break;
    case Atked1:
        if (0 == groundUd) {
            // i.e. InAirAtked1
            outCapsuleRadius = cc->shrinked_capsule_radius();
            outCapsuleHalfHeight = cc->shrinked_capsule_half_height();
        } else {
            outCapsuleRadius = cc->capsule_radius();
            outCapsuleHalfHeight = cc->capsule_half_height();
        }
    default:
        outCapsuleRadius = cc->capsule_radius();
        outCapsuleHalfHeight = cc->capsule_half_height();
        break;
    }
}

void BaseBattle::stepSingleChdState(const int currRdfId, const RenderFrame* currRdf, RenderFrame* nextRdf, StepResult* stepResult, const float dt, const uint64_t ud, const uint64_t udt, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CH_COLLIDER_T* single, const CharacterDownsync& currChd, const bool currIsFlying, CharacterDownsync* nextChd, bool& groundBodyIsChCollider, bool& isDead, bool& cvOnWall, bool& cvSupported, bool& cvInAir, bool& inJumpStartupOrJustEnded, CharacterBase::EGroundState& cvGroundState, InputInducedMotion* inputInducedMotion, uint64_t& outClosestOffenderUd, int& outClosestOffenderBulletTeamId, float& outClosestOffenderScore, Vec3& outClosestOffenderPosDiff, Quat& outNextChdQ, Vec3& outNextChdFacing) {
    const BodyID bodyID = single->GetBodyID();

    RVec3 newPos;
    Quat newRot;
    single->GetPositionAndRotation(newPos, newRot, false);
    auto newOverallVel = single->GetLinearVelocity(false);

    calcChdFacing(*nextChd, outNextChdQ, outNextChdFacing);

    CharacterContactPushbackCollector collector(currRdfId, nextRdf, biNoLock, ud, udt, bodyID, &currChd, cc, nextChd, single->GetUp(), newPos, this, inputInducedMotion, currIsFlying, outNextChdFacing); // Aggregates "CharacterBase.mGroundXxx" properties in a same "KernelThread"
    
    bool inJumpStartup = isInJumpStartup(*nextChd, cc);
    bool inBlownUpStartup = isInBlownUpStartup(currChd, cc);
    inJumpStartupOrJustEnded = (inJumpStartup || isJumpStartupJustEnded(currChd, nextChd, cc));
    uint32_t                newEffDebuffSpeciesId = globalPrimitiveConsts->terminating_debuff_species_id();
    int                     newEffDamage = 0;
    bool                    newEffAtked = false;
    bool                    newEffBlownUp = false;
    int                     oldEffFramesToRecover = nextChd->frames_to_recover();
    int                     newEffFramesToRecover = oldEffFramesToRecover;
    int                     newEffDef1QuotaReduction = 0;
    float                   newEffPushbackVelX = globalPrimitiveConsts->no_lock_vel();
    float                   newEffPushbackVelY = globalPrimitiveConsts->no_lock_vel();
    const DebuffConfig*     entryElementalDebuff = findActiveElementalDebuffConfig(*nextChd);
    const bool              entryFrozen = (nullptr != entryElementalDebuff && DebuffType::FrozenPositionLocked == entryElementalDebuff->type());
    const bool              entryParalyzed = (nullptr != entryElementalDebuff && DebuffType::PositionLockedOnly == entryElementalDebuff->type());
    const bool              victimNextWasCrouchingBeforeHit = isCrouching(nextChd->ch_state(), cc);

    /*
    [REMINDER] Multipart characters aggregate all raw contacts of the same bullet per peer slot before deciding
    "shield absorbed" vs "hurtbox damaged". A shield captures its evidence with precedence over hurtboxes; otherwise
    the highest damage_yield_pct captures it, and equal-yield ties keep the first-arriving record. Holder records
    arrive one per manifold in nondeterministic order.
    */
    const Shape* selfChShape = single->GetShape();
    const bool selfIsMultipart = (nullptr != selfChShape && EShapeType::Compound == selfChShape->GetType());
    const CompoundShape* selfCompound = (selfIsMultipart ? static_cast<const CompoundShape*>(selfChShape) : nullptr);
    constexpr int32_t cMaxBlVerdictCnt = 32;
    /*
    The per-peer verdict tables below are array-backed maps keyed by "peerUd" instead of
    "std::unordered_map" or a pooled "absl::flat_hash_map". Distinct
    peers per character per frame are single-digit and capped at 32 -- team/invincibility/type-pair/layer filters keep
    occupancy low -- so the contiguous linear scan costs less than a hash probe and zero heap traffic.
    */
    uint64_t blVerdictUds[cMaxBlVerdictCnt];
    int32_t blVerdictYields[cMaxBlVerdictCnt];
    bool blVerdictAbsorbs[cMaxBlVerdictCnt];
    struct BlVerdictEvidence {
        BodyID peerBodyID;
        SubShapeID peerSubShapeID;
        Vec3 worldSpaceNorm;
        ContactPoints contactPoints;
    };
    // Representative contact record selected for each bullet verdict slot.
    BlVerdictEvidence blVerdictEvidence[cMaxBlVerdictCnt];
    int32_t blVerdictCnt = 0;

    uint64_t pickupVerdictUds[cMaxBlVerdictCnt];
    int32_t pickupVerdictCnt = 0;

    uint64_t chGroundVerdictUds[cMaxBlVerdictCnt];
    bool chGroundVerdictLegs[cMaxBlVerdictCnt];
    int32_t chGroundVerdictCnt = 0;

    constexpr int32_t cMaxDeferredGroundHitCnt = 32;
    uint64_t deferredGroundHitUds[cMaxDeferredGroundHitCnt];
    uint64_t deferredGroundHitUdts[cMaxDeferredGroundHitCnt];
    BodyID deferredGroundHitBodyIDs[cMaxDeferredGroundHitCnt];
    SubShapeID deferredGroundHitPeerSubShapeIDs[cMaxDeferredGroundHitCnt];
    Vec3 deferredGroundHitPeerPos[cMaxDeferredGroundHitCnt];
    Vec3 deferredGroundHitNorms[cMaxDeferredGroundHitCnt];
    int32_t deferredGroundHitCnt = 0;

    auto itCollisionHolder = transientUdToCollisionUdHolder.find(ud);
    CollisionUdHolder_ThreadSafe* holder = (itCollisionHolder != transientUdToCollisionUdHolder.end()) ? itCollisionHolder->second : nullptr;

    // [REMINDER] The contact this rdf with the body the character stood on last rdf, captured during the traversal below
    // regardless of the ground/wall candidacy thresholds: a tilted corner normal (e.g. (0.80, 0.60)) is neither a ground
    // nor a wall candidate, so "collector.mGroundNormal"/"collector.mWallNormal" cannot answer "is that corner still
    // touching me?". A contact normal is unit-length, hence "prevGroundNorm.IsNearZero()" means "no such contact this rdf".
    const uint64_t prevGroundUd = currChd.ground_ud();
    const Vec3 collectorUp = single->GetUp();
    Vec3 prevGroundNorm = (0 != prevGroundUd
        ? Vec3(currChd.ground_norm_x(), currChd.ground_norm_y(), currChd.ground_norm_z())
        : Vec3::sZero());
    // The reattachment fallback below can keep the saved ground body when the collector accepted no ground this rdf,
    // so remember the subshape ID of a same-rdf contact with that body instead of reusing the collector's
    // body-specific subshape ID.
    BodyID prevGroundBodyID;
    SubShapeID prevGroundBodySubShapeID;
    float prevGroundContactDot = -FLT_MAX;
    bool prevGroundBodySubShapeIDCaptured = false;

    bool shouldGrantDodgeFrames = false;
    // Resolved by the predicate from "currChd" (whose skill fields are the ones it validated), reused for the velocity below instead of
    // looking the skill up again from "nextChd", whose "active_skill_id/hit" may already be cleared at this point.
    const BulletConfig* dodgeBulletConfig = nullptr;
    if (nullptr != holder) {
        uint64_t udRhs;
        ContactPoints contactPointsLhs;
        Vec3 worldSpaceNormIntoPeer;
        BodyID peerBodyID;
        SubShapeID peerSubShapeID;
        SubShapeID selfSubShapeID;
        int holderCnt = holder->GetCnt_Realtime();
        for (int j = 0; j < holderCnt; ++j) {
            if (!holder->GetUd_NotThreadSafe(j, udRhs, contactPointsLhs, worldSpaceNormIntoPeer, peerBodyID, peerSubShapeID, selfSubShapeID)) continue;
            uint64_t udtRhs = getUDT(udRhs);

            // [WARNING] Holder slot order is nondeterministic (filled from the threaded "OnContactCommon"); strict ">"
            // keeps a more supporting normal but retains the first-arriving evidence when dot products tie.
            if (0 != prevGroundUd && udRhs == prevGroundUd) {
                const Vec3 normIntoCh = -worldSpaceNormIntoPeer;
                const float normIntoChUpDot = normIntoCh.Dot(collectorUp);
                if (normIntoChUpDot > prevGroundNorm.Dot(collectorUp)) {
                    prevGroundNorm = normIntoCh;
                }
                // Best-aligned contact then subshape-ID tie-break keeps the pick order-independent.
                if (!prevGroundBodySubShapeIDCaptured || normIntoChUpDot > prevGroundContactDot
                    || (normIntoChUpDot == prevGroundContactDot && peerSubShapeID.GetValue() < prevGroundBodySubShapeID.GetValue())) {
                    prevGroundBodySubShapeIDCaptured = true;
                    prevGroundContactDot = normIntoChUpDot;
                    prevGroundBodyID = peerBodyID;
                    prevGroundBodySubShapeID = peerSubShapeID;
                }
            }

            if (UDT_BL == udtRhs) {
                /*
                [WARNING]

                Bullets whose "JPH::Body" instances with "EMotionType::Dynamic" might've already been deflected during "phySys->Update(...)" and thus could escape "per-character-NarrowPhase-collision-detection", i.e. we MUST capture damage dealing hits in BroadPhase!
                */
                if (!shouldGrantDodgeFrames) {
                    auto itPeerCurrBl = transientUdToCurrBl.find(udRhs);
                    const Bullet* peerCurrBl = (itPeerCurrBl != transientUdToCurrBl.end()) ? itPeerCurrBl->second : nullptr;
                    shouldGrantDodgeFrames = (nullptr != peerCurrBl && shouldGrantDodgeByBulletHit(currChd, udt, *peerCurrBl, cc, &dodgeBulletConfig));
                }

                int32_t slot = -1;
                for (int32_t m = 0; m < blVerdictCnt; m++) {
                    if (blVerdictUds[m] == udRhs) {
                        slot = m;
                        break;
                    }
                }
                bool captureEvidence = false;
                if (0 > slot) {
                    if (blVerdictCnt >= cMaxBlVerdictCnt) continue;
                    slot = blVerdictCnt++;
                    blVerdictUds[slot] = udRhs;
                    blVerdictYields[slot] = (selfIsMultipart ? 0 : 100);
                    blVerdictAbsorbs[slot] = false;
                    captureEvidence = true;
                }

                if (selfIsMultipart && nullptr != selfCompound) {
                    uint32_t subIdx = 0, role = 0;
                    decodePartTag(selfCompound, selfSubShapeID, subIdx, role);
                    if (2 == role) {
                        if (!blVerdictAbsorbs[slot]) {
                            blVerdictAbsorbs[slot] = true;
                            captureEvidence = true;
                        }
                    } else if (1 == role) {
                        const int32_t partYield = (subIdx < (uint32_t)cc->parts_size() ? cc->parts(subIdx).damage_yield_pct() : 0);
                        if (partYield > blVerdictYields[slot]) {
                            blVerdictYields[slot] = partYield;
                            if (!blVerdictAbsorbs[slot]) captureEvidence = true;
                        }
                    }
                }
                if (captureEvidence) {
                    BlVerdictEvidence& evidence = blVerdictEvidence[slot];
                    evidence.peerBodyID = peerBodyID;
                    evidence.peerSubShapeID = peerSubShapeID;
                    evidence.worldSpaceNorm = worldSpaceNormIntoPeer;
                    evidence.contactPoints = contactPointsLhs;
                }
                continue;
            }

            if (selfIsMultipart && nullptr != selfCompound) {
                uint32_t subIdx = 0, role = 0;
                decodePartTag(selfCompound, selfSubShapeID, subIdx, role);
                int32_t groundSlot = -1;
                for (int32_t m = 0; m < chGroundVerdictCnt; m++) {
                    if (chGroundVerdictUds[m] == udRhs) {
                        groundSlot = m;
                        break;
                    }
                }
                if (0 > groundSlot && chGroundVerdictCnt < cMaxBlVerdictCnt) {
                    groundSlot = chGroundVerdictCnt++;
                    chGroundVerdictUds[groundSlot] = udRhs;
                    chGroundVerdictLegs[groundSlot] = false;
                }
                if (0 <= groundSlot && 3 == role) chGroundVerdictLegs[groundSlot] = true;
            }

            if (UDT_TRIGGER == udtRhs) {
                if (UDT_PLAYER == udt) {
                    const Trigger* currTrigger = transientUdToCurrTrigger.at(udRhs);
                    Trigger* nextTrigger = transientUdToNextTrigger.at(udRhs);
                    // [WARNING] Decrement of "quota" will be done in "stepSingleIndiWaveNpcSpawner/stepOtherSingleTriggerState" for thread-safety
                    if (globalPrimitiveConsts->trts().by_movement() == currTrigger->trt() && TriggerState::TrReady == nextTrigger->state()) {
                        // [WARNING] Other criteria checked in "validateLhsCharacterContact(const CharacterDownsync* lhsCurrChd, const Trigger* rhsCurrTrigger)".
                        nextTrigger->set_main_cycle_mask_to_fulfill(0);
#ifndef NDEBUG
                        std::ostringstream oss;
                        oss << "@currRdfId=" << currRdfId << ", character ud=" << ud << ", bodyId=" << single->GetBodyID().GetIndexAndSequenceNumber() << " pre-fulfilled by_movement trigger id=" << currTrigger->id() << std::endl;
                        Debug::Log(oss.str(), DColor::Orange);
#endif
                    } else if (globalPrimitiveConsts->trts().by_pattern_f() == currTrigger->trt() && TriggerState::TrReady == nextTrigger->state()) {
                        if (inputInducedMotion->patternFTriggered) {
                            nextTrigger->set_main_cycle_mask_to_fulfill(0);
                            // [WARNING] Other criteria checked in "validateLhsCharacterContact(const CharacterDownsync* lhsCurrChd, const Trigger* rhsCurrTrigger)".
#ifndef NDEBUG
                            std::ostringstream oss;
                            oss << "@currRdfId=" << currRdfId << ", character ud=" << ud << ", bodyId=" << single->GetBodyID().GetIndexAndSequenceNumber() << " pre-fulfilled pattern_f trigger id=" << currTrigger->id() << std::endl;
                            Debug::Log(oss.str(), DColor::Orange);
#endif
                        } else {
                            const uint32_t slotIdx = mNextRdfPreparedTriggerUdCnt.fetch_add(1, std::memory_order_relaxed);
                            if (slotIdx >= static_cast<uint32_t>(stepResult->prepared_trigger_uds_size())) {
                                reportPreallocationOverflow("PreparedTriggerUd");
                                --mNextRdfPreparedTriggerUdCnt;
                            } else {
                                stepResult->set_prepared_trigger_uds(slotIdx, udRhs);
                            }
                        }
                    } else if (TRT_REFLECTING_POOL == currTrigger->trt() && TriggerState::TrReady == nextTrigger->state() && 0 < nextTrigger->quota()) {
                        // In-range Pattern-F prompt. F only records an open request; the single-threaded tail decides the
                        // owner (lowest player UD on ties) and opens the window in the Trigger fields, so the result is
                        // deterministic and rollback-safe without another frame field.
                        const uint32_t preparedSlot = mNextRdfPreparedTriggerUdCnt.fetch_add(1, std::memory_order_relaxed);
                        if (preparedSlot >= static_cast<uint32_t>(stepResult->prepared_trigger_uds_size())) {
                            reportPreallocationOverflow("PreparedTriggerUd");
                            --mNextRdfPreparedTriggerUdCnt;
                        } else {
                            stepResult->set_prepared_trigger_uds(preparedSlot, udRhs);
                        }
                        // Record proximity for every in-range alive player; the single-threaded tail checks the raw F
                        // bit in that player's command (more robust than relying on pattern precedence/edge flags).
                        if (CharacterState::Dying != nextChd->ch_state()) {
                            const int reqSlot = mNextRdfShopOpenCnt.fetch_add(1, std::memory_order_relaxed);
                            if (reqSlot >= REFLECTING_POOL_OPEN_REQUEST_CAPACITY) {
                                --mNextRdfShopOpenCnt;
                            } else {
                                pendingShopOpens[reqSlot].triggerUd = udRhs;
                                pendingShopOpens[reqSlot].playerUd = ud;
                            }
                        }
                    }
                }
            } else if (UDT_PLAYER == udt && UDT_PICKABLE == udtRhs && CharacterState::Dying != nextChd->ch_state()) {
                bool alreadyRecorded = false;
                for (int32_t k = 0; k < pickupVerdictCnt; ++k) {
                    if (pickupVerdictUds[k] == udRhs) { alreadyRecorded = true; break; }
                }
                if (!alreadyRecorded) {
                    if (pickupVerdictCnt < cMaxBlVerdictCnt) {
                        pickupVerdictUds[pickupVerdictCnt++] = udRhs;
                    } else {
                        reportPreallocationOverflow("Pickable");
                    }
                }
            } else {
                bool shouldSkipGroundOrWallCollection = false;
                if (UDT_PLAYER == udtRhs || UDT_NPC == udtRhs) {
                    const CharacterDownsync* rhsCurrChd = immutableCurrChdPtrFromUd(udtRhs, udRhs);
                    if (nullptr != rhsCurrChd) {
                        if (currChd.bullet_team_id() == rhsCurrChd->bullet_team_id()) {
                            shouldSkipGroundOrWallCollection = true;
                        }
                        if (invincibleSet.count(currChd.ch_state()) || invincibleSet.count(rhsCurrChd->ch_state())) {
                            shouldSkipGroundOrWallCollection = true;
                        }
                        const CharacterConfig* rhsCc = getCc(rhsCurrChd->species_id());
                        if (nullptr != rhsCc && 0 < rhsCc->parts_size()) {
                            auto rhsColliderIt = transientUdToChCollider.find(udRhs);
                            if (rhsColliderIt != transientUdToChCollider.end() && nullptr != rhsColliderIt->second) {
                                const CharacterPartConfig* rhsPart = partConfigOfSubShape(rhsCc, rhsColliderIt->second->GetShape(), peerSubShapeID);
                                if (nullptr != rhsPart && !partServesAsGroundOrWall(*rhsPart)) {
                                    shouldSkipGroundOrWallCollection = true;
                                }
                            }
                        }
                    }
                }
                if (!shouldSkipGroundOrWallCollection) {
                    Vec3 peerPos(newPos);
                    if (0 < contactPointsLhs.size()) {
                        Vec3 peerPosAdds(0, 0, 0);
                        int peerAddsCnt = 0;
                        for (int k = 0; k < contactPointsLhs.size(); ++k) {
                            peerPosAdds += contactPointsLhs.at(k);
                            peerAddsCnt += 1;
                        }
                        peerPos += peerPosAdds / peerAddsCnt;
                    }
#ifndef NDEBUG
                    /*
                    if (InAirIdle1BySlipJump == nextChd->ch_state()) {
                        std::ostringstream oss;
                        oss << "@currRdfId=" << currRdfId << ", stepSingleChdState/AddHit/ud=" << ud << ": adding hit from udRhs=" << udRhs << ", worldSpaceNormIntoPeer=(" << worldSpaceNormIntoPeer.GetX() << "," << worldSpaceNormIntoPeer.GetY() << ")";
                        Debug::Log(oss.str(), DColor::Yellow);
                    }
                    if (transientUdToStairsP.count(udRhs)) {
                        std::ostringstream oss;
                        oss << "@currRdfId=" << currRdfId << ", stepSingleChdState/AddHit/ud=" << ud << ": adding hit from udRhs=" << udRhs << ", worldSpaceNormIntoPeer=(" << worldSpaceNormIntoPeer.GetX() << "," << worldSpaceNormIntoPeer.GetY() << ")";
                        Debug::Log(oss.str(), DColor::Yellow);
                    }
                    */
#endif
                    if (selfIsMultipart) {
                        if (deferredGroundHitCnt < cMaxDeferredGroundHitCnt) {
                            const int32_t dSlot = deferredGroundHitCnt++;
                            deferredGroundHitUds[dSlot] = udRhs;
                            deferredGroundHitUdts[dSlot] = udtRhs;
                            deferredGroundHitBodyIDs[dSlot] = peerBodyID;
                            deferredGroundHitPeerSubShapeIDs[dSlot] = peerSubShapeID;
                            deferredGroundHitPeerPos[dSlot] = peerPos;
                            deferredGroundHitNorms[dSlot] = worldSpaceNormIntoPeer;
                        }
                    } else {
                        collector.AddHit(udRhs, udtRhs, peerBodyID, peerSubShapeID, peerPos, worldSpaceNormIntoPeer, false, false);
                    }
                }
            }
        }
    }

    for (int32_t k = 0; k < pickupVerdictCnt; ++k) {
        const uint64_t pickableUd = pickupVerdictUds[k];
        auto currPkIt = transientUdToCurrPickable.find(pickableUd);
        if (currPkIt == transientUdToCurrPickable.end()) continue;
        const Pickable* currPk = currPkIt->second;
        const uint32_t pickupType = currPk->pickup_type();
        if (globalPrimitiveConsts->pkts().hp_small() == pickupType) {
            const PickableConfig& pkConfig = globalConfigConsts->pickable_configs().at(pickupType);
            const int effHeal = calcHpSmallHealAmount(*nextChd, pkConfig.amount_1());
            const int effMaxHp = calcEffectiveMaxHp(cc, *nextChd);
            int newHp = nextChd->hp() + effHeal;
            if (newHp > effMaxHp) newHp = effMaxHp;
            nextChd->set_hp(newHp);
        } else if (globalPrimitiveConsts->pkts().mp_small() == pickupType) {
            const PickableConfig& pkConfig = globalConfigConsts->pickable_configs().at(pickupType);
            int newMp = nextChd->mp() + pkConfig.amount_1();
            if (newMp > cc->mp()) newMp = cc->mp();
            nextChd->set_mp(newMp);
        } else {
            auto pkConfigIt = globalConfigConsts->pickable_configs().find(pickupType);
            if (pkConfigIt != globalConfigConsts->pickable_configs().end() && pkConfigIt->second.has_grants_adhoc_skill_id()) {
                const PickableConfig& pkConfig = pkConfigIt->second;
                const int amount = (0 < pkConfig.amount_1() ? pkConfig.amount_1() : 1);
                grantAdhocSkillToInventory(pkConfig.grants_adhoc_skill_id(), amount, nextChd);
            }
        }
        addPkConsumedToNextFrame(currRdfId, nextRdf, currPk, ud);
    }

    if (nullptr != holder && !shouldGrantDodgeFrames) {
        for (int32_t m = 0; m < blVerdictCnt; m++) {
            const BlVerdictEvidence& evidence = blVerdictEvidence[m];
            bool shouldSkipGroundServing = true;
            bool shouldSkipWallServing = true;
            handleLhsCharacterCollisionWithRhsBullet(currRdfId, nextRdf, ud, udt, &currChd, currIsFlying, nextChd, outNextChdFacing,
                blVerdictUds[m], UDT_BL, evidence.contactPoints, blVerdictYields[m], blVerdictAbsorbs[m],
                newEffDebuffSpeciesId, newEffDamage, newEffAtked, newEffBlownUp, newEffFramesToRecover, newEffDef1QuotaReduction, newEffPushbackVelX, newEffPushbackVelY, outClosestOffenderUd, outClosestOffenderBulletTeamId, outClosestOffenderScore, outClosestOffenderPosDiff, shouldSkipGroundServing, shouldSkipWallServing);
            if (!shouldSkipGroundServing || !shouldSkipWallServing) {
                Vec3 peerPos(newPos);
                if (0 < evidence.contactPoints.size()) {
                    Vec3 peerPosAdds(0, 0, 0);
                    int peerAddsCnt = 0;
                    for (int k = 0; k < evidence.contactPoints.size(); ++k) {
                        peerPosAdds += evidence.contactPoints.at(k);
                        peerAddsCnt += 1;
                    }
                    peerPos += peerPosAdds / peerAddsCnt;
                }
                collector.AddHit(blVerdictUds[m], UDT_BL, evidence.peerBodyID, evidence.peerSubShapeID, peerPos, evidence.worldSpaceNorm, shouldSkipGroundServing, shouldSkipWallServing);
            }
        }
    }

    if (selfIsMultipart) {
        for (int32_t m = 0; m < deferredGroundHitCnt; m++) {
            bool canServeAsGround = false;
            for (int32_t n = 0; n < chGroundVerdictCnt; n++) {
                if (chGroundVerdictUds[n] == deferredGroundHitUds[m]) {
                    canServeAsGround = chGroundVerdictLegs[n];
                    break;
                }
            }
            collector.AddHit(deferredGroundHitUds[m], deferredGroundHitUdts[m], deferredGroundHitBodyIDs[m], deferredGroundHitPeerSubShapeIDs[m], deferredGroundHitPeerPos[m], deferredGroundHitNorms[m], !canServeAsGround, false);
        }
    }

    if (0 != outClosestOffenderUd) {
        nextChd->set_last_damaged_by_ud(outClosestOffenderUd);
    }

    if (0 != outClosestOffenderBulletTeamId) {
        nextChd->set_last_damaged_by_bullet_team_id(outClosestOffenderBulletTeamId);
    }
   
    uint64_t newGroundUd = collector.mGroundUd;
    Vec3 newGroundVel = Vec3::sZero();
    Vec3 newGroundNormal = Vec3::sZero();
    BodyID newGroundBodyID = collector.mGroundBodyID;
    SubShapeID newGroundBodySubShapeID = collector.mGroundBodySubShapeID;
    bool newGroundBodySubShapeIDKnown = true;

    if (!newGroundBodyID.IsInvalid()) {
        newGroundVel = biNoLock->GetLinearVelocity(newGroundBodyID);
        newGroundNormal = collector.mGroundNormal;
        newGroundNormal.SetZ(0);
        // Update ground state
        single->SetGroundState(JPH::CharacterBase::EGroundState::OnGround);
    } else {
        single->SetGroundState(JPH::CharacterBase::EGroundState::InAir);
    }

    groundBodyIsChCollider = transientUdToChCollider.count(newGroundUd);
    if (!collector.mWallBodyID.IsInvalid() && !transientSpringUds.count(collector.mWallUd) && !transientSlipJumpableUds.count(collector.mWallUd) && !transientUdToStairsP.count(collector.mWallUd) && !transientUdToStairsN.count(collector.mWallUd) && !transientWallGrabProhibitingUds.count(collector.mWallUd)) {
        // Possibly on wall
        float wallNormalAlignment = outNextChdFacing.Dot(collector.mWallNormal);
        if (groundBodyIsChCollider) {
            cvOnWall = (0 > wallNormalAlignment);
        } else {
            cvOnWall = (0 > wallNormalAlignment && newGroundBodyID.IsInvalid());
        }
    }

    bool isOnStairsP;
    bool isOnRegularSlope;
    bool walkingUpSlope;
    bool walkingDownSlope;
    Vec3 slopeOutwardNorm;
    checkWalkingOnSlope(currChd, inputInducedMotion->forceCOM.GetX(), isOnStairsP, isOnRegularSlope, walkingDownSlope, walkingUpSlope, slopeOutwardNorm);
    if (!walkingUpSlope && !walkingDownSlope) {
        checkWalkingUpCorner(currChd, inputInducedMotion->forceCOM.GetX(), prevGroundNorm, walkingUpSlope, slopeOutwardNorm);
    }

    if (cvOnWall || currIsFlying) {
        cvSupported = false; // [WARNING] "cvOnWall" and  "cvSupported" are mutually exclusive in this game!
    } else {
        // A character's head is a supported foothold: cvInAir turns false so landing/fall-stopping runs and jumping
        // off it is a ground jump (e.g. escaping a two-NPC sandwich with spent air quotas). Quota refills stay
        // withheld via "isCharacterGroundUd" below and in "postStepSingleChdStateCorrection"; see RuleOfThumb.md.
        cvSupported = (!inBlownUpStartup && !inJumpStartup && !newGroundBodyID.IsInvalid());

        if (!cvSupported && !groundBodyIsChCollider) { 
/*
#ifndef NDEBUG 
            if (0 != currChd.ground_ud()) {
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", ud=" << ud << ": (proposedNewGroundUd=" << newGroundUd << ", inBlownUpStartup=" << inBlownUpStartup << ", inJumpStartup=" << inJumpStartup << "), rushed off currGroundUd=" << currChd.ground_ud() << ", currPos=(" << currChd.x() << "," << currChd.y() << "), currVel=(" << currChd.vel_x() << ", " << currChd.vel_y() << "), upSlope=" << walkingUpSlope << ", downSlope=" << walkingDownSlope << ", onStairsP=" << isOnStairsP << ", slopeOutwardNorm=(" << slopeOutwardNorm.GetX() << ", " << slopeOutwardNorm.GetY() << ")";
                Debug::Log(oss.str(), DColor::Orange);
            }
#endif
*/
            if ((walkingUpSlope || walkingDownSlope) && isFreeForGroundReattachment(nextChd->ch_state())) {
                // Possibly unintended but rushed off the edge of a p-type stairs or a regular slope
                newGroundUd = currChd.ground_ud();
                bool usedSavedGroundBody = false;
                auto itNonStaticBodyID = transientUdToBodyID.find(newGroundUd);
                if (itNonStaticBodyID != transientUdToBodyID.end()) {
                    newGroundBodyID = *(itNonStaticBodyID->second);
                    usedSavedGroundBody = true;
                } else if (auto itStaticGroundBodyID = staticColliderUdToBodyID.find(newGroundUd); itStaticGroundBodyID != staticColliderUdToBodyID.end()) {
                    newGroundBodyID = *(itStaticGroundBodyID->second);
                    usedSavedGroundBody = true;
                }

                if (!newGroundBodyID.IsInvalid()) {
                    newGroundNormal = slopeOutwardNorm;
                    single->SetGroundState(JPH::CharacterBase::EGroundState::OnGround);
                    cvSupported = true;
                    if (usedSavedGroundBody && newGroundBodyID != collector.mGroundBodyID) {
                        // The collector's subshape ID belongs to a different body, so only a same-rdf contact
                        // on the saved body can supply one.
                        if (prevGroundBodySubShapeIDCaptured && prevGroundBodyID == newGroundBodyID) {
                            newGroundBodySubShapeID = prevGroundBodySubShapeID;
                        } else {
                            newGroundBodySubShapeID = SubShapeID();
                            newGroundBodySubShapeIDKnown = false;
                        }
                    }
                }
            }

            if (!cvSupported) {
                newGroundUd = 0;
                newGroundBodyID = BodyID();
            }
        }
    }

    nextChd->set_ground_ud(newGroundUd); // For "GroundImpact" transition regardless of "cvSupported" being true or false.

/*
#ifndef NDEBUG
    if (InAirIdle1BySlipJump == nextChd->ch_state()) {
        std::ostringstream oss1;
        oss1 << "@currRdfId=" << currRdfId << ", stepSingleChdState/set ud=" << ud << ", newGroundUd=" << newGroundUd << ", newOverallVel=(" << newOverallVel.GetX() << "," << newOverallVel.GetY() << "), nextCs=" << nextChd->ch_state() << " and nextFc=" << nextChd->frames_in_ch_state() << ", cvSupported=" << cvSupported << ", cvInAir=" << cvInAir;
        Debug::Log(oss1.str(), DColor::Orange);
    }
#endif
*/

    if (cvSupported) {
        const TransformedShape& newGroundTs = biNoLock->GetTransformedShape(newGroundBodyID);
        const AABox& newGroundAABB = newGroundTs.GetWorldSpaceBounds();
        const bool roughlyOnGroundTop = isLhsCharacterRoughlyOnRhsTop(currChd, newGroundAABB);
        newGroundVel = biNoLock->GetLinearVelocity(newGroundBodyID);
        rectifyGroundNormal(newGroundUd, isOnStairsP, isOnRegularSlope, roughlyOnGroundTop, slopeOutwardNorm, newGroundNormal);

/*
#ifndef NDEBUG
        if (Walking == currChd.ch_state() && 120 <= currChd.frames_in_ch_state() && isOnStairsP) {
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", character ud=" << ud << ", pos=(" << currChd.x() << "," << currChd.y() << ") might be stuck in p-stairs ud=" << newGroundUd << ", walkingDownSlope=" << walkingDownSlope << ", walkingUpSlope=" << walkingUpSlope << ", roughlyOnGroundTop=" << roughlyOnGroundTop << ", slopeOutwardNorm=(" << slopeOutwardNorm.GetX() << "," << slopeOutwardNorm.GetY() << ")" << ", newGroundNormal=(" << newGroundNormal.GetX() << "," << newGroundNormal.GetY() << "), beforeRectificationGroundNormal=(" << collector.mGroundNormal.GetX() << "," << collector.mGroundNormal.GetY() << ")" << std::endl;
            Debug::Log(oss.str(), DColor::Orange);
        }
#endif
*/
    }

    // Copy results
    single->SetGroundBodyID(newGroundBodyID, newGroundBodySubShapeID);
    single->SetGroundBodyPosition(collector.mGroundPosition, newGroundNormal);
    if (!newGroundBodyID.IsInvalid()) {
        const PhysicsMaterial* newGroundMaterial = (newGroundBodySubShapeIDKnown
            ? biNoLock->GetMaterial(newGroundBodyID, newGroundBodySubShapeID)
            : PhysicsMaterial::sDefault);
        single->SetGroundBodyUd(newGroundMaterial, newGroundVel, newGroundUd);
    } else {
        single->SetGroundBodyUd(JPH::PhysicsMaterial::sDefault, newGroundVel, newGroundUd);
    }
    cvGroundState = single->GetGroundState();
    nextChd->set_wall_ud(collector.mWallUd); // For "WallImpact" transition regardless of "cvOnWall" being true or false.
    
    /* [WARNING]
    When a "CapsuleShape" is colliding with a "MeshShape", some unexpected z-offset might be caused by triangular pieces. We have to compensate for such unexpected z-offsets by setting the z-components to 0.

    The process of unexpected z-offsets being introduced can be tracked in
    - [CollideConvexVsTriangles::Collide](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Collision/CollideConvexVsTriangles.cpp#L137)
    - [PhysicsSystem::ProcessBodyPair::ReductionCollideShapeCollector::AddHit](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/PhysicsSystem.cpp#L1105)
    - [PhysicsSystem::ProcessBodyPair](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/PhysicsSystem.cpp#L1165)
    */
    if (cc->on_wall_enabled()) {
        if (cvOnWall) {
            /*
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", character ud=" << ud << ", bodyId=" << single->GetBodyID().GetIndexAndSequenceNumber() << ", currChdChState=" << currChd.ch_state() << ", currFramesInChState=" << currChd.frames_in_ch_state() << "; cvSupported=" << cvSupported << ", cvOnWall=" << cvOnWall << ", inJumpStartupOrJustEnded=" << inJumpStartupOrJustEnded << ", cvGroundState=" << CharacterBase::sToString(cvGroundState) << ", groundUd=" << single->GetGroundUserData() << ", groundBodyId=" << single->GetGroundBodyID().GetIndexAndSequenceNumber() << ", groundNormal=(" << single->GetGroundNormal().GetX() << ", " << single->GetGroundNormal().GetY() << ", " << single->GetGroundNormal().GetZ() << ")";
            Debug::Log(oss.str(), DColor::Orange);
#endif
            */
            processWallGrabbingPostPhysicsUpdate(currRdfId, currChd, nextChd, cc, chOverride, single, inJumpStartupOrJustEnded);
        } else if (OnWallIdle1 == currChd.ch_state()) {
            if (cvSupported) {
                // Releasing the wall onto a supported foothold (e.g. another character's head) must not detour
                // through "InAirIdle1NoJump" for a frame: pre-physics already switched "nextChd" to "Walking",
                // which makes "oldNextEffInAir" false and defers the landing fix-up by a rdf.
                if (!proactiveJumpingSet.count(nextChd->ch_state())) {
                    nextChd->set_ch_state(0 != inputInducedMotion->forceCOM.GetX() ? Walking : Idle1);
                }
            } else {
                nextChd->set_ch_state(InAirIdle1NoJump);
            }
        } else {
            // Unchanged if "OnWallAtk1"
        }
    }

    if (!currIsFlying) {
        clampChdVel(nextChd, newOverallVel, cc, newGroundVel);
    } else {
        clampFlyingChdVel(nextChd, newOverallVel, cc);
    }

    switch (nextChd->ch_state()) {
    case Dying:
    case Dimmed:
    case Awaking:
    case TransformingInto:
        nextChd->set_x(currChd.x());
        nextChd->set_y(newPos.GetY());
        nextChd->set_z(0);
        nextChd->set_vel_x(0);
        nextChd->set_vel_y(IsLengthNearZero(newOverallVel.GetY() * dt) ? 0 : newOverallVel.GetY());
        nextChd->set_vel_z(0);
        break;
    default:
        nextChd->set_x(newPos.GetX());
        nextChd->set_y(newPos.GetY());
        nextChd->set_z(0);
        nextChd->set_vel_x(IsLengthNearZero(newOverallVel.GetX() * dt) ? 0 : newOverallVel.GetX());
        nextChd->set_vel_y(IsLengthNearZero(newOverallVel.GetY() * dt) ? 0 : newOverallVel.GetY());
        nextChd->set_vel_z(0);
        break; 
    }

    // [WARNING] Intentionally NOT setting "nextChd->q_*" here by "newRot", but in "processSingleCharacterInput" instead.
    if (cvSupported) {
        nextChd->set_ground_vel_x(newGroundVel.GetX());
        nextChd->set_ground_vel_y(newGroundVel.GetY());
        nextChd->set_ground_vel_z(0);
        nextChd->set_ground_norm_x(newGroundNormal.GetX());
        nextChd->set_ground_norm_y(newGroundNormal.GetY());
        nextChd->set_ground_norm_z(newGroundNormal.GetZ());

        if (currChd.ch_state() == nextChd->ch_state()) {
            if (BlownUp1 == currChd.ch_state()) {
                nextChd->set_ch_state(LayDown1);
                nextChd->set_frames_in_ch_state(0);
                newEffFramesToRecover = cc->lay_down_frames_to_recover();
                nextChd->set_vel_x(newGroundVel.GetX());
                nextChd->set_vel_y(newGroundVel.GetY());
                nextChd->set_vel_z(0);
            } else if (LayDown1 == currChd.ch_state()) {
                if (0 >= currChd.frames_to_recover()) {
                    nextChd->set_ch_state(GetUp1);
                    nextChd->set_frames_in_ch_state(0);
                    newEffFramesToRecover = cc->get_up_frames_to_recover();
                }
            } else if (GetUp1 == currChd.ch_state()) {
                if (0 >= currChd.frames_to_recover()) {
                    nextChd->set_ch_state(Idle1);
                    nextChd->set_frames_in_ch_state(0);
                    nextChd->set_frames_invincible(cc->get_up_invincible_frames());
                }
            }
        }
    } else {
        nextChd->set_ground_vel_x(0);
        nextChd->set_ground_vel_y(0);
        nextChd->set_ground_vel_z(0);
        nextChd->set_ground_norm_x(0);
        nextChd->set_ground_norm_y(0);
        nextChd->set_ground_norm_z(0);
    }

    cvInAir = (!cvSupported || cvOnWall);
    bool hasBeenOnWallIdle1 = (OnWallIdle1 == nextChd->ch_state() && OnWallIdle1 == currChd.ch_state());
    bool hasBeenOnWallAtk1 = (OnWallAtk1 == nextChd->ch_state() && OnWallAtk1 == currChd.ch_state());
    if ((hasBeenOnWallIdle1 || hasBeenOnWallAtk1) && nextChd->x() != currChd.x()) {
        nextChd->set_x(currChd.x()); // [WARNING] compensation for this known caveat of Jolt with horizontal-position change while GroundNormal is kept unchanged 
    }

#ifndef NDEBUG
    if (UDT_PLAYER == udt) {
        // [LEDGE TRACE] See the comment on "cLedgeTraceMaxDumpCnt".
        const int traceJoinIndex = (int)getUDPayload(ud);
        const bool traceLostGroundWithoutJumping = (0 != currChd.ground_ud())
            && (0 == nextChd->ground_ud())
            && !currIsFlying
            && !proactiveJumpingSet.count(currChd.ch_state())
            && !proactiveJumpingSet.count(nextChd->ch_state())
            && !atkedSet.count(nextChd->ch_state())
            && !noOpSet.count(nextChd->ch_state());
        if (traceLostGroundWithoutJumping
            && 0 <= traceJoinIndex && traceJoinIndex < 8
            && gLedgeTraceDumpCnt.load(std::memory_order_relaxed) < cLedgeTraceMaxDumpCnt
            && gLedgeTraceLastDumpedRdfIds[traceJoinIndex].exchange(currRdfId, std::memory_order_relaxed) != currRdfId) {
            gLedgeTraceDumpCnt.fetch_add(1, std::memory_order_relaxed);
            std::ostringstream traceOss;
            traceOss << "[LedgeTrace] rdf=" << currRdfId << " join=" << traceJoinIndex
                     << " currCs=" << ledgeTraceStateName(currChd.ch_state()) << " currFc=" << currChd.frames_in_ch_state()
                     << " currPos=(" << currChd.x() << ", " << currChd.y() << ")"
                     << " currVel=(" << currChd.vel_x() << ", " << currChd.vel_y() << ")"
                     << " currGud=" << currChd.ground_ud()
                     << " currGnorm=(" << currChd.ground_norm_x() << ", " << currChd.ground_norm_y() << ")"
                     << " currWud=" << currChd.wall_ud()
                     << " | nextPos=(" << newPos.GetX() << ", " << newPos.GetY() << ")"
                     << " nextVel=(" << newOverallVel.GetX() << ", " << newOverallVel.GetY() << ")"
                     << " nextCs=" << ledgeTraceStateName(nextChd->ch_state())
                     << " nextGud=" << nextChd->ground_ud() << " nextWud=" << nextChd->wall_ud()
                     << " cvSupported=" << cvSupported << " cvInAir=" << cvInAir << " cvOnWall=" << cvOnWall
                     << " groundState=" << CharacterBase::sToString(cvGroundState)
                     << " inJumpStartup=" << inJumpStartup << " inBlownUpStartup=" << inBlownUpStartup
                     << " collGroundUd=" << collector.mGroundUd
                     << " collGroundNorm=(" << collector.mGroundNormal.GetX() << ", " << collector.mGroundNormal.GetY() << ")"
                     << " collWallUd=" << collector.mWallUd
                     << " collWallNorm=(" << collector.mWallNormal.GetX() << ", " << collector.mWallNormal.GetY() << ")";
            if (nullptr == holder) {
                traceOss << " contacts=<holder-null>";
            } else {
                const int traceContactCnt = holder->GetCnt_Realtime();
                traceOss << " contacts=" << traceContactCnt << "[";
                for (int traceJ = 0; traceJ < traceContactCnt; traceJ++) {
                    uint64_t traceUdRhs = 0;
                    ContactPoints traceContactPoints;
                    Vec3 traceNormIntoPeer;
                    BodyID tracePeerBodyID;
                    SubShapeID tracePeerSubShapeID, traceSelfSubShapeID;
                    if (!holder->GetUd_NotThreadSafe(traceJ, traceUdRhs, traceContactPoints, traceNormIntoPeer, tracePeerBodyID, tracePeerSubShapeID, traceSelfSubShapeID)) continue;
                    const Vec3 traceNormIntoCh = -traceNormIntoPeer;
                    Vec3 traceWorldPoint = Vec3(newPos);
                    if (0 < traceContactPoints.size()) traceWorldPoint += traceContactPoints.at(0);
                    traceOss << " #" << traceJ << "{peerUd=" << traceUdRhs << " udt=" << getUDT(traceUdRhs)
                             << " pts=" << traceContactPoints.size()
                             << " nIntoCh=(" << traceNormIntoCh.GetX() << ", " << traceNormIntoCh.GetY() << ")"
                             << " dotUp=" << traceNormIntoCh.Dot(Vec3::sAxisY())
                             << " p0=(" << traceWorldPoint.GetX() << ", " << traceWorldPoint.GetY() << ")";
                    if (!tracePeerBodyID.IsInvalid()) {
                        const TransformedShape& tracePeerTs = biNoLock->GetTransformedShape(tracePeerBodyID);
                        const AABox& tracePeerAABB = tracePeerTs.GetWorldSpaceBounds();
                        traceOss << " peerMn=(" << tracePeerAABB.mMin.GetX() << ", " << tracePeerAABB.mMin.GetY() << ")"
                                 << " peerMx=(" << tracePeerAABB.mMax.GetX() << ", " << tracePeerAABB.mMax.GetY() << ")";
                    }
                    traceOss << "}";
                }
                traceOss << "]";
            }
            Debug::Log(traceOss.str(), DColor::Yellow);
        }
    }
#endif

    bool successfulDef1OrDef1BrokenExtended = (0 < newEffDef1QuotaReduction || 0 < currChd.def1_broken_rdf_countdown());
    if (0 < newEffDamage) {
        jamBtnHolding(nextChd);
        // [M2-4] The BlowUp finisher (BladeGirl Atk4 hit4) is the intended stagger for an AlwaysDef1 boss: it
        // bypasses the always-on guard in calcSingleBulletEffDamage and must also interrupt a Def1Broken stun
        // instead of being consumed as another guarded hit. Other hits keep the guard / Def1Broken rules.
        if (newEffBlownUp || !successfulDef1OrDef1BrokenExtended) {
            if (newEffBlownUp) {
                nextChd->set_ch_state(BlownUp1);
            }
        } 
        nextChd->set_hp(nextChd->hp() - newEffDamage);
        nextChd->set_damaged_hint_rdf_countdown(globalPrimitiveConsts->default_frames_to_show_damaged());
    }

    if (0 < newEffDef1QuotaReduction) {
        int oldRemainingDef1Quota = nextChd->remaining_def1_quota();
        int newRemainingDef1Quota = oldRemainingDef1Quota - newEffDef1QuotaReduction;
        if (0 < oldRemainingDef1Quota && 0 >= newRemainingDef1Quota) {
            if (cc->default_def1_broken_frames_to_recover() > newEffFramesToRecover) {
                newEffFramesToRecover = cc->default_def1_broken_frames_to_recover();
            }
            nextChd->set_ch_state(Atked1);
            nextChd->set_def1_broken_rdf_countdown(newEffFramesToRecover);
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", character ud=" << ud << ", Def1Broken from oldNextChState=" << nextChd->ch_state() << ", newEffFramesToRecover=" << newEffFramesToRecover << std::endl;
            Debug::Log(oss.str(), DColor::Yellow);
#endif
            newRemainingDef1Quota = 0;
        }
        nextChd->set_remaining_def1_quota(newRemainingDef1Quota);

#ifndef NDEBUG
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << "/stepSingleChdState/newEffDef1QuotaReduction=" << newEffDef1QuotaReduction << ", character ud=" << ud << " with newEffDamage=" << newEffDamage << ", newEffFramesToRecover=" << newEffFramesToRecover << ", newRemainingDef1Quota=" << nextChd->remaining_def1_quota() << std::endl;
        Debug::Log(oss.str(), DColor::Orange);
#endif
    }

    if (newEffBlownUp) {
        // BlownUp1 wins if the same rdf's guard-quota chip also exhausted the guard above; the Def1Broken
        // countdown is cleared on the next rdf because BlownUp1 is not in atkedSet, which restores the guard.
        nextChd->set_ch_state(BlownUp1);
    }

    bool notYetInAtkedChState = !atkedSet.count(nextChd->ch_state()) && BlownUp1 != nextChd->ch_state();
    if (notYetInAtkedChState && newEffAtked) {
        // [REMINDER] Covers "hardness induced ch_state continuation when hit"
        nextChd->set_ch_state(Atked1);
    }

    if (shouldGrantDodgeFrames) {
        newEffDebuffSpeciesId = globalPrimitiveConsts->terminating_debuff_species_id();
        newEffDamage = 0;
        newEffAtked = false;
        newEffBlownUp = false;
        newEffFramesToRecover = oldEffFramesToRecover;
        newEffDef1QuotaReduction = 0;
        newEffPushbackVelX = globalPrimitiveConsts->no_lock_vel();
        newEffPushbackVelY = globalPrimitiveConsts->no_lock_vel();
        outClosestOffenderUd = 0;
        outClosestOffenderBulletTeamId = 0;
        outClosestOffenderScore = FLT_MAX;
        outClosestOffenderPosDiff = Vec3::sZero();
        int effDodgeRdfCount = 0; 
        grantDodgeFrames(cc, nextChd, effDodgeRdfCount);
        newEffFramesToRecover = std::max(newEffFramesToRecover, effDodgeRdfCount);
        nextChd->set_frames_invincible(std::max(nextChd->frames_invincible(), effDodgeRdfCount));
        nextChd->set_frames_to_omit_soft_pushback(std::max(nextChd->frames_to_omit_soft_pushback(), effDodgeRdfCount));
        // [M2-3] Perfect-dodge payout: per-species "dodge_reward_gauge_inc" (15 on BLADEGIRL/BOUNTY_HUNTER,
        // 0 elsewhere), paid to the dodger through the existing atomic handoff so the owner's job applies it
        // after the parallel section. The dodge still annihilates the bullet; this only adds the reward.
        {
            const int dodgeRewardGaugeInc = cc->dodge_reward_gauge_inc();
            if (0 < dodgeRewardGaugeInc) {
                transientOffenderUdToSuperAtkGaugeInc[ud] += dodgeRewardGaugeInc;
            }
        }

        const float dodgeSelfLockVelX = (nullptr == dodgeBulletConfig ? globalPrimitiveConsts->no_lock_vel() : dodgeBulletConfig->self_lock_vel_x());
        if (globalPrimitiveConsts->no_lock_vel() != dodgeSelfLockVelX) {
            Quat effDodgeQ;
            Vec3 effDodgeFacing;
            BaseBattleCollisionFilter::calcChdFacing((*nextChd), effDodgeQ, effDodgeFacing);
            const int dodgeXfac = (0 < effDodgeFacing.GetX() ? 1 : -1);
            const float dodgeTargetVelX = dodgeXfac * dodgeSelfLockVelX + nextChd->ground_vel_x();
            // Only boost towards the slide speed, never overwrite an already faster velocity, so a dodge can never displace the body further
            // than the skill itself would have.
            if (std::abs(nextChd->vel_x()) < std::abs(dodgeTargetVelX)) {
                nextChd->set_vel_x(dodgeTargetVelX);
            }
        }

    }
    
    nextChd->set_frames_to_recover(newEffFramesToRecover);

    if (!entryFrozen && !entryParalyzed && 0 < currChd.def1_broken_rdf_countdown()) {
        int oldDef1BrokenRdfCountdown = currChd.def1_broken_rdf_countdown(); 
        if (oldDef1BrokenRdfCountdown < newEffFramesToRecover) {
            nextChd->set_def1_broken_rdf_countdown(newEffFramesToRecover);
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", character ud=" << ud << " newEffFramesToRecover=" << newEffFramesToRecover << " extended from oldDef1BrokenRdfCountdown=" << oldDef1BrokenRdfCountdown << " during Def1Broken" << std::endl;
            Debug::Log(oss.str(), DColor::Yellow);
#endif
        } 
    }

    if (globalPrimitiveConsts->no_lock_vel() != newEffPushbackVelX) {
        nextChd->set_vel_x(newEffPushbackVelX);
    } 

    if (globalPrimitiveConsts->no_lock_vel() != newEffPushbackVelY) {
        nextChd->set_vel_y(newEffPushbackVelY);
    }

    isDead = (0 >= nextChd->hp());

    if (globalPrimitiveConsts->terminating_debuff_species_id() != newEffDebuffSpeciesId) {
        auto newDebuffIt = globalConfigConsts->debuff_configs().find(newEffDebuffSpeciesId);
        if (newDebuffIt != globalConfigConsts->debuff_configs().end() && !isDead
            && CharacterState::Dying != nextChd->ch_state() && BlownUp1 != nextChd->ch_state()) {
            const DebuffConfig& newDebuffConfig = newDebuffIt->second;
            /*
            All four elemental debuffs share the same slot ("arr_idx"). An active Freeze rejects an incoming
            Paralyze instead of being downgraded in place; an incoming Freeze replaces an active Paralyze (and a
            same-type incoming debuff refreshes the slot to its full stock).
            */
            if (!(entryFrozen && DebuffType::PositionLockedOnly == newDebuffConfig.type())) {
                assignElementalDebuff(nextChd, newDebuffConfig);
                if (DebuffType::FrozenPositionLocked == newDebuffConfig.type()
                    || DebuffType::PositionLockedOnly == newDebuffConfig.type()) {
                    nextChd->set_ch_state(victimNextWasCrouchingBeforeHit ? CrouchAtked1 : Atked1);
                    nextChd->set_vel_x(0);
                    if (DebuffType::FrozenPositionLocked == newDebuffConfig.type()) {
                        nextChd->set_frames_to_recover(newDebuffConfig.stock());
                    }
                }
            }
        }
    }

    CharacterState oldNextChState = nextChd->ch_state();
    const TransformedShape& chdTs = single->GetTransformedShape(false);

    nextChd->set_crouch_forcer_ud(0);

    const bool isSingleCapsule = (0 == cc->parts_size());
    if (isSingleCapsule && !isDead && cc->crouching_enabled() && cvSupported && isCrouching(currChd.ch_state(), cc) && !isCrouching(oldNextChState, cc)) {
        CharacterContactPushbackCollector crouchCollector(currRdfId, nextRdf, biNoLock, ud, udt, bodyID, &currChd, cc, nextChd, single->GetUp(), newPos, this, inputInducedMotion, currIsFlying, outNextChdFacing);
        const RotatedTranslatedShape* currShape = static_cast<const RotatedTranslatedShape*>(single->GetShape());
        const CapsuleShape* currInnerShape = static_cast<const CapsuleShape*>(currShape->GetInnerShape());

        const CapsuleShape nonCrouchingInnerShape(cc->capsule_half_height(), cc->capsule_radius());
        nonCrouchingInnerShape.SetEmbedded();
        const Vec3 nonCrouchingInnerShapeOffset = Vec3(0, cc->capsule_half_height() + cc->capsule_radius(), 0);
        const RotatedTranslatedShape nonCrouchingShape(nonCrouchingInnerShapeOffset, currShape->GetRotation(), &nonCrouchingInnerShape);
        nonCrouchingShape.SetEmbedded();

        Vec3 newPosIfNonCrouching = newPos + nonCrouchingInnerShapeOffset; // [REMINDER] The y-coordinate of "newPos" is the bottom of both "currInnerShape" and "nonCrouchingInnerShape", due to my choice of anchor in "getOrCreateCachedCharacterCollider_NotThreadSafe/createDefaultCharacterCollider".
        Mat44 chCOMTransformIfNonCrouching = Mat44::sRotationTranslation(newRot, newPosIfNonCrouching);        
        const AABox& chdAABB = chdTs.GetWorldSpaceBounds();

        CollideShapeSettings chNarrowPhaseCollideShapeSettings;
        chNarrowPhaseCollideShapeSettings.mMaxSeparationDistance = globalPrimitiveConsts->collision_tolerance();
        chNarrowPhaseCollideShapeSettings.mActiveEdgeMode = EActiveEdgeMode::CollideOnlyWithActive;
        chNarrowPhaseCollideShapeSettings.mActiveEdgeMovementDirection = newOverallVel;
        chNarrowPhaseCollideShapeSettings.mBackFaceMode = EBackFaceMode::IgnoreBackFaces;
        ChdPostPhysicsNarrowPhaseBodyFilter chBodyFilter(&chdAABB, &currChd, nextChd, bodyID, ud, udt, this);

        narrowPhaseQueryNoLock->CollideShape(&nonCrouchingShape, Vec3::sOne(), chCOMTransformIfNonCrouching, chNarrowPhaseCollideShapeSettings, newPos, crouchCollector, defaultBplf, defaultOlf, chBodyFilter);
        if (0 != crouchCollector.mCrouchForcerUd) {
            inputInducedMotion->crouchForcedWhileSupported = true;
            nextChd->set_crouch_forcer_ud(crouchCollector.mCrouchForcerUd);
/*
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", character ud=" << ud << ", bodyId=" << single->GetBodyID().GetIndexAndSequenceNumber() << " forced to crouch#1 from oldNextChState=" << oldNextChState << std::endl;
            Debug::Log(oss.str(), DColor::Orange);
#endif
*/
        }
    } else if (isSingleCapsule) {
        if (cvSupported && 0 != collector.mCrouchForcerUd) {
/*
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", character ud=" << ud << ", bodyId=" << single->GetBodyID().GetIndexAndSequenceNumber() << " forced to crouch#2 from oldNextChState=" << oldNextChState << std::endl;
            Debug::Log(oss.str(), DColor::Orange);
#endif
*/
            inputInducedMotion->crouchForcedWhileSupported = true;
            nextChd->set_crouch_forcer_ud(collector.mCrouchForcerUd);
        }
    }

    if (cvSupported) {
        /* 
        [WARNING] A character might've already been pushed away from its "groundUd" by [ghost-collisions](https://jrouwe.github.io/JoltPhysics/index.html#ghost-collisions) due to multiple-same-direction-impulses from position-&velocity-constraint-solving in the same RenderFrame.

        [REMINDER] The penetration depth measured by the query below is NOT the same quantity as the one delivered to
        "BaseBattle::OnContactCommon", and that difference is the whole reason this re-check exists:
        - "BaseBattle::OnContactCommon" is entered from "JPH::ContactListener::OnContactAdded" and
          "JPH::ContactListener::OnContactPersisted", i.e. from the narrow phase of "JPH::PhysicsSystem::Update", BEFORE
          "JPH::ContactConstraintManager" solves anything. The "JPH::ContactManifold::mPenetrationDepth" it carries therefore
          describes the poses that ENTERED the step; it is also what "BaseBattle::CharacterContactPushbackCollector::AddHit"
          would forward into a "BaseBattle::CharacterContactPushbackCollector::mGroundPenetrationDepth"-style field.
        - The "CollisionDispatch::sCollideShapeVsShape" below runs in "BaseBattle::stepSingleChdState", a job of
          "BaseBattle::CalcSingleStep"'s post-physics barrier, so it runs AFTER "JPH::PhysicsSystem::Update" returned and
          describes the poses that LEFT it.
        - Between those two measurements the contact constraints apply impulses and position correction: the solver is
          there to REMOVE exactly the penetration the listener reported, bounded by "JPH::PhysicsSettings::mPenetrationSlop",
          "JPH::PhysicsSettings::mMaxPenetrationDistance" and "JPH::PhysicsSettings::mBaumgarte". A positive pre-solve depth
          is therefore the case where the solver has the most to correct, and it may end the step at zero gap or slightly
          separated, while a negative (speculative) pre-solve depth can become a real overlap once a moving ground (another
          character's head, a trap, a sliding platform) has moved.
        CONSEQUENCE: "JPH::ContactManifold::mPenetrationDepth" cannot predict whether this re-check is needed -- not even for
        a character-vs-static pair, because the character is a dynamic body that the solver moves as well. Measured example:
        a static floor reported 0.59px of penetration into "BaseBattle::OnContactCommon" while the query below found no
        contact at all in that same rdf. The re-check therefore stays unconditional.
        */
        const TransformedShape& groundTs = biNoLock->GetTransformedShape(newGroundBodyID);

        const AABox& groundAABB = groundTs.GetWorldSpaceBounds();

        AnyHitCollisionCollector<CollideShapeCollector> chdGroundCollector;

        CollideShapeSettings chGroundCollideShapeSettings;
        chGroundCollideShapeSettings.mMaxSeparationDistance = globalPrimitiveConsts->collision_tolerance();
        chGroundCollideShapeSettings.mActiveEdgeMode = EActiveEdgeMode::CollideOnlyWithActive;
        chGroundCollideShapeSettings.mActiveEdgeMovementDirection = Vec3::sZero();
        chGroundCollideShapeSettings.mBackFaceMode = EBackFaceMode::IgnoreBackFaces;
        
        CollisionDispatch::sCollideShapeVsShape(
            chdTs.mShape, groundTs.mShape,
            chdTs.GetShapeScale(), groundTs.GetShapeScale(),
            chdTs.GetCenterOfMassTransform(),
            groundTs.GetCenterOfMassTransform(),
            SubShapeIDCreator(), SubShapeIDCreator(),
            chGroundCollideShapeSettings,
            chdGroundCollector
        );

        if (!chdGroundCollector.HadHit() || 0 > chdGroundCollector.mHit.mPenetrationDepth) {
            Vec3 correctionAlongGroundNormal = (!chdGroundCollector.HadHit() ? globalPrimitiveConsts->stick_to_ground_correction_length() : (-chdGroundCollector.mHit.mPenetrationDepth + phySys->GetPhysicsSettings().mPenetrationSlop)) * newGroundNormal;
            newPos = newPos - correctionAlongGroundNormal;
            nextChd->set_x(newPos.GetX());
            nextChd->set_y(newPos.GetY());
            nextChd->set_z(0);
        }
        
        if (isFreeForGroundReattachment(nextChd->ch_state()) && !transientSpringUds.count(newGroundUd)) {
            Vec3 newVelRelativeToGnd(nextChd->vel_x() - nextChd->ground_vel_x(), nextChd->vel_y() - nextChd->ground_vel_y(), nextChd->vel_z() - nextChd->ground_vel_z());
            calcResidueWrtGroundNormal(newGroundNormal, newVelRelativeToGnd);
            nextChd->set_vel_x(newVelRelativeToGnd.GetX() + nextChd->ground_vel_x());
            nextChd->set_vel_y(newVelRelativeToGnd.GetY() + nextChd->ground_vel_y());
            nextChd->set_vel_z(newVelRelativeToGnd.GetZ() + nextChd->ground_vel_z());
        }
    }
}

void BaseBattle::stepOtherSingleTriggerState(const int currRdfId, const Trigger& currTrigger, Trigger* nextTrigger, RenderFrame* nextRdf, StepResult* stepResult) {
    uint32_t steppingTriggerId = currTrigger.id();
    bool mainCycleFulfilled = (trActiveMainCycleStates.count(currTrigger.state()) && 0 == currTrigger.main_cycle_mask_to_fulfill());
    bool subCycleFulfilled = (TriggerState::TrSubCycleReady == currTrigger.state() && 0 == currTrigger.sub_cycle_mask_to_fulfill() && 0 >= currTrigger.frames_to_recover());
    bool mainCycleExhausted = false;

    TriggerConfigFromTiled* triggerConfigFromTiled = nullptr;
    auto itTriggerCfg4 = triggerConfigFromTileDict.find(steppingTriggerId);
    if (itTriggerCfg4 != triggerConfigFromTileDict.end()) {
        triggerConfigFromTiled = itTriggerCfg4->second;
    }

    const TriggerConfig& triggerConfig = globalConfigConsts->trigger_configs().at(currTrigger.trt());

    int newFramesToRecover = globalPrimitiveConsts->default_tr_recovery_frames();
    if (nullptr != triggerConfigFromTiled) {
        newFramesToRecover = triggerConfigFromTiled->recovery_frames();
    }

    if (globalPrimitiveConsts->trts().by_init_delay() == currTrigger.trt()
        && TriggerState::TrReady == currTrigger.state()
        && 0 != currTrigger.main_cycle_mask_to_fulfill()
        && 0 == currTrigger.sub_cycle_mask_to_fulfill()) {
        // A delay trigger starts its countdown once every publisher has armed it (or immediately
        // when it has no publisher). Its first pulse is delayed_frames; later pulses use
        // recovery_frames through the ordinary cooling-down loop.
        nextTrigger->set_main_cycle_mask_to_fulfill(0);
        nextTrigger->set_state(TriggerState::TrCoolingDown);
        nextTrigger->set_frames_to_recover(nullptr != triggerConfigFromTiled ? triggerConfigFromTiled->delayed_frames() : 0);
        nextTrigger->set_frames_in_state(0);
        return;
    }

    bool mainCycleCooledDown = (TriggerState::TrCooledDown == currTrigger.state());
    if (nullptr != triggerConfigFromTiled && triggerConfigFromTiled->sub_cycle_driven() && mainCycleCooledDown) {
        mainCycleFulfilled = true;
        mainCycleCooledDown = false;
        nextTrigger->set_main_cycle_mask_to_fulfill(0);
#ifndef NDEBUG
        std::ostringstream oss;

        oss << "@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << ", mainCycleCooledDown driven `mainCycle` as it has sub_cycle_driven=true" << std::endl;
        Debug::Log(oss.str(), DColor::Orange);
#endif
    }

    int oldQuota = currTrigger.quota();

    if (mainCycleCooledDown) {
        if (0 >= oldQuota) {
            mainCycleExhausted = true;
            nextTrigger->set_state(TriggerState::TrExhausted);
        } else {
            nextTrigger->set_state(TriggerState::TrReady);
            nextTrigger->set_main_cycle_mask_to_fulfill(1); // [TODO] Set some other values determined by level design?
        }
        nextTrigger->set_frames_in_state(0);
    } else if (mainCycleFulfilled) {
        int newQuota = oldQuota - 1;
        if (0 > newQuota) {
            newQuota = 0;
        }

        nextTrigger->set_quota(newQuota);
        if (0 < currTrigger.sub_cycle_mask_to_fulfill() && !triggerConfig.mixed_cycle()) {
            // [WARNING] In this case, "mainCycleExhausted" should be triggered by "subCycleFulfilled" instead
            nextTrigger->set_state(TriggerState::TrSubCycleReady);
        } else {
            if (0 >= newQuota) {
                mainCycleExhausted = true;
                nextTrigger->set_state(TriggerState::TrExhausted);
            } else {
                nextTrigger->set_state(TriggerState::TrCoolingDown);
                nextTrigger->set_frames_to_recover(newFramesToRecover);
            }
        }

        nextTrigger->set_frames_in_state(0);

        recordFulfilledTrigger(stepResult, &currTrigger);

        if (globalPrimitiveConsts->trts().flip_flop() == currTrigger.trt()) {
            nextTrigger->set_main_cycle_mask_to_fulfill(1);
            nextTrigger->set_sub_cycle_mask_to_fulfill(1);
        }
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " added to fulfilled set of this rdf by main-cycle mask matching" << std::endl;
        Debug::Log(oss.str(), DColor::Orange);
#endif
    } else if (subCycleFulfilled) {
        if (0 >= oldQuota) {
            mainCycleExhausted = true;
            nextTrigger->set_state(TriggerState::TrExhausted);
        } else {
            nextTrigger->set_state(TriggerState::TrCoolingDown);
            nextTrigger->set_frames_to_recover(newFramesToRecover);
            if (nullptr != triggerConfigFromTiled) {
                nextTrigger->set_sub_cycle_mask_to_fulfill(triggerConfigFromTiled->cached_sub_cycle_mask_to_fulfill());
            }

#ifndef NDEBUG
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << ", subCycleFulfilled, sub_cycle_mask_to_fulfill is reset to " << nextTrigger->sub_cycle_mask_to_fulfill() << ", nextTrigger state set to TrCoolingDown, sub_cycle_driven=" << triggerConfigFromTiled->sub_cycle_driven() << std::endl;
            Debug::Log(oss.str(), DColor::Orange);
#endif
        }
        nextTrigger->set_frames_in_state(0);
    }

    if (mainCycleExhausted) {
        if (nullptr != triggerConfigFromTiled) {
            uint32_t receivingTriggerId = triggerConfigFromTiled->publishing_to_trigger_id_upon_exhausted();
            if (globalPrimitiveConsts->terminating_trigger_id() != receivingTriggerId) {
                uint64_t nextReceivingTriggerUd = calcTriggerUserData(receivingTriggerId);
                Trigger* nextReceivingTrigger = transientUdToNextTrigger.at(nextReceivingTriggerUd);
                uint64_t publishingMask = triggerConfigFromTiled->publishing_mask_upon_exhausted();
                const TriggerConfig& receivingTriggerConfig = globalConfigConsts->trigger_configs().at(nextReceivingTrigger->trt());
                publishToTrigger(currRdfId, publishingMask, currTrigger.offender_ud(), currTrigger.offender_bullet_team_id(), nextReceivingTrigger, receivingTriggerConfig);
#ifndef NDEBUG
                uint64_t nextReceivingTriggerMainCycleMaskNow = nextReceivingTrigger->main_cycle_mask_to_fulfill();
                uint64_t nextReceivingTriggerSubCycleMaskNow = nextReceivingTrigger->sub_cycle_mask_to_fulfill();
                int nextReceivingTriggerQuotaNow = nextReceivingTrigger->quota();
                std::ostringstream oss;
                oss << "@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " main-cycle exhausted, published mask=" << publishingMask << " to receivingTriggerId=" << receivingTriggerId << ", updated receivingTrigger={main_cycle_mask_to_fulfill: " << nextReceivingTriggerMainCycleMaskNow << ", sub_cycle_mask_to_fulfill:" << nextReceivingTriggerSubCycleMaskNow << ", quota:" << nextReceivingTriggerQuotaNow << "}";
                Debug::Log(oss.str(), DColor::Orange);
#endif
            }
        }
    }
}

void BaseBattle::stepSingleIndiWavePickableSpawner(const int currRdfId, const Trigger& currTrigger, Trigger* nextTrigger, RenderFrame* nextRdf, StepResult* stepResult) {
    uint32_t steppingTriggerId = currTrigger.id();
    JPH_ASSERT(triggerConfigFromTileDict.count(steppingTriggerId));
    auto* triggerConfigFromTiled = triggerConfigFromTileDict.at(steppingTriggerId);
    
    bool mainCycleFulfilled = (TriggerState::TrReady == currTrigger.state()  && 0 == currTrigger.main_cycle_mask_to_fulfill());
    bool mainCycleExhaustedYetFulfilled = (TriggerState::TrExhaustedYetListening == currTrigger.state() && 0 == currTrigger.main_cycle_mask_to_fulfill());

    bool subCycleCooledDown = (TriggerState::TrSubCycleCooledDown == currTrigger.state());

    int oldQuota = currTrigger.quota();

    bool subCycleTicked = (trActiveSubCycleStates.count(currTrigger.state()) && 0 >= currTrigger.frames_to_fire());
    int spawnerConfigIdx = triggerConfigFromTiled->quota() - oldQuota;
    int oldSubCycleIdx = currTrigger.sub_cycle_index();
    
    if (subCycleTicked) {
/*
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "stepSingleIndiWavePickableSpawner/@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " sub-cycle ticking at oldSubCycleIdx=" << oldSubCycleIdx << ", spawnerConfigIdx=" << spawnerConfigIdx << ", oldQuota=" << oldQuota << ", curr trigger_state=" << (int)currTrigger.state() << std::endl;
        Debug::Log(oss.str(), DColor::Orange);
#endif
*/
        int newSubCycleIdx = oldSubCycleIdx + 1;
        nextTrigger->set_sub_cycle_index(newSubCycleIdx);
        nextTrigger->set_frames_in_state(0);
        auto spawnerConfig = lowerBoundForSpawnerConfig(spawnerConfigIdx, triggerConfigFromTiled->pickable_spawner_time_seq());

        uint32_t pkType = spawnerConfig->pickup_type_list(oldSubCycleIdx);
        uint64_t initOp = (oldSubCycleIdx < spawnerConfig->init_op_list_size() ? spawnerConfig->init_op_list(oldSubCycleIdx) : 0);

        Vec3 newPos(currTrigger.x(), currTrigger.y(), currTrigger.z());
        Vec3 newVel(0, globalPrimitiveConsts->default_pickable_rising_vel_y(), 0); // TODO
        int newPickableQuota = 1; // TODO
        int newLifetimeRdfCount = globalPrimitiveConsts->default_pickable_lifetime_rdf_cnt(); // TODO
        if (0 != initOp) {
            InputFrameDecoded ifDecodedHolder;
            decodeInput(initOp, &ifDecodedHolder);
            if (0 > ifDecodedHolder.dx()) {
                newVel.SetX(-0.3f * newVel.GetY());
            } else if (0 < ifDecodedHolder.dx()) {
                newVel.SetX(+0.3f * newVel.GetY());
            }
        }

        int newPickableId = addNewPickableToNextFrame(currRdfId, nextRdf, pkType, newPos, newVel, newPickableQuota, newLifetimeRdfCount);

        if (newSubCycleIdx < spawnerConfig->pickup_type_list_size()) {
            nextTrigger->set_state(TriggerState::TrSubCycleCoolingDown);
            nextTrigger->set_frames_to_fire(triggerConfigFromTiled->sub_cycle_trigger_frames());
            nextTrigger->set_sub_cycle_gen_mask_counter((currTrigger.sub_cycle_gen_mask_counter() << 1));
        } else {
            if (0 < oldQuota) {
                nextTrigger->set_state(TriggerState::TrReady); // Such that it belongs to "trActiveMainCycleStates" immediately 
            } else {
                nextTrigger->set_state(TriggerState::TrExhaustedYetListening);
            }
            nextTrigger->set_frames_to_fire(0);
            nextTrigger->set_sub_cycle_gen_mask_counter(0);
            nextTrigger->set_main_cycle_mask_to_fulfill(1);
        }

#ifndef NDEBUG
        std::ostringstream oss2;
        //oss2 << "stepSingleIndiWavePickableSpawner/@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " sub-cycle ticked and added new pickable oldSubCycleIdx=" << oldSubCycleIdx << ", pkType=" << pkType << ", curr gen_mask_counter=" << currTrigger.sub_cycle_gen_mask_counter() << ", mNextRdfPickableCount=" << mNextRdfPickableCount.load() << ", oldQuota=" << oldQuota << ", next main_cycle_mask_to_fulfill=" << nextTrigger->main_cycle_mask_to_fulfill() << ", next sub_cycle_mask_to_fulfill=" << nextTrigger->sub_cycle_mask_to_fulfill() << ", current sub_cycle_quota=" << spawnerConfig->pickup_type_list_size() << ", next trigger_state=" << (int)nextTrigger->state() << std::endl;

        oss2 << "stepSingleIndiWavePickableSpawner/@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " sub-cycle ticked and added new pickable id=" << newPickableId << ", newVel=(" << newVel.GetX() << "," << newVel.GetY() << "), newLifetimeRdfCount=" << newLifetimeRdfCount<< ", mNextRdfPickableCount=" << mNextRdfPickableCount.load() << std::endl;
        Debug::Log(oss2.str(), DColor::Orange);
#endif
    } else if (mainCycleExhaustedYetFulfilled) {
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "stepSingleIndiWavePickableSpawner/@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " main-cycle exhausted yet fulfilled, oldQuota=" << oldQuota;
        Debug::Log(oss.str(), DColor::Orange);
#endif

        recordFulfilledTrigger(stepResult, &currTrigger); 
    } else if (mainCycleFulfilled) {
        int newQuota = oldQuota - 1;
        if (0 > newQuota) {
            newQuota = 0;
        }
        spawnerConfigIdx += 1;
        nextTrigger->set_quota(newQuota);
        nextTrigger->set_state(TriggerState::TrSubCycleReady);
        nextTrigger->set_frames_in_state(0);
        nextTrigger->set_frames_to_fire(triggerConfigFromTiled->delayed_frames());
        auto spawnerConfig = lowerBoundForSpawnerConfig(spawnerConfigIdx, triggerConfigFromTiled->pickable_spawner_time_seq());
        nextTrigger->set_sub_cycle_index(0);
        nextTrigger->set_sub_cycle_gen_mask_counter(1); // important initializer

#ifndef NDEBUG
        std::ostringstream oss;
        oss << "stepSingleIndiWavePickableSpawner/@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " main-cycle fulfilled spawnerConfigIdx=" << spawnerConfigIdx << ", frames_to_fire=" << triggerConfigFromTiled->delayed_frames() << ", nextWavePickableCount=" << spawnerConfig->pickup_type_list_size() << ", oldQuota=" << oldQuota << ", next main_cycle_mask_to_fulfill=" << nextTrigger->main_cycle_mask_to_fulfill() << std::endl;
        Debug::Log(oss.str(), DColor::Orange);
#endif

        recordFulfilledTrigger(stepResult, &currTrigger); 
    } else if (subCycleCooledDown) {
        nextTrigger->set_state(TriggerState::TrSubCycleReady);
        nextTrigger->set_frames_in_state(0);
    }
}

void BaseBattle::stepReflectingPoolTriggerState(const int currRdfId, const Trigger& currTrigger, Trigger* nextTrigger, RenderFrame* nextRdf, StepResult* stepResult) {
    /*
    Shop-window states on the existing Trigger fields:
      TrReady       -> wish available, in-range F can open it (see the character-job request branch).
      TrCoolingDown -> open/awaiting choice; owner = offender_ud; frames_in_state is the deterministic timeout.
      TrExhausted   -> wish done for this round (quota = 0).
    Open/cancel/choice transitions from input are committed in settleReflectingPoolInteractions (same step), so this
    handler only normalizes the copied state and applies the timeout. Nothing is stored outside RenderFrame; C# panel
    visibility follows TrCoolingDown + self offender_ud, not input history. A zero/no-choice input is a no-op, so the
    window stays open until timeout/choice/cancel; only an IFD carrying the open request or a submitted command can
    be lost to force-confirmation.
    */
    if (TriggerState::TrCoolingDown == currTrigger.state()) {
        // The open-window timeout is carried by this trigger's TriggerConfigFromTiled.RecoveryFrames so C# can scope
        // it per battle mode (OnlineArenaBattleConfig for all Arena battles; Story 60 s). Fallback keeps old snapshots safe.
        int openTimeoutFrames = REFLECTING_POOL_OPEN_TIMEOUT_FRAMES;
        auto cfgIt = triggerConfigFromTileDict.find(currTrigger.id());
        if (cfgIt != triggerConfigFromTileDict.end() && cfgIt->second->recovery_frames() > 0) {
            openTimeoutFrames = cfgIt->second->recovery_frames();
        }
        if (currTrigger.frames_in_state() >= openTimeoutFrames) {
            nextTrigger->set_state(TriggerState::TrReady);
            nextTrigger->set_frames_in_state(0);
            nextTrigger->set_frames_to_recover(0);
            nextTrigger->set_offender_ud(0);
            nextTrigger->set_offender_bullet_team_id(0);
        }
        return;
    }
    if (TriggerState::TrExhausted == currTrigger.state() || 0 >= currTrigger.quota()) {
        nextTrigger->set_state(TriggerState::TrExhausted);
        nextTrigger->set_quota(0);
        nextTrigger->set_frames_in_state(0);
        nextTrigger->set_offender_ud(0);
        return;
    }
    // Ready (or a stale non-shop state copied from old data): make it a clean available wish.
    nextTrigger->set_state(TriggerState::TrReady);
    nextTrigger->set_frames_in_state(0);
    nextTrigger->set_frames_to_recover(0);
    nextTrigger->set_offender_ud(0);
    nextTrigger->set_offender_bullet_team_id(0);
}

void BaseBattle::settleReflectingPoolInteractions(const int currRdfId, RenderFrame* nextRdf, const InputFrameDownsync* ifd, const uint32_t playersCntIn) {
    const int reqCapacity = static_cast<int>(pendingShopOpens.size());
    const int reqCnt = std::min(mNextRdfShopOpenCnt.load(std::memory_order_relaxed), reqCapacity);

    // 1) Open windows from Pattern-F requests recorded by the player jobs. Lowest player UD wins a same-step tie,
    // independent of job completion order.
    for (int i = 0; i < nextRdf->trigger_count(); i++) {
        Trigger* tr = nextRdf->mutable_triggers(i);
        if (TRT_REFLECTING_POOL != tr->trt()) continue;
        if (TriggerState::TrReady != tr->state() || 0 >= tr->quota()) continue;
        const uint64_t triggerUd = calcUserData(*tr);
        uint64_t bestPlayerUd = 0;
        for (int r = 0; r < reqCnt; r++) {
            const PendingShopOpen& req = pendingShopOpens[r];
            if (req.triggerUd != triggerUd) continue;
            // Input list is indexed by player-array index (0-based), while a player UD is UDT_PLAYER + joinIndex
            // where joinIndex is 1-based.
            const int64_t joinIndex = static_cast<int64_t>(req.playerUd - UDT_PLAYER);
            const int playerIdx = static_cast<int>(joinIndex) - 1;
            if (playerIdx < 0 || playerIdx >= ifd->input_list_size()) continue;
            const uint64_t rawInputForPlayer = ifd->input_list(playerIdx);
            if (0 == ((rawInputForPlayer >> 9) & 1ULL)) continue;
            if (0 == bestPlayerUd || req.playerUd < bestPlayerUd) bestPlayerUd = req.playerUd;
        }
        if (0 == bestPlayerUd) continue;
        CharacterDownsync* openerChd = mutableNextChdFromUd(bestPlayerUd);
        if (nullptr == openerChd || 0 >= openerChd->hp() || CharacterState::Dying == openerChd->ch_state()) continue;
        tr->set_state(TriggerState::TrCoolingDown);
        tr->set_frames_in_state(0);
        // "elapse1RdfForTrigger" converts any TrCoolingDown trigger whose frames_to_recover reaches 0 into the generic
        // TrCooledDown state; keep it above our own open-window timeout so the shop state is not overwritten early.
        int openTimeoutFrames = REFLECTING_POOL_OPEN_TIMEOUT_FRAMES;
        auto cfgIt = triggerConfigFromTileDict.find(tr->id());
        if (cfgIt != triggerConfigFromTileDict.end() && cfgIt->second->recovery_frames() > 0) {
            openTimeoutFrames = cfgIt->second->recovery_frames();
        }
        tr->set_frames_to_recover(openTimeoutFrames + 1);
        tr->set_offender_ud(bestPlayerUd);
        tr->set_offender_bullet_team_id(0);
    }

    // 2) Choice/cancel bits from the normal per-player input command. Applied atomically to the next frame; no
    // StepResult/extra RPC and no input-frame schema change. Zero/no-choice bits are a no-op: an already-open window
    // remains owned by the same player until its timeout or a later command.
    const int inputCnt = (nullptr != ifd) ? std::min<int>(ifd->input_list_size(), static_cast<int>(playersCntIn)) : 0;
    for (int pi = 0; pi < static_cast<int>(playersCntIn); pi++) {
        const uint64_t rawInput = (pi < inputCnt) ? ifd->input_list(pi) : 0ULL;
        const uint64_t choiceCode = (rawInput & SHOP_CMD_CHOICE_MASK) >> SHOP_CMD_CHOICE_SHIFT;
        const bool cancelRequested = (0 != (rawInput & SHOP_CMD_CANCEL_BIT));
        if (0 == choiceCode && !cancelRequested) continue;

        PlayerCharacterDownsync* player = nextRdf->mutable_players(pi);
        const uint64_t playerUd = calcUserData(*player);
        CharacterDownsync* chd = player->mutable_chd();
        for (int i = 0; i < nextRdf->trigger_count(); i++) {
            Trigger* tr = nextRdf->mutable_triggers(i);
            if (TRT_REFLECTING_POOL != tr->trt()) continue;
            if (TriggerState::TrCoolingDown != tr->state() || tr->offender_ud() != playerUd) continue;

            if (cancelRequested) {
                tr->set_state(0 < tr->quota() ? TriggerState::TrReady : TriggerState::TrExhausted);
                tr->set_frames_in_state(0);
                tr->set_frames_to_recover(0);
                tr->set_offender_ud(0);
                tr->set_offender_bullet_team_id(0);
                break;
            }
            if (choiceCode < 1 || choiceCode > 3) break; // invalid option code is ignored deterministically
            const int optionIdx = static_cast<int>(choiceCode - 1);
            const uint64_t bit = (0 == optionIdx ? ATTR_POWERUP_SUPER_CHARGE_PLUS1 : (1 == optionIdx ? ATTR_POWERUP_MAX_HP_PLUS20 : ATTR_POWERUP_HPSMALL_HEAL_PLUS10));
            if (0 != (chd->attr_powerup_state() & bit)) break; // already owned this telling/round
            if (0 >= chd->hp() || CharacterState::Dying == chd->ch_state()) break;

            const CharacterConfig* cc = getCc(chd->species_id());
            if (nullptr == cc) break;
            if (0 == optionIdx) {
                if (!chd->has_super_atk_gauge()) break;
                const InventorySlotConfig* gaugeCfg = resolveSuperAtkGaugeConfig(cc, chd->skill_tree_state());
                if (nullptr == gaugeCfg) break;
                InventorySlot* gauge = chd->mutable_super_atk_gauge();
                const int curQuota = gauge->quota();
                if (curQuota >= static_cast<int>(gaugeCfg->quota())) break; // Borrowed Spark is MAX while full
            }

            const uint64_t newState = chd->attr_powerup_state() | bit;
            chd->set_attr_powerup_state(newState);
            if (1 == optionIdx) {
                const int effMax = calcEffectiveMaxHp(cc, *chd);
                const int newHp = std::min(effMax, chd->hp() + 20);
                chd->set_hp(newHp);
            } else if (0 == optionIdx) {
                InventorySlot* gauge = chd->mutable_super_atk_gauge();
                const InventorySlotConfig* gaugeCfg = resolveSuperAtkGaugeConfig(cc, chd->skill_tree_state());
                const int cap = static_cast<int>(gaugeCfg->quota());
                gauge->set_quota(std::min(cap, static_cast<int>(gauge->quota()) + 1));
            }

            tr->set_state(TriggerState::TrExhausted);
            tr->set_quota(0);
            tr->set_frames_in_state(0);
            tr->set_frames_to_recover(0);
            tr->set_offender_ud(0);
            tr->set_offender_bullet_team_id(0);
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "@currRdfId=" << currRdfId << ", ReflectingPool wish done by playerUd=" << playerUd
                << " option=" << optionIdx << " attrState=0x" << std::hex << newState << std::dec << std::endl;
            Debug::Log(oss.str(), DColor::Orange);
#endif
            break;
        }
    }
}

void BaseBattle::stepSingleIndiWaveNpcSpawner(const int currRdfId, const Trigger& currTrigger, Trigger* nextTrigger, RenderFrame* nextRdf, StepResult* stepResult, const uint32_t prevFrameNpcCount) {
    uint32_t steppingTriggerId = currTrigger.id();
    JPH_ASSERT(triggerConfigFromTileDict.count(steppingTriggerId));
    auto* triggerConfigFromTiled = triggerConfigFromTileDict.at(steppingTriggerId);
    
    bool mainCycleFulfilled = (TriggerState::TrReady == currTrigger.state()  && 0 == currTrigger.main_cycle_mask_to_fulfill());
    bool mainCycleExhaustedYetFulfilled = (TriggerState::TrExhaustedYetListening == currTrigger.state() && 0 == currTrigger.main_cycle_mask_to_fulfill());
    bool subCycleFulfilled = (trSubCycleStates.count(currTrigger.state()) && 0 == currTrigger.sub_cycle_mask_to_fulfill());

    bool subCycleCooledDown = (TriggerState::TrSubCycleCooledDown == currTrigger.state());

    int oldQuota = currTrigger.quota();

    bool subCycleTicked = (trActiveSubCycleStates.count(currTrigger.state()) && 0 >= currTrigger.frames_to_fire());
    int spawnerConfigIdx = triggerConfigFromTiled->quota() - oldQuota;
    int oldSubCycleIdx = currTrigger.sub_cycle_index();
    
    if (subCycleFulfilled) {
        // Return to listen to main-cycle signal 
        if (0 < oldQuota) {
            nextTrigger->set_state(TriggerState::TrReady);
        } else {
            nextTrigger->set_state(TriggerState::TrExhaustedYetListening);
        }

        nextTrigger->set_main_cycle_mask_to_fulfill(1);

        if (globalPrimitiveConsts->terminating_trigger_id() != triggerConfigFromTiled->publishing_to_trigger_id_upon_exhausted()) {
            // [WARNING] For "trts().indi_wave_npc_spawner", we should report to "publishing_to_trigger_id_upon_exhausted" upon "sub-cycle fulfilled" instead of "main-cycle exhausted".
            uint64_t nextReceivingTriggerUd = calcTriggerUserData(triggerConfigFromTiled->publishing_to_trigger_id_upon_exhausted());
            Trigger* nextReceivingTrigger = transientUdToNextTrigger.at(nextReceivingTriggerUd);
            const TriggerConfig& receivingTriggerConfig = globalConfigConsts->trigger_configs().at(nextReceivingTrigger->trt());
            publishToTrigger(currRdfId, triggerConfigFromTiled->publishing_mask_upon_exhausted(), currTrigger.offender_ud(), currTrigger.offender_bullet_team_id(), nextReceivingTrigger, receivingTriggerConfig);

#ifndef NDEBUG
            std::ostringstream oss;
            oss << "stepSingleIndiWaveNpcSpawner/@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " sub-cycle fulfilled with oldQuota=" << oldQuota << ", oldSubCycleIdx=" << oldSubCycleIdx << ", publishing_to_trigger_id_upon_exhausted=" << triggerConfigFromTiled->publishing_to_trigger_id_upon_exhausted() << ", next trigger-state=" << nextTrigger->state() << ", nextReceivingTrigger->main_cycle_mask_to_fulfill=" << nextReceivingTrigger->main_cycle_mask_to_fulfill() << std::endl;
            Debug::Log(oss.str(), DColor::Orange);
#endif
        } else {
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "stepSingleIndiWaveNpcSpawner/@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " sub-cycle fulfilled with oldQuota=" << oldQuota << ", oldSubCycleIdx=" << oldSubCycleIdx << ", no target to publish, next trigger-state=" << nextTrigger->state() << std::endl;
            Debug::Log(oss.str(), DColor::Orange);
#endif
        }

        nextTrigger->set_frames_in_state(0);
    } else if (subCycleTicked) {
/*
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "stepSingleIndiWaveNpcSpawner/@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " sub-cycle ticking at oldSubCycleIdx=" << oldSubCycleIdx << ", spawnerConfigIdx=" << spawnerConfigIdx << ", oldQuota=" << oldQuota << ", curr trigger_state=" << (int)currTrigger.state() << std::endl;
        Debug::Log(oss.str(), DColor::Orange);
#endif
*/
        int newSubCycleIdx = oldSubCycleIdx + 1;
        nextTrigger->set_sub_cycle_index(newSubCycleIdx);
        nextTrigger->set_frames_in_state(0);
        auto spawnerConfig = lowerBoundForSpawnerConfig(spawnerConfigIdx, triggerConfigFromTiled->character_spawner_time_seq());

        uint32_t chSpeciesId = spawnerConfig->species_id_list(oldSubCycleIdx);
        uint64_t initOp = (oldSubCycleIdx < spawnerConfig->init_op_list_size() ? spawnerConfig->init_op_list(oldSubCycleIdx) : 0);
        float qx = 0, qy = 0, qz = 0, qw = 1;
        if (0 != initOp) {
            InputFrameDecoded ifDecodedHolder;
            decodeInput(initOp, &ifDecodedHolder);
            if (0 > ifDecodedHolder.dx()) {
                qx = 0;
                qy = 1;
                qz = 0;
                qw = 0;
            }
        } else if (0 != triggerConfigFromTiled->init_q_x() || 0 != triggerConfigFromTiled->init_q_y()  || 0 != triggerConfigFromTiled->init_q_z() || 0 != triggerConfigFromTiled->init_q_w()) {
            qx = triggerConfigFromTiled->init_q_x();
            qy = triggerConfigFromTiled->init_q_y();
            qz = triggerConfigFromTiled->init_q_z();
            qw = triggerConfigFromTiled->init_q_w();
        }
       
        addNewNpcToNextFrame(currRdfId, currTrigger.x(), currTrigger.y(), qx, qy, qz, qw, chSpeciesId, currTrigger.bullet_team_id(), NpcGoal::NPatrol /* TODO */, 0, nextRdf, currTrigger.id(), currTrigger.sub_cycle_gen_mask_counter(), globalPrimitiveConsts->terminating_trigger_id(), ((uint64_t)currTrigger.id() << 32) | (uint32_t)oldSubCycleIdx, prevFrameNpcCount);

        if (newSubCycleIdx < spawnerConfig->species_id_list_size()) {
            nextTrigger->set_state(TriggerState::TrSubCycleCoolingDown);
            nextTrigger->set_frames_to_fire(triggerConfigFromTiled->sub_cycle_trigger_frames());
            nextTrigger->set_sub_cycle_gen_mask_counter((currTrigger.sub_cycle_gen_mask_counter() << 1));
        } else {
            nextTrigger->set_state(TriggerState::TrSubCycleExhausted);
            nextTrigger->set_frames_to_fire(0);
            nextTrigger->set_sub_cycle_gen_mask_counter(0);
        }

#ifndef NDEBUG
        std::ostringstream oss2;
        oss2 << "@stepSingleIndiWaveNpcSpawner/currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " sub-cycle ticked to add new npc oldSubCycleIdx=" << oldSubCycleIdx << ", chSpeciesId=" << chSpeciesId << ", curr gen_mask_counter=" << currTrigger.sub_cycle_gen_mask_counter() << ", mNextRdfNpcCount=" << mNextRdfNpcCount.load() << ", oldQuota=" << oldQuota << ", next main_cycle_mask_to_fulfill=" << nextTrigger->main_cycle_mask_to_fulfill() << ", next sub_cycle_mask_to_fulfill=" << nextTrigger->sub_cycle_mask_to_fulfill() << ", current sub_cycle_quota=" << spawnerConfig->species_id_list_size() << ", next trigger_state=" << (int)nextTrigger->state() << std::endl;
        Debug::Log(oss2.str(), DColor::Orange);
#endif
    } else if (mainCycleExhaustedYetFulfilled) {
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "stepSingleIndiWaveNpcSpawner/@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " main-cycle exhausted yet fulfilled, oldQuota=" << oldQuota;
        Debug::Log(oss.str(), DColor::Orange);
#endif

        recordFulfilledTrigger(stepResult, &currTrigger); 
    } else if (mainCycleFulfilled) {
        int newQuota = oldQuota - 1;
        if (0 > newQuota) {
            newQuota = 0;
        }
        spawnerConfigIdx += 1;
        nextTrigger->set_quota(newQuota);
        nextTrigger->set_state(TriggerState::TrSubCycleReady);
        nextTrigger->set_frames_in_state(0);
        nextTrigger->set_frames_to_fire(triggerConfigFromTiled->delayed_frames());
        auto spawnerConfig = lowerBoundForSpawnerConfig(spawnerConfigIdx, triggerConfigFromTiled->character_spawner_time_seq());
        nextTrigger->set_sub_cycle_index(0);
        nextTrigger->set_sub_cycle_gen_mask_counter(1); // important initializer
        nextTrigger->set_sub_cycle_mask_to_fulfill((1UL << spawnerConfig->species_id_list_size()) - 1);

#ifndef NDEBUG
        std::ostringstream oss;
        oss << "stepSingleIndiWaveNpcSpawner/@currRdfId=" << currRdfId << ", steppingTriggerId=" << steppingTriggerId << " main-cycle fulfilled spawnerConfigIdx=" << spawnerConfigIdx << ", frames_to_fire=" << triggerConfigFromTiled->delayed_frames() << ", nextWaveNpcCount=" << spawnerConfig->species_id_list_size() << ", oldQuota=" << oldQuota << ", next main_cycle_mask_to_fulfill=" << nextTrigger->main_cycle_mask_to_fulfill() << ", next sub_cycle_mask_to_fulfill=" << nextTrigger->sub_cycle_mask_to_fulfill() << std::endl;
        Debug::Log(oss.str(), DColor::Orange);
#endif

        recordFulfilledTrigger(stepResult, &currTrigger); 
    } else if (subCycleCooledDown) {
        nextTrigger->set_state(TriggerState::TrSubCycleReady);
        nextTrigger->set_frames_in_state(0);
    }
}

void BaseBattle::calcSingleBulletEffDamage(const int currRdfId, const CharacterDownsync* nextVictimChd, const Vec3 nextVictimFacing, const CharacterConfig* nextVictimCc, const Bullet* rhsCurrBl, const BulletConfig* rhsBlConfig, const bool isAllyTargetingBl, int* outBulletEffDamage, int* outBulletDef1QuotaReduction, bool* outSuccessfulDef1) {
    if (isAllyTargetingBl) {
        if (CharacterState::Dying == nextVictimChd->ch_state()) {
            *outBulletEffDamage = 0;
            *outBulletDef1QuotaReduction = 0;
            *outSuccessfulDef1 = false;
        } else {
            *outBulletEffDamage = rhsBlConfig->damage();
            *outBulletDef1QuotaReduction = 0;
            *outSuccessfulDef1 = false;
        }
        return;
    }

    Vec3 rhsCurrBlFacing = Quat(rhsCurrBl->q_x(), rhsCurrBl->q_y(), rhsCurrBl->q_z(), rhsCurrBl->q_w())*Vec3::sAxisX();

    const bool bulletInFrontOfVictim = (0 > nextVictimFacing.GetX()*rhsCurrBlFacing.GetX());
    // [M2-4] A BlowUp hit is the super finisher's unguardable hit: when it would actually blow the victim up,
    // it lands at full damage and does not chip the always-on Def1 guard (nor give the victim a successfulDef1
    // that would suppress BlownUp1). Manual Def1 blocks are not changed; a blow-up with omit_gravity still
    // cannot blow the victim up and therefore stays guardable.
    const bool blowUpAppliesToVictim = (rhsBlConfig->blow_up() || (rhsBlConfig->blow_up_on_air_hit_only() && 0 == nextVictimChd->ground_ud()))
                                       && !nextVictimCc->omit_gravity();
    const bool inEffDef1Attempt = (bulletInFrontOfVictim && Def1 == nextVictimChd->ch_state() && nextVictimCc->def1_startup_frames() < nextVictimChd->frames_in_ch_state())
                                    ||
                                  (nextVictimCc->always_def1() && !blowUpAppliesToVictim && !noOpSet.count(nextVictimChd->ch_state()) && !atkedSet.count(nextVictimChd->ch_state()));
    
    *outSuccessfulDef1 = (inEffDef1Attempt && 0 < nextVictimChd->remaining_def1_quota());
    bool eleWeaknessHit = 0 < (nextVictimCc->ele_weakness() & rhsBlConfig->elemental_attrs());
    bool eleResistanceHit = 0 < (nextVictimCc->ele_resistance() & rhsBlConfig->elemental_attrs());
    if (eleWeaknessHit && !nextVictimCc->def1_defies_ele_weakness()) {
        *outSuccessfulDef1 = false;
    }

    if (*outSuccessfulDef1) {
        *outBulletDef1QuotaReduction = (1 + rhsBlConfig->guard_breaker_extra_hit_cnt());
        int minimumDamage = (0 == nextVictimCc->def1_damage_yield() ? 0 : 1);
        int candidateDamage = minimumDamage;
        if (eleWeaknessHit) {
            candidateDamage = (int)std::floor(ELE_WEAKNESS_DEFAULT_YIELD * nextVictimCc->def1_damage_yield() * rhsBlConfig->damage());
        } else if (eleResistanceHit) {
            candidateDamage = (int)std::floor(ELE_RESISTANCE_DEFAULT_YIELD * nextVictimCc->def1_damage_yield() * rhsBlConfig->damage());
        } else {
            candidateDamage = (int)std::floor(nextVictimCc->def1_damage_yield() * rhsBlConfig->damage());
        }
        if (0 < rhsBlConfig->damage() && 0 >= candidateDamage) {
            candidateDamage = minimumDamage;
        }
        *outBulletEffDamage = candidateDamage;
    } else {
        if (eleWeaknessHit) {
            *outBulletEffDamage = (int)std::floor(ELE_WEAKNESS_DEFAULT_YIELD * rhsBlConfig->damage());
        } else if (eleResistanceHit) {
            *outBulletEffDamage = (int)std::floor(ELE_RESISTANCE_DEFAULT_YIELD * rhsBlConfig->damage());
        } else {
            *outBulletEffDamage = rhsBlConfig->damage();
        }
    }
}

void BaseBattle::calcSingleBulletEffDamage(const int currRdfId, const Trap* nextVictimTp, const TrapConfig* nextVictimTpConfig, const TrapConfigFromTiled* nextVictimTpConfigFromTiled, const Bullet* rhsCurrBl, const BulletConfig* rhsBlConfig, int* outBulletEffDamage) {
    if (!nextVictimTpConfigFromTiled->destructible()) {
        return;
    }

    *outBulletEffDamage = rhsBlConfig->damage();
}

void BaseBattle::handleLhsCharacterCollisionWithRhsBullet(
    const int currRdfId, 
    RenderFrame* nextRdf,
    const uint64_t udLhs, const uint64_t udtLhs, const CharacterDownsync* currChd, const bool currIsFlying, CharacterDownsync* nextChd, const Vec3& nextChdFacing,
    const uint64_t udRhs, const uint64_t udtRhs, 
    const ContactPoints& contactPointsLhs,
    const int32_t damageYieldPct, const bool absorb,
    uint32_t& outNewEffDebuffSpeciesId, int& outNewDamage, bool& outNewEffAtked, bool& outNewEffBlownUp, int& outNewEffFramesToRecover, int& outEffDef1QuotaReduction, float& outNewEffPushbackVelX, float& outNewEffPushbackVelY, uint64_t& outClosestOffenderUd, int& outClosestOffenderBulletTeamId, float& outClosestOffenderScore, Vec3& outClosestOffenderPosDiff, bool &outShouldSkipGroundServing, bool &outShouldSkipWallServing) {

    if (!transientUdToCurrBl.count(udRhs)) {
#ifndef NDEBUG
        std::ostringstream oss;
        auto bulletId = getUDPayload(udRhs);
        oss << "handleLhsCharacterCollision/nextBl with currRdfId=" << currRdfId << ", id=" << bulletId << " is NOT FOUND" << std::endl;
        Debug::Log(oss.str(), DColor::Orange);
#endif
        return;
    }
    
    const Bullet* rhsCurrBl = transientUdToCurrBl.at(udRhs);
    if (BulletState::Active != rhsCurrBl->bl_state()) {
        return;
    }
    const Skill* rhsSkill = nullptr;
    const BulletConfig* rhsBlConfig = nullptr;
    FindBulletConfig(rhsCurrBl->skill_id(), rhsCurrBl->active_skill_hit(), rhsSkill, rhsBlConfig, globalConfigConsts->skill_configs());

    if (rhsBlConfig->provides_y_hard_pushback_top()) {
        outShouldSkipGroundServing = false;
    }

    if (rhsBlConfig->provides_x_hard_pushback()) {
        outShouldSkipWallServing = false;
    }

    if (0 < currChd->frames_invincible()) {
        return;
    }

    if (rhsBlConfig->remains_upon_hit()) {
        int immuneRcdI = 0;
        bool shouldBeImmune = false;
        while (immuneRcdI < nextChd->bir_count()) {
            auto& candidate = nextChd->bullet_immune_records(immuneRcdI);
            if (globalPrimitiveConsts->terminating_bullet_id() == candidate.bullet_id()) break;
            if (candidate.bullet_id() == rhsCurrBl->id()) {
                shouldBeImmune = true;
                return;
            }
            immuneRcdI++;
        }

        if (immuneRcdI >= globalPrimitiveConsts->default_per_character_immune_bullet_record_capacity()) {
            // [REMINDER] A special case to prevent a character to take too much damage simultaneously.
            shouldBeImmune = true;
        }

        if (shouldBeImmune) {
            return;
        }

        int nextImmuneRcdI = immuneRcdI;
        int terminatingImmuneRcdI = nextImmuneRcdI + 1;
        auto nextImmuneRcd = nextImmuneRcdI < nextChd->bullet_immune_records_size() ? nextChd->mutable_bullet_immune_records(nextImmuneRcdI) : nextChd->add_bullet_immune_records();
        nextImmuneRcd->set_bullet_id(rhsCurrBl->id());
        int effImmuneRdfCnt = 2 + std::min(rhsBlConfig->hit_stun_frames(), rhsBlConfig->active_frames());
        if (rhsBlConfig->hopper_missile() && 0 < rhsBlConfig->repeat_quota()) {
            // A hopping bolt must not bounce straight back onto the victim it just left.
            effImmuneRdfCnt = std::max(effImmuneRdfCnt, rhsBlConfig->hit_stun_frames() * 8);
        }
        if (TerrainMelee == rhsBlConfig->b_type()) {
            effImmuneRdfCnt <<= 2;
        }
        nextImmuneRcd->set_remaining_lifetime_rdf_count(effImmuneRdfCnt);

        if (terminatingImmuneRcdI < nextChd->bullet_immune_records_size()) {
            auto terminatingImmuneRcd = nextChd->mutable_bullet_immune_records(terminatingImmuneRcdI);
            terminatingImmuneRcd->set_bullet_id(globalPrimitiveConsts->terminating_bullet_id());
            terminatingImmuneRcd->set_remaining_lifetime_rdf_count(0);
        }
        nextChd->set_bir_count(terminatingImmuneRcdI);
    }

    if (absorb) {
        /*
        Total absorb by a "CPK_SHIELD" sub-shape. Intentionally AFTER the "remains_upon_hit" immune-record block
        above, so a lingering multihit bullet cannot re-test the shield every frame.
        */
        return;
    }

    bool successfulDef1 = false;
    int effSingleBlDamage = 0, effSingleBlDef1QuotaReduction = 0;
    const CharacterConfig* cc = getCc(nextChd->species_id());
    calcSingleBulletEffDamage(currRdfId, nextChd, nextChdFacing, cc, rhsCurrBl, rhsBlConfig, false /* TODO */, &effSingleBlDamage, &effSingleBlDef1QuotaReduction, &successfulDef1);

    /*
    [REMINDER] Multipart characters route damage per sub-shape role: a hit on a "CPK_SHIELD" sub-shape is totally
    absorbed (no damage/stun/quota/gauge/pushback, and the bullet still vanishes on the bullet side), while a hit on
    a "CPK_HURTBOX" sub-shape is scaled by "damage_yield_pct" (head 100, body 80, ...).
    */
    const int32_t effYieldPct = std::max<int32_t>(0, std::min<int32_t>(100, damageYieldPct));
    if (100 != effYieldPct) {
        effSingleBlDamage = (effSingleBlDamage * effYieldPct) / 100;
    }

    outNewDamage += effSingleBlDamage; 
    outEffDef1QuotaReduction += effSingleBlDef1QuotaReduction;
    bool attemptedButFailedToBlowUp = false;
    if (0 < effSingleBlDamage) {
        outShouldSkipGroundServing = true;
        outShouldSkipWallServing = true;

        nextChd->set_frames_to_omit_soft_pushback(0);

/*
#ifndef NDEBUG
        if (UDT_PLAYER == udtLhs) {
            std::ostringstream oss;
            auto bulletId = rhsCurrBl->id();
            oss << "handleLhsCharacterCollision/nextBl with currRdfId=" << currRdfId << ", bulletId=" << bulletId << " hits Player ud=" << udLhs << " with effSingleBlDamage=" << effSingleBlDamage << std::endl;
            Debug::Log(oss.str(), DColor::Orange);
        } else if (UDT_NPC == udtLhs) {
            std::ostringstream oss;
            auto bulletId = rhsCurrBl->id();
            oss << "handleLhsCharacterCollision/nextBl with currRdfId=" << currRdfId << ", bulletId=" << bulletId << " hits Npc ud=" << udLhs << " with effSingleBlDamage=" << effSingleBlDamage << std::endl;
            Debug::Log(oss.str(), DColor::Orange);
        }
#endif
*/
        
        bool effBlownUpByThisBullet = false;
        // [REMINDER] An active Freeze only changes how the BlowUp is rendered (see "isNoOpForFrozenPose" in the
        // frontend); the simulation transition runs exactly like any other victim's.
        if (rhsBlConfig->blow_up() || (rhsBlConfig->blow_up_on_air_hit_only() && 0 == currChd->ground_ud())) {
            if (!cc->omit_gravity() && !successfulDef1) {       
                effBlownUpByThisBullet = true;
            }
        }

        outNewEffBlownUp |= effBlownUpByThisBullet;
        attemptedButFailedToBlowUp = (rhsBlConfig->blow_up() || rhsBlConfig->blow_up_on_air_hit_only()) && (false == effBlownUpByThisBullet);

        uint64_t rhsOffenderUd = rhsCurrBl->offender_ud();
        uint64_t rhsOffenderUdt = getUDT(rhsCurrBl->offender_ud());
        int rhsOffenderBulletTeamId = rhsCurrBl->team_id();
         
        switch (rhsOffenderUdt) {
            case UDT_PLAYER:
            case UDT_NPC: {
                const CharacterDownsync& rhsOffenderChd = immutableCurrChdFromUd(rhsOffenderUdt, rhsOffenderUd); 
                float newDx = rhsOffenderChd.x() - currChd->x();
                float newDy = rhsOffenderChd.y() - currChd->y();
                float newDz = rhsOffenderChd.z() - currChd->z();
                float newOffenderScore = (newDx*newDx + newDy*newDy + newDz*newDz);
                if (newOffenderScore < outClosestOffenderScore) {
                    outClosestOffenderScore = newOffenderScore;
                    outClosestOffenderUd = rhsOffenderUd; 
                    outClosestOffenderBulletTeamId = rhsOffenderBulletTeamId;
                    outClosestOffenderPosDiff.Set(newDx, newDy, newDz);
                } else if (newOffenderScore == outClosestOffenderScore && (0 == outClosestOffenderUd || rhsOffenderUd < outClosestOffenderUd)) {
                    outClosestOffenderScore = newOffenderScore;
                    outClosestOffenderUd = rhsOffenderUd; 
                    outClosestOffenderBulletTeamId = rhsOffenderBulletTeamId;
                    outClosestOffenderPosDiff.Set(newDx, newDy, newDz);
                }
                break;
            }
            // [TODO] What if "UDT_TRAP"?
            default:
            break;
        }
    }

    float capsuleRadius = 0, capsuleHalfHeight = 0;
    calcChdShape(currChd, currChd->ch_state(), cc, capsuleRadius, capsuleHalfHeight);
    Vec3 hitPos(currChd->x(), currChd->y() + capsuleRadius + capsuleHalfHeight, currChd->z()); 
    Vec3 hitPosAdds(0, 0, 0); 
    int hitPosAddsCnt = 0; 
    for (int k = 0; k < contactPointsLhs.size(); ++k) {
        auto& contactPoint = contactPointsLhs.at(k);
        hitPosAdds += contactPoint;
        hitPosAddsCnt += 1;
    }

    if (0 < hitPosAddsCnt) {
        hitPos += (hitPosAdds/hitPosAddsCnt); 
    }

    if (!rhsBlConfig->no_hit_anim()) {
        addBlHitToNextFrame(currRdfId, nextRdf, rhsCurrBl, hitPos, effSingleBlDamage);
    }

    Quat blQ(rhsCurrBl->q_x(), rhsCurrBl->q_y(), rhsCurrBl->q_z(), rhsCurrBl->q_w());
    
    if (TerrainMelee == rhsBlConfig->b_type()) {
        blQ = cTurnbackAroundYAxis*Quat(currChd->q_x(), currChd->q_y(), currChd->q_z(), currChd->q_w());
    } else {
        BaseBattleCollisionFilter::clampChdQ(blQ, rhsCurrBl->vel_x());
        Vec3 blFacing;
        BaseBattleCollisionFilter::calcQFacing(*rhsCurrBl, blQ, blFacing);
        blQ = (0 < blFacing.GetX() ? cIdentityQ : cTurnbackAroundYAxis);
    }
    
    float pushbackVelYieldX = 1.0f;
    float pushbackVelYieldY = 1.0f; 

    if (!successfulDef1) {
        // [REMINDER] Including "frames_to_recover" extension during "Def1Broken".
        if (rhsBlConfig->hardness() >= cc->hardness()) {
            int effHitStunFramesComparand = (attemptedButFailedToBlowUp ? rhsBlConfig->block_stun_frames() : rhsBlConfig->hit_stun_frames()); 
            if (0 < effHitStunFramesComparand) {
                outNewEffAtked = true;
            }
            if (effHitStunFramesComparand > outNewEffFramesToRecover) {
                outNewEffFramesToRecover = effHitStunFramesComparand; 
                outShouldSkipGroundServing = true;
                outShouldSkipWallServing = true;
            }
        } else {
            //pushbackVelYieldX = cc->def1_damage_yield(); 
            //pushbackVelYieldY = (currIsFlying ? cc->def1_damage_yield() : 0.0f); 
        }
    } else {
        pushbackVelYieldX = cc->def1_damage_yield(); 
        pushbackVelYieldY = (currIsFlying ? cc->def1_damage_yield() : 0.0f); 
        if (rhsBlConfig->block_stun_frames() > outNewEffFramesToRecover) {
            outNewEffFramesToRecover = rhsBlConfig->block_stun_frames(); 
            outShouldSkipGroundServing = true;
            outShouldSkipWallServing = true;
        }
        // [REMINDER] "Def1 -> Def1Broken" is handled separated after all "handleLhsCharacterCollisionWithRhsBullet" are called for the current character.
    }

    /*
    "PseudoKinematicFactor" scales Jolt's contact impulse via invMassScale = 1 - factor; bullet pushback is an explicit
    velocity write, so scale it the same way and skip the write entirely at factor 1.0 (the character keeps its velocity).
    */
    const float kinematicPushbackYield = std::max(0.0f, 1.0f - cc->pseudo_kinematic_factor());
    if (0.0f < kinematicPushbackYield) {
        pushbackVelYieldX *= kinematicPushbackYield;
        pushbackVelYieldY *= kinematicPushbackYield;

        Vec3Arg blInitPushbackVelocity(
            pushbackVelYieldX*rhsBlConfig->pushback_vel_x(), 
            pushbackVelYieldY*rhsBlConfig->pushback_vel_y(), 
            0
        );

        Vec3 blEffPushbackVelocity = blQ*blInitPushbackVelocity;
        if (!attemptedButFailedToBlowUp && globalPrimitiveConsts->no_lock_vel() != rhsBlConfig->pushback_vel_x()) {
            if (globalPrimitiveConsts->no_lock_vel() == outNewEffPushbackVelX || std::fabs(blEffPushbackVelocity.GetX()) > std::fabs(outNewEffPushbackVelX)) {
                outNewEffPushbackVelX =  blEffPushbackVelocity.GetX();
            }
        }
        
        if (!attemptedButFailedToBlowUp && globalPrimitiveConsts->no_lock_vel() != rhsBlConfig->pushback_vel_y()) {
            if (globalPrimitiveConsts->no_lock_vel() == outNewEffPushbackVelY || std::fabs(blEffPushbackVelocity.GetY()) > std::fabs(outNewEffPushbackVelY)) {
                outNewEffPushbackVelY = blEffPushbackVelocity.GetY();
            }
        }
    }

    if (rhsBlConfig->has_buff_config()
        && !(successfulDef1 && cc->def1_defies_debuff())
        && CharacterState::Dying != nextChd->ch_state()
        && BlownUp1 != nextChd->ch_state()) {
        const BuffConfig& bulletBuffConfig = rhsBlConfig->buff_config();
        for (int i = 0; i < bulletBuffConfig.associated_debuffs_size(); ++i) {
            const uint32_t candSpeciesId = bulletBuffConfig.associated_debuffs(i);
            if (globalPrimitiveConsts->terminating_debuff_species_id() == candSpeciesId) continue;
            auto candCfgIt = globalConfigConsts->debuff_configs().find(candSpeciesId);
            if (candCfgIt == globalConfigConsts->debuff_configs().end()) continue;
            const DebuffConfig& candCfg = candCfgIt->second;
            if (candCfg.stock() <= 0) continue;
            if (DebuffType::FrozenPositionLocked != candCfg.type() && DebuffType::PositionLockedOnly != candCfg.type()) continue;
            if (isHigherPriorityIncomingDebuff(candSpeciesId, outNewEffDebuffSpeciesId)) {
                outNewEffDebuffSpeciesId = candSpeciesId;
            }
        }
    }
}

void BaseBattle::handleLhsTrapCollisionWithRhsBullet(
    const int currRdfId, 
    RenderFrame* nextRdf,
    const uint64_t udLhs, const uint64_t udtLhs, const Trap* currTp, const TrapConfig* tpConfig, const TrapConfigFromTiled* tpConfigFromTile, Trap* nextTp,
    const uint64_t udRhs, const uint64_t udtRhs, 
    const ContactPoints& contactPointsLhs,
    int& outNewDamage, float& outNewEffPushbackVelX, float& outNewEffPushbackVelY) {

    if (!transientUdToCurrBl.count(udRhs)) {
#ifndef NDEBUG
        std::ostringstream oss;
        auto bulletId = getUDPayload(udRhs);
        oss << "handleLhsTrapCollision/nextBl with currRdfId=" << currRdfId << ", id=" << bulletId << " is NOT FOUND" << std::endl;
        Debug::Log(oss.str(), DColor::Orange);
#endif
        return;
    }
    
    const Bullet* rhsCurrBl = transientUdToCurrBl.at(udRhs);
    if (BulletState::Active != rhsCurrBl->bl_state()) {
        return;
    }
    const Skill* rhsSkill = nullptr;
    const BulletConfig* rhsBlConfig = nullptr;
    FindBulletConfig(rhsCurrBl->skill_id(), rhsCurrBl->active_skill_hit(), rhsSkill, rhsBlConfig, globalConfigConsts->skill_configs());

    if (rhsBlConfig->remains_upon_hit()) {
        int immuneRcdI = 0;
        bool shouldBeImmune = false;
        while (immuneRcdI < nextTp->bir_count()) {
            auto& candidate = nextTp->bullet_immune_records(immuneRcdI);
            if (globalPrimitiveConsts->terminating_bullet_id() == candidate.bullet_id()) break;
            if (candidate.bullet_id() == rhsCurrBl->id()) {
                shouldBeImmune = true;
                return;
            }
            immuneRcdI++;
        }

        if (immuneRcdI >= globalPrimitiveConsts->default_per_character_immune_bullet_record_capacity()) {
            shouldBeImmune = true;
        }

        if (shouldBeImmune) {
            return;
        }        

        int nextImmuneRcdI = immuneRcdI;
        int terminatingImmuneRcdI = nextImmuneRcdI + 1;
        auto nextImmuneRcd = nextImmuneRcdI < nextTp->bullet_immune_records_size() ? nextTp->mutable_bullet_immune_records(nextImmuneRcdI) : nextTp->add_bullet_immune_records();
        nextImmuneRcd->set_bullet_id(rhsCurrBl->id());
        int effImmuneRdfCnt = 2 + std::min(rhsBlConfig->hit_stun_frames(), rhsBlConfig->active_frames());
        nextImmuneRcd->set_remaining_lifetime_rdf_count(effImmuneRdfCnt);

        if (terminatingImmuneRcdI < nextTp->bullet_immune_records_size()) {
            auto terminatingImmuneRcd = nextTp->mutable_bullet_immune_records(terminatingImmuneRcdI);
            terminatingImmuneRcd->set_bullet_id(globalPrimitiveConsts->terminating_bullet_id());
            terminatingImmuneRcd->set_remaining_lifetime_rdf_count(0);
        }
        nextTp->set_bir_count(terminatingImmuneRcdI);
    }

    bool successfulDef1 = false;
    int effSingleBlDamage = 0;
    if (tpConfigFromTile->destructible()) {
        calcSingleBulletEffDamage(currRdfId, nextTp, tpConfig, tpConfigFromTile, rhsCurrBl, rhsBlConfig, &effSingleBlDamage);
    }

    outNewDamage += effSingleBlDamage; 

    Vec3 hitPos(currTp->x(), currTp->y() + tpConfigFromTile->box_half_size_y(), currTp->z()); 
    Vec3 hitPosAdds(0, 0, 0); 
    int hitPosAddsCnt = 0; 
    for (int k = 0; k < contactPointsLhs.size(); ++k) {
        auto& contactPoint = contactPointsLhs.at(k);
        hitPosAdds += contactPoint;
        hitPosAddsCnt += 1;
    }

    if (0 < hitPosAddsCnt) {
        hitPos += (hitPosAdds/hitPosAddsCnt); 
    }

    if (!rhsBlConfig->no_hit_anim()) {
        addBlHitToNextFrame(currRdfId, nextRdf, rhsCurrBl, hitPos, effSingleBlDamage);
    }

    if (rhsBlConfig->hardness() > tpConfig->hardness() && 1.0f > tpConfig->bl_pushback_attenuation()) {
        Quat blQ(rhsCurrBl->q_x(), rhsCurrBl->q_y(), rhsCurrBl->q_z(), rhsCurrBl->q_w());

        Vec3Arg blInitPushbackVelocity(
            rhsBlConfig->pushback_vel_x() * (1.0f - tpConfig->bl_pushback_attenuation()), 
            rhsBlConfig->pushback_vel_y() * (1.0f - tpConfig->bl_pushback_attenuation()), 
            0
        );

        auto blEffPushbackVelocity = blQ*blInitPushbackVelocity;
        if (globalPrimitiveConsts->no_lock_vel() != rhsBlConfig->pushback_vel_x()) {
            if (globalPrimitiveConsts->no_lock_vel() == outNewEffPushbackVelX || std::abs(blEffPushbackVelocity.GetX()) > std::abs(outNewEffPushbackVelX)) {
                outNewEffPushbackVelX =  blEffPushbackVelocity.GetX();
            }
        }
        
        if (globalPrimitiveConsts->no_lock_vel() != rhsBlConfig->pushback_vel_y()) {
            if (globalPrimitiveConsts->no_lock_vel() == outNewEffPushbackVelY || std::abs(blEffPushbackVelocity.GetY()) > std::abs(outNewEffPushbackVelY)) {
                outNewEffPushbackVelY = blEffPushbackVelocity.GetY();
            }
        }
    }
}

bool BaseBattle::deallocPhySys() {
    if (nullptr == phySys) return false;
    delete phySys;
    phySys = nullptr;
    bi = nullptr;
    biNoLock = nullptr;
    narrowPhaseQueryNoLock = nullptr;

    /*
    [WARNING] Unlike "std::vector" and "std::unordered_map", the customized containers "JPH::StaticArray" and "JPH::UnorderedMap" will deallocate their pointer-typed elements in their destructors.
    - https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Core/Array.h#L337 -> https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Core/Array.h#L249
    - https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Core/HashTable.h#L480 -> https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Core/HashTable.h#L497

    However I only use "dynamicBodyIDs" to hold "BodyID" instances which are NOT pointer-typed and effectively freed once "JPH::StaticArray::clear()" is called, i.e. no need for the heavy duty "JPH::Array".
    */
    return true;
}

bool BaseBattle::GetTrapConfigFromTiledBytes(uint32_t trapId, char* outBytes, long* inOutBytesCntLimit) const {
    if (nullptr == outBytes || nullptr == inOutBytesCntLimit) return false;
    auto it = trapConfigFromTileDict.find(trapId);
    if (it == trapConfigFromTileDict.end() || nullptr == it->second) return false;
    long byteSize = it->second->ByteSizeLong();
    if (byteSize > *inOutBytesCntLimit) return false;
    *inOutBytesCntLimit = byteSize;
    return it->second->SerializeToArray(outBytes, byteSize);
}

void BaseBattle::FindTrapConfig(const uint32_t trapSpeciesId, const uint32_t trapId, const std::unordered_map<uint32_t, const TrapConfigFromTiled*> inTrapConfigFromTileDict, const TrapConfig*& outTpConfig, const TrapConfigFromTiled*& outTpConfigFromTiled, const google::protobuf::Map<uint32_t, TrapConfig>& trapConfigs) const {
    if (globalPrimitiveConsts->terminating_trap_id() == trapId) return;
    auto itTrapConfigs = trapConfigs.find(trapSpeciesId);
    if (itTrapConfigs == trapConfigs.end()) return;
    const TrapConfig& outTpConfigVal = itTrapConfigs->second;
    outTpConfig = &(outTpConfigVal);
    auto itInTrapCfg = inTrapConfigFromTileDict.find(trapId);
    if (itInTrapCfg == inTrapConfigFromTileDict.end()) return;
    const TrapConfigFromTiled* candidate = itInTrapCfg->second;
    // Authored trap ids are per-map, but a snapshot can carry a reused id with another tpt; never bind the
    // wrong per-map box/HP/team config to it.
    if (nullptr != candidate && candidate->tpt() == trapSpeciesId) {
        outTpConfigFromTiled = candidate;
    }
}

void BaseBattle::FindBulletConfig(const uint32_t skillId, const uint32_t skillHit, const Skill*& outSkill, const BulletConfig*& outBulletConfig, const google::protobuf::Map<uint32_t, Skill>& skillConfigs) const {    if (globalPrimitiveConsts->no_skill() == skillId) return;
    if (globalPrimitiveConsts->no_skill_hit() == skillHit) return;
    auto skillIt = skillConfigs.find(skillId);
    JPH_ASSERT(skillIt != skillConfigs.end());
    if (skillIt == skillConfigs.end()) return;
    outSkill = &(skillIt->second);
    if (skillHit > outSkill->hits_size()) {
        outSkill = nullptr;
        outBulletConfig = nullptr;
        return;
    }
    const BulletConfig& targetBlConfig = outSkill->hits(skillHit - 1);
    outBulletConfig = &targetBlConfig;
}

void BaseBattle::calcAimingRay(const uint64_t udt, const uint64_t ud, const CharacterDownsync& nextChd, const Vec3 nextChdFacing, const BodyID& selfBodyID, StepResult* stepResult) {
    const CharacterConfig* cc = getCc(nextChd.species_id());
    const CharacterBattleSpecificConfig* chOverride = getChOverride(ud);
    bool aimingRayWanted = false;
    if (nullptr != stepResult && cc->aiming_ray_at_target()) {
        if (globalPrimitiveConsts->no_skill() != nextChd.active_skill_id() && globalPrimitiveConsts->no_skill_hit() != nextChd.active_skill_hit()) {
            const Skill* activeSkill = nullptr;
            const BulletConfig* activeBlConfig = nullptr;
            FindBulletConfig(nextChd.active_skill_id(), nextChd.active_skill_hit(), activeSkill, activeBlConfig, globalConfigConsts->skill_configs());
            aimingRayWanted = (nullptr != activeBlConfig && nextChd.frames_in_ch_state() <= activeBlConfig->startup_frames());
        }

        if (!aimingRayWanted && 0 != nextChd.locking_on_ud()) {
            auto nextNpcIt = transientUdToNextNpc.find(ud);
            if (nextNpcIt != transientUdToNextNpc.end() && isHuntingNpcGoal(nextNpcIt->second->goal_as_npc())) {
                const CharacterDownsync* lockingOnChd = immutableCurrChdPtrFromUd(nextChd.locking_on_ud());
                if (nullptr != lockingOnChd) {
                    const Vec3 relativePosToLockingOnUd(lockingOnChd->x() - nextChd.x(), lockingOnChd->y() - nextChd.y(), lockingOnChd->z() - nextChd.z());
                    aimingRayWanted = (0 < relativePosToLockingOnUd.Dot(nextChdFacing));
                }
            }
        }
    }
    /*
    A dead or dying character cannot fire, so it needs no aiming ray -- and skipping it here avoids the raycast entirely.
    "hp" is checked as well because a corpse spends a few RDFs in "Atked1"/"InAirAtked1" before "Dying" starts.
    */
    if (nullptr != stepResult && 0 < nextChd.hp() && CharacterState::Dying != nextChd.ch_state() && (((cc->has_btn_b_charging() && globalPrimitiveConsts->btn_b_holding_rdf_cnt_threshold_2() < nextChd.btn_b_holding_rdf_cnt())) || aimingRayWanted)) {
        auto nextChState = nextChd.ch_state();
        bool nextNotDashing = BaseBattleCollisionFilter::chIsNotDashing(nextChd);
        bool nextDashing = !nextNotDashing;
        bool nextWalking = walkingSet.count(nextChState);
        bool nextEffInAir = isEffInAir(nextChd, nextNotDashing);
        bool nextOnWall = onWallSet.count(nextChState);
        bool nextCrouching = isCrouching(nextChState, cc);
        // Preview the skill the next "useSkill" would fire: per-ud override first, then the skill-tree ladder on top,
        // so a cell that only the mask supplies still gets its aiming ray instead of silently skipping it.
        int potentialEncodedPattern = (int)EncodePatternForInitSkill(globalPrimitiveConsts->pattern_released_b(), nextEffInAir, nextCrouching, nextOnWall, nextDashing, nextWalking, false, false, false);
        const auto* initSkillDict = effectiveInitSkillTransit(cc, chOverride);

        // [AIMING RAY] An NPC never releases "PatternB", so the "PatternReleasedB" preview above always misses his
        // transit map (which only carries "PatternB" keys) and would skip the ray entirely. Fall back to the PatternB skill.
        if (cc->aiming_ray_at_target() && !initSkillDict->count(potentialEncodedPattern)) {
            potentialEncodedPattern = (int)EncodePatternForInitSkill(globalPrimitiveConsts->pattern_b(), nextEffInAir, nextCrouching, nextOnWall, nextDashing, nextWalking, false, false, false);
        }

        const auto potentialIt = initSkillDict->find(potentialEncodedPattern);
        const int potentialBaseSkillId = (potentialIt == initSkillDict->end() ? static_cast<int>(globalPrimitiveConsts->no_skill()) : static_cast<int>(potentialIt->second));
        const uint32_t potentialSkillId = static_cast<uint32_t>(skillTreeLookup(cc, nextChd.skill_tree_state(), potentialEncodedPattern, potentialBaseSkillId));
        if (globalConfigConsts->skill_configs().count(potentialSkillId)) {
            const Skill& potentialSkillConfig = globalConfigConsts->skill_configs().at(potentialSkillId);
            const BulletConfig& potentialBulletConfig = potentialSkillConfig.hits(0);
            AimingRayBodyFilter aimingRayCastBodyFilter(((const CharacterDownsync*)&nextChd), (const CharacterDownsync*)&nextChd, selfBodyID, ud, udt, this);

            JPH::Quat offenderEffQ = 0 < nextChdFacing.GetX() ? cIdentityQ : cTurnbackAroundYAxis;
            if (OnWallAtk1 == potentialSkillConfig.bound_ch_state()) {
                offenderEffQ = cTurnbackAroundYAxis * offenderEffQ;
            }
            JPH::Quat offenderEffAimingQ = JPH::Quat(nextChd.aiming_q_x(), nextChd.aiming_q_y(), nextChd.aiming_q_z(), nextChd.aiming_q_w()) * offenderEffQ;

            Vec3 blInitOffset(potentialBulletConfig.hitbox_offset_x(), potentialBulletConfig.hitbox_offset_y(), 0);
            Vec3 blEffOffset = (usesFixedAimOffset(nextChd.species_id()) ? offenderEffQ : offenderEffAimingQ) * blInitOffset;

            RVec3 potentialBulletStPos(nextChd.x() + blEffOffset.GetX(), nextChd.y() + blEffOffset.GetY(), nextChd.z());
            Vec3 blEffAiming = offenderEffAimingQ * cXAxis;
            RVec3 potentialAimingRayFacingVec = globalPrimitiveConsts->default_aiming_ray_length() * blEffAiming;
            RRayCast ray(potentialBulletStPos, potentialAimingRayFacingVec);
            RayCastResult rcResult;
            narrowPhaseQueryNoLock->CastRay(ray, rcResult, {}, {}, aimingRayCastBodyFilter); // [REMINDER] "RayCast direction" MUST come with a magnitude, i.e. DON'T just use a normalized vector!
            const uint32_t slotIdx = mNextRdfAimingRayCount.fetch_add(1, std::memory_order_relaxed);
            AimingRay* newAimingRay = mutablePreallocatedSlot(stepResult->mutable_aiming_rays(), slotIdx);
            if (nullptr != newAimingRay) {
                newAimingRay->set_offender_ud(ud);
                newAimingRay->set_offender_udt(udt);
                newAimingRay->set_st_x(potentialBulletStPos.GetX());
                newAimingRay->set_st_y(potentialBulletStPos.GetY());
                newAimingRay->set_st_z(potentialBulletStPos.GetZ());
                newAimingRay->set_ed_x(potentialBulletStPos.GetX()+rcResult.mFraction*potentialAimingRayFacingVec.GetX());
                newAimingRay->set_ed_y(potentialBulletStPos.GetY()+rcResult.mFraction*potentialAimingRayFacingVec.GetY());
                newAimingRay->set_ed_z(potentialBulletStPos.GetZ()+rcResult.mFraction*potentialAimingRayFacingVec.GetZ());
            } else {
                reportPreallocationOverflow("AimingRay");
                --mNextRdfAimingRayCount;
            }
        }
    }
}
