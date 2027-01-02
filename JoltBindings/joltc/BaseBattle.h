#ifndef BASE_BATTLE_H_
#define BASE_BATTLE_H_ 1

#include "BaseBattleCollisionFilter.h"
#include "FrameRingBuffer.h"
#include "CollisionLayers.h"
#include "CollisionCallbacks.h"
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include "CharacterCollisionCollector.h"
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/CompoundShape.h>
#include <Jolt/Physics/Collision/Shape/MutableCompoundShape.h>
#include "ReusableBattleContainers.h"

#include <vector>
#include <absl/container/flat_hash_set.h>
#include <map>
#include <set>
#include <deque>
#include <string>
#include "DebugLog.h"

/*
[REMINDER] 

It's by design that "JPH::Character" instead of "JPH::CharacterVirtual" is used here while [their differences](https://jrouwe.github.io/JoltPhysics/index.html#character-controllers) are understood.

The lack of use of "BroadPhase" makes "JPH::CharacterVirtual" very inefficient in "Character v.s. Character" collision handling. See [CharacterVsCharacterCollisionSimple](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Character/CharacterVirtual.cpp#L34) for its official default implementation.

My current choice is to
- use "JPH::Character" for efficient "(Regular)Constraint & ContactConstraint" calculation in "JPH::PhysicsSystem" along with other "JPH:Body" instances as well as a "CollisionUdHolder_ThreadSafe" collector in "OnContactCommon", then 
- use the collected "CollisionUdHolder_ThreadSafe" per character to handle application specific state transitions.
*/

typedef struct VectorFloatHasher {
    std::size_t operator()(const std::vector<float>& v) const {
        std::size_t seed = v.size(); // Start with the size of the vector
        for (float i : v) {
            seed ^= std::hash<float>()(i) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        }
        return seed;
    }
} VectorFloatHasher;

// All Jolt symbols are in the JPH namespace
using namespace JPH;
using namespace jtshared;

class JOLTC_EXPORT BaseBattle : public JPH::ContactListener, public BaseBattleCollisionFilter {
public:
    BaseBattle(int renderBufferSize, int inputBufferSize, TempAllocator* inGlobalTempAllocator, ALLOC_T_FUNC<StepResult, google::protobuf::Arena> arenaAllocStepResultFunc);
    virtual ~BaseBattle();

public:
    google::protobuf::Arena pbTempAllocator;
    TempAllocator* globalTempAllocator;

    google::protobuf::Arena pbSemiPermAllocator; // This is a special pb-arena which shares same lifecycle as the "Battle" object itself w.r.t. memory alloc/free

    bool frameLogEnabled = false;
    int playersCnt;
    int startingTriggerCnt = 0;
    int startingTrapCnt = 0;
    int startingTrapCapacity = 0;
    uint64_t allConfirmedMask;
    atomic<uint64_t> inactiveJoinMask; // realtime information
    // Opaque per-peer inactivity state owned by the C# caller: bit 32 = inactive, low 32 bits = reason
    // (0 means active). The native layer only stores/sets/clears the numeric value and keeps
    // "inactiveJoinMask" as its derived active/inactive bitmask.
    // No native lock is needed because write ordering is owned by the C# side of each battle object:
    // - Steam frontend: transitions run on the main thread only (receive loops enqueue snapshots and the
    //   Update poll applies them); P2P send/sweep tasks only read. Moving a clear back into a recv loop or
    //   calling a transition from a background task would break this single-writer assumption.
    // - Authoritative BackendBattle: ordering is owned by backend/jtbattlesrv/Battle/Room.cs (inputBufferLock
    //   covers command/step calls, joinerLock covers join/dismiss lifecycle; see the C#-managed ordering
    //   note in BackendBattle.h). BACKEND_ResetStartRdf and APP_ClearBattle run after joinerLock is
    //   released, so their ordering relies on room state/lifecycle, not on joinerLock.
    // - No native transaction: peerInactiveStates and inactiveJoinMask are separate atomics, so a second
    //   concurrent writer can leave them transiently disagreeing. Keep one writer at a time.
    // Atomic loads/stores and fetch_or/fetch_and still provide cross-thread visibility for readers.
    static constexpr int MAX_PEER_INACTIVE_REASON_SLOTS = 64;
    static constexpr uint64_t PEER_INACTIVE_STATE_INVALID = 0xFFFFFFFFFFFFFFFFull;
    std::atomic<uint64_t> peerInactiveStates[MAX_PEER_INACTIVE_REASON_SLOTS] = {};
    int battleDurationFrames;
    FrameRingBuffer<RenderFrame, google::protobuf::Arena> rdfBuffer;

    static inline RenderFrame* ArenaAllocRdf(google::protobuf::Arena* theAllocator) {
        RenderFrame* rdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
        /*
        [WARNING] Preallocate the top-level arrays at frame creation: the parallel spawners write preallocated slots via
        "mutablePreallocatedSlot" and the per-rdf copy routines copy by the count bookkeeper without growing any field.
        "players" (room capacity), "triggers" and "dynamic_traps" (level data) are preallocated separately in
        "preallocateRdfArrays" once the start rdf is parsed.
        */
        while (rdf->npcs_size() < globalPrimitiveConsts->default_prealloc_npc_capacity()) {
            auto* single = rdf->add_npcs();
            single->set_id(globalPrimitiveConsts->terminating_character_id());
            provisionPreallocatedCharacterDownsync(single->mutable_chd());
        }
        while (rdf->bullets_size() < globalPrimitiveConsts->default_prealloc_bullet_capacity()) {
            auto* single = rdf->add_bullets();
            single->set_id(globalPrimitiveConsts->terminating_bullet_id());
            single->set_bl_state(BulletState::StartUp);
            single->set_q_x(0);
            single->set_q_y(0);
            single->set_q_z(0);
            single->set_q_w(1);
        }
        while (rdf->pickables_size() < globalPrimitiveConsts->default_prealloc_pickable_capacity()) {
            auto* single = rdf->add_pickables();
            single->set_id(globalPrimitiveConsts->terminating_pickable_id());
        }
        while (rdf->dynamic_traps_size() < globalPrimitiveConsts->default_prealloc_trap_capacity()) {
            auto* single = rdf->add_dynamic_traps();
            single->set_id(globalPrimitiveConsts->terminating_trap_id());
            while (single->bullet_immune_records_size() < globalPrimitiveConsts->default_per_character_immune_bullet_record_capacity()) {
                auto* rec = single->add_bullet_immune_records();
                rec->set_bullet_id(globalPrimitiveConsts->terminating_bullet_id());
                rec->set_remaining_lifetime_rdf_count(0);
            }
        }
        while (rdf->triggers_size() < globalPrimitiveConsts->default_prealloc_trigger_capacity()) {
            auto* single = rdf->add_triggers();
            single->set_id(globalPrimitiveConsts->terminating_trigger_id());
        }
        return rdf;
    }

    /*
    [WARNING] Every RenderFrame's top-level arrays ("players"/"npcs"/"bullets"/"pickables"/"dynamic_traps"/"triggers")
    are provisioned in the single-threaded preallocation sites ("ArenaAllocRdf"/"preallocateRdfArrays"/the frame
    factories); the parallel spawners write preallocated pointer slots via "mutablePreallocatedSlot" (scalar repeated
    fields use "set_xxx(slotIdx, value)" after the same bounds check) and "CopyRdf" copies
    those arrays by the count bookkeeper into preallocated slots without calling "add_xxx()". Per-character/per-trap
    nested arrays are not all provisioned up front: "CopyChd"/"CopyTrap" still grow them with "add_xxx()" when needed,
    because one job owns that character or trap at a time (see the "PREALLOCATED SLOT SPAWNING" comment below).
    */
    static inline void reportPreallocationOverflow(const char* what) {
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "Preallocation capacity exceeded for " << what << " -- Increase your preallocation size to allow more Player/NPC/Bullet/Trap/Pickable/Trigger!";
        Debug::Log(oss.str(), DColor::Red);
        JPH_ASSERT(false, oss.str().c_str());
#else
        (void)what;
#endif
    }

    static inline void provisionPreallocatedCharacterDownsync(CharacterDownsync* chd) {
        chd->set_q_x(0);
        chd->set_q_y(0);
        chd->set_q_z(0);
        chd->set_q_w(1);
        chd->set_aiming_q_x(0);
        chd->set_aiming_q_y(0);
        chd->set_aiming_q_z(0);
        chd->set_aiming_q_w(1);
        chd->set_last_damaged_by_ud(0);
        chd->set_last_damaged_by_bullet_team_id(globalPrimitiveConsts->terminating_bullet_team_id());

        while (chd->buff_list_size() < globalPrimitiveConsts->default_per_character_buff_capacity()) {
            Buff* singleBuff = chd->add_buff_list();
            singleBuff->set_species_id(globalPrimitiveConsts->terminating_buff_species_id());
            singleBuff->set_originated_render_frame_id(globalPrimitiveConsts->terminating_render_frame_id());
            singleBuff->set_orig_ch_species_id(globalPrimitiveConsts->ch_species().none());
        }
        while (chd->debuff_list_size() < globalPrimitiveConsts->default_per_character_debuff_capacity()) {
            Debuff* singleDebuff = chd->add_debuff_list();
            singleDebuff->set_species_id(globalPrimitiveConsts->terminating_debuff_species_id());
        }
        while (chd->inventory_slots_size() < globalPrimitiveConsts->default_per_character_inventory_capacity()) {
            InventorySlot* singleSlot = chd->add_inventory_slots();
            singleSlot->set_stock_type(InventorySlotStockType::NoneIv);
        }
        while (chd->bullet_immune_records_size() < globalPrimitiveConsts->default_per_character_immune_bullet_record_capacity()) {
            BulletImmuneRecord* singleRecord = chd->add_bullet_immune_records();
            singleRecord->set_bullet_id(globalPrimitiveConsts->terminating_bullet_id());
            singleRecord->set_remaining_lifetime_rdf_count(0);
        }
        while (chd->kinematic_knobs_size() < cMaxCharacterParts * PART_KNOB_STRIDE) {
            chd->add_kinematic_knobs(0.0f);
        }
    }

    void preallocateRdfArrays(RenderFrame* rdf) {
        while (rdf->players_size() < playersCnt) {
            auto* single = rdf->add_players();
            single->set_join_index(globalPrimitiveConsts->magic_join_index_invalid());
            provisionPreallocatedCharacterDownsync(single->mutable_chd());
        }
        /*
        [WARNING] "triggers" and "dynamic_traps" are level data: their capacity follows the START RDF's counts, just
        like "players" follows the room capacity ("ArenaAllocRdf" only preallocates the "*_prealloc_*_capacity()"
        floor). Without this, a map with more than "default_prealloc_trigger_capacity()" triggers (or
        "default_prealloc_trap_capacity()" traps) would lose the excess in "CopyRdf".
        */
        while (rdf->triggers_size() < startingTriggerCnt) {
            auto* single = rdf->add_triggers();
            single->set_id(globalPrimitiveConsts->terminating_trigger_id());
        }
        while (rdf->dynamic_traps_size() < startingTrapCapacity) {
            auto* single = rdf->add_dynamic_traps();
            single->set_id(globalPrimitiveConsts->terminating_trap_id());
            while (single->bullet_immune_records_size() < globalPrimitiveConsts->default_per_character_immune_bullet_record_capacity()) {
                auto* rec = single->add_bullet_immune_records();
                rec->set_bullet_id(globalPrimitiveConsts->terminating_bullet_id());
                rec->set_remaining_lifetime_rdf_count(0);
            }
        }
    }

    static inline void ArenaFreeRdf(RenderFrame* val, google::protobuf::Arena* theAllocator) {
        if (nullptr == val) return;
        // [WARNING] If there's any "embedded message field", set and release it by "unsafe_arena_set_allocated_xxx/unsafe_arena_release_xxx"
        val->Clear();
    } 
    
    FrameRingBuffer<FrameLog, google::protobuf::Arena> frameLogBuffer;
    static inline FrameLog* ArenaAllocFrameLog(google::protobuf::Arena* theAllocator) {
        return google::protobuf::Arena::Create<FrameLog>(theAllocator);
    }

    static inline void ArenaFreeFrameLog(FrameLog* val, google::protobuf::Arena* theAllocator) {
        if (nullptr == val) return;
        if (val->has_rdf()) {
            val->unsafe_arena_release_rdf();
        }
        val->Clear();
    } 

    /*
    [WARNING] "frameLogBuffer" is addressed by "frameId - StFrameId", so every frame id must
    own a slot even when the step that produced it was skipped by a snatch (timerRdfId jumping
    forward). Otherwise the next "DryPut()" files that frame's log under the skipped id's slot,
    and "APP_GetFrameLog(requestId)" hands out a FrameLog whose Rdf.Id != requestId.
    Pads the skipped ids with empty FrameLogs (no rdf) and returns the slot for "targetRdfId",
    or nullptr when that id has already been evicted.
    */
    inline FrameLog* ensureFrameLogSlotForWrite(int targetRdfId) {
        if (targetRdfId < frameLogBuffer.StFrameId) {
            return nullptr;
        }
        while (frameLogBuffer.EdFrameId <= targetRdfId) {
            FrameLog* holder = frameLogBuffer.DryPut();
            if (nullptr == holder) {
                return nullptr;
            }
            ArenaFreeFrameLog(holder, &pbTempAllocator);
        }
        return frameLogBuffer.GetByFrameId(targetRdfId);
    }

    FrameRingBuffer<InputFrameDownsync, google::protobuf::Arena> ifdBuffer;
    static inline InputFrameDownsync* ArenaAllocIfd(google::protobuf::Arena* theAllocator) {
        return google::protobuf::Arena::Create<InputFrameDownsync>(theAllocator);
    }

    static inline void ArenaFreeIfd(InputFrameDownsync* val, google::protobuf::Arena* theAllocator) {
        if (nullptr == val) return;
        val->Clear();
    }

    FrameRingBuffer<StepResult, google::protobuf::Arena> stepResultBuffer;

    static inline void ArenaFreeStepResult(StepResult* val, google::protobuf::Arena* theAllocator) {
        if (nullptr == val) return;
        val->Clear();
    }

    static inline void ResetStepResult(StepResult* stepResult) {
        stepResult->set_aiming_ray_count(0); // [WARNING] Don't call "clear_aiming_rays" which is designed to be used in a multi-threaded context.
        stepResult->set_fulfilled_triggers_cnt(0); // [WARNING] "fulfilled_triggers" is preallocated & count-driven like "aiming_rays", don't call "clear_fulfilled_triggers".
        stepResult->set_prepared_trigger_uds_cnt(0);
    }

    std::vector<uint64_t> prefabbedInputList;
    std::vector<int> playerInputFrontIds;
    std::multiset<int> playerInputFrontIdsSorted;
    std::vector<uint64_t> playerInputFronts;

    /*
    [WARNING/BACKEND] At any point of time it's maintained that "lcacIfdId + 1 >= ifdBuffer.StFrameId", i.e. if "StFrameId eviction upon DryPut() of ifdBuffer" occurs, then "lcacIfdId" should also be incremented (along with "currDynamicsRdfId").

    A known impact of this design is that we MUST de-couple the use of "DownsyncSnapshot.ref_rdf" from "DownsyncSnapshot.ifd_batch" for frontend (e.g. upon player re-join or regular refRdf broadcast) because "ifdBuffer.GetByFrameId(lcacIfdId)" might be null.

    Moreover, it's INTENTIONALLY DESIGNED NOT to maintain "lcacIfdId >= ifdBuffer.StFrameId" because in the extreme case of "StFrameId eviction upon DryPut()" we COULDN'T PREDICT when "postEvictionStFrameId" becomes all-confirmed. See codes of "BackendBattle::OnUpsyncSnapshotReceived(...)" for details.
    */
    /*
       [WARNING/FRONTEND] At any point of time it's maintained that "lcacIfdId + 1 >= ifdBuffer.StFrameId", i.e. if "StFrameId eviction upon DryPut() of ifdBuffer" occurs, then "lcacIfdId" should also be incremented, but NOT along with anything else -- it's much simpler than the backend counterpart because we don't produce "DownsyncSnapshot" and the handling of "DownsyncSnapshot.ref_rdf & DownsyncSnapshot.ifd_batch" are now de-coupled on frontend.
    */
    int lcacIfdId = -1; // short for "last consecutively all confirmed IfdId"

    BPLayerInterfaceImpl bpLayerInterface;
    ObjectVsBroadPhaseLayerFilterImpl ovbLayerFilter;
    ObjectLayerPairFilterImpl ovoLayerFilter;
    MyBodyActivationListener bodyActivationListener;
    PhysicsSystem* phySys;
    Vec3 antiGravityNorm;
    float gravityMagnitude;
    BodyInterface* bi;
    BodyInterface* biNoLock;
    const NarrowPhaseQuery* narrowPhaseQueryNoLock;
    JobSystemThreadPool* jobSys;
    DefaultBroadPhaseLayerFilter defaultBplf; 
    DefaultObjectLayerFilter defaultOlf;

    /*
    [WARNING] Unlike "AbstractCacheableAnimNodeTemplate", the "activeXxx & cachedXxx" have little to none shared features compared to their GUI counterparts (e.g. handling of "cachedChColliders" is significantly different from that of "cachedTpColliders", and handling of "activeNonContactConstraints & cachedNonContactConstraints" is totally different from all the others), hence NOT suitable for abstracting a shared interface or wrapper class -- at least by the time of writing. 

    Moreover by using this cache approach to manage "JPH::Shape" memory instances (inside each "JPH::Body") I dropped the "shared shapes across bodies" feature of Jolt.
    */

    /////////////////////////////////////////////////////Bullet Collider Cache/////////////////////////////////////////////////////
    BL_COLLIDER_Q  activeBlColliders;
    std::unordered_map< BL_CACHE_KEY_T, BL_COLLIDER_Q, BulletCacheKeyHasher > cachedBlColliders;

    /////////////////////////////////////////////////////Character Collider Cache/////////////////////////////////////////////////////
    /*
    [WARNING] The use of "activeChColliders" in "BaseBattle::batchRemoveFromPhySysAndCache" is order-sensitive, i.e. the removal order of "activeChColliders" MUST BE "reverse-order w.r.t. BaseBattle::batchPutIntoPhySysFromCache" (including Player and Npc), any other removal order there results in failure of "FrontendTest/runTestCase11" when checking rollback-chasing alignment of characters. 

     While "reverse-order w.r.t. BaseBattle::batchPutIntoPhySysFromCache" being correct might be a coincidence of matching some order-sensitive mechanism in JoltPhysics/PhysicsSystem-Character setters, by the time of writing the cause of misalignment when using other removal orders is yet UNKNOWN. 
    */
    CH_COLLIDER_Q activeChColliders;

    std::unordered_map< CH_CACHE_KEY_T, CH_COLLIDER_Q, CharacterCacheKeyHasher > cachedChColliders;

    /////////////////////////////////////////////////////Trap Collider Cache/////////////////////////////////////////////////////
    TP_COLLIDER_Q  activeTpColliders;
    std::unordered_map< TP_CACHE_KEY_T, TP_COLLIDER_Q, TrapCacheKeyHasher > cachedTpColliders;

    /////////////////////////////////////////////////////Trigger Collider Cache/////////////////////////////////////////////////////
    TR_COLLIDER_Q  activeTrColliders;
    std::unordered_map< TR_CACHE_KEY_T, TR_COLLIDER_Q, TriggerCacheKeyHasher > cachedTrColliders; 

    /////////////////////////////////////////////////////Pickable Collider Cache/////////////////////////////////////////////////////
    PK_COLLIDER_Q  activePickableColliders;
    std::unordered_map< PK_CACHE_KEY_T, PK_COLLIDER_Q, PickableCacheKeyHasher > cachedPickableColliders; 

    /////////////////////////////////////////////////////HurtboxShieldbox Collider Cache/////////////////////////////////////////////////////
    HB_SB_COLLIDER_Q  activeHbSbColliders;
    std::unordered_map< HB_SB_CACHE_KEY_T, HB_SB_COLLIDER_Q, HbSbCacheKeyHasher > cachedHbSbColliders; 

    /////////////////////////////////////////////////////NonContactConstraint Cache/////////////////////////////////////////////////////
    NON_CONTACT_CONSTRAINT_Q activeNonContactConstraints;
    std::unordered_map< NON_CONTACT_CONSTRAINT_CACHE_KEY_T, NON_CONTACT_CONSTRAINT_Q, NonContactConstraintCacheKeyHasher > cachedNonContactConstraints;

public:
    inline virtual float calcTerrainPriority(const uint64_t udRhs, const uint64_t udtRhs, const CharacterDownsync* currCh, const InputInducedMotion* inputInducedMotion) const {
        const CharacterState chState = currCh->ch_state();
        if (InAirIdle1BySlipJump == chState) {
            // Prioritize potential landing providers
            if (UDT_OBSTACLE == udtRhs && !transientUdToStairsP.count(udRhs) && !transientUdToStairsN.count(udRhs) && !transientSlipJumpableUds.count(udRhs)) {
                return globalPrimitiveConsts->landing_candidate_terrain_priority();
            }
             
            return 0.0f;
        }

        if (transientUdToStairsP.count(udRhs)) {
            if (0 > currCh->vel_y()) {
                // When already on the slope edge and walking down onto the ground, we would like to prioritize the ground instead.
                return 0.1f*globalPrimitiveConsts->stairs_p_terrain_priority();
            } else {
                // When on the flat edge or walking up along the slope edge, we would like to prioritize the p-stairs.
                return globalPrimitiveConsts->stairs_p_terrain_priority();
            }
        } else if (transientUdToStairsN.count(udRhs)) {
            return globalPrimitiveConsts->stairs_n_terrain_priority();
        } else if (transientSlipJumpableUds.count(udRhs)) {
            return globalPrimitiveConsts->slipjumpable_terrain_priority();
        } else if (transientUdToSlope.count(udRhs)) {
            return globalPrimitiveConsts->regular_slope_terrain_priority();
        }

        return 0.0f;
    }

    inline virtual bool isSlipJumpablePlatform(const uint64_t ud) const {
        return 0 != transientSlipJumpableUds.count(ud);
    }

    inline virtual bool isChdVelClampable(const CharacterDownsync* chd) {
        if (atkedSet.count(chd->ch_state())) {
            return false;
        }

        if (noOpSet.count(chd->ch_state())) {
            return false;
        }

        if (!nonAttackingSet.count(chd->ch_state()) && !walkingAtkSet.count(chd->ch_state())) {
            return false;
        }

        if (!chIsNotDashing(*chd)) {
            return false;
        }

        return true;
    }

    inline virtual void clampChdVel(const CharacterDownsync* nextChd, Vec3& ioVel, const CharacterConfig* cc, const Vec3& groundVel) {
        if (!isChdVelClampable(nextChd)) {
            return;
        }

        if (InAirIdle1ByWallJump == nextChd->ch_state()) {
            const float maxVelX = +cc->wall_jump_free_speed();
            const float minVelX = -cc->wall_jump_free_speed();
            if (ioVel.GetX() >= maxVelX) {
                ioVel.SetX(maxVelX);
            } else if (ioVel.GetX() <= minVelX) {
                ioVel.SetX(minVelX);
            }
        } else {
            if (!inAirSet.count(nextChd->ch_state()) && 0 != nextChd->ground_ud() && !transientSpringUds.count(nextChd->ground_ud())) {
                const Vec3 origVelRelativeToGround = ioVel - groundVel;
                const float origVelRelativeToGroundLengthSq = origVelRelativeToGround.LengthSq();
                const float maxSpeedSq = cc->speed() * cc->speed();
                if (origVelRelativeToGroundLengthSq > maxSpeedSq) {
                    const float shrinkFactor = cc->speed() * InvSqrt32(origVelRelativeToGroundLengthSq);
                    ioVel = origVelRelativeToGround * shrinkFactor + groundVel;
                }
            } else {
                const float maxVelX = cc->speed() + groundVel.GetX();
                const float minVelX = -cc->speed() + groundVel.GetX();
                if (ioVel.GetX() > maxVelX) {
                    ioVel.SetX(maxVelX);
                } else if (ioVel.GetX() < minVelX) {
                    ioVel.SetX(minVelX);
                }
            }
        }
    }

    inline virtual void clampFlyingChdVel(const CharacterDownsync* nextChd, Vec3& ioVel, const CharacterConfig* cc) {
        if (!isChdVelClampable(nextChd)) {
            return;
        }

        if (cc->anti_gravity_when_idle() && InAirIdle1NoJump == nextChd->ch_state()) {      
            ioVel.SetX(0);
            const float maxVelY = 0 == cc->max_ascending_vel_y() ? cc->speed() : cc->max_ascending_vel_y();
            const float minVelY = 0 == cc->min_falling_vel_y() ? -cc->speed() : cc->min_falling_vel_y();
            if (ioVel.GetY() > maxVelY) {
                ioVel.SetY(maxVelY);
            } else if (ioVel.GetY() < minVelY) {
                ioVel.SetY(minVelY);
            }
        } else {
            const float candVel2 = ioVel.LengthSq(); 
            const float speed2 = cc->speed()*cc->speed();
            if (candVel2 > speed2) {
                const float invCandVel = InvSqrt32(candVel2);
                const float shrinkFactor = cc->speed()*invCandVel;
                ioVel *= shrinkFactor;
            }
        }
    }

    inline void checkWalkingOnSlope(const CharacterDownsync& chd, const float forceX, bool& outIsOnStairsP, bool& outIsOnRegularSlope, bool& outWalkingDownSlope, bool&     outWalkingUpSlope, Vec3& outSlopeOutwardNorm) {
        outIsOnStairsP = transientUdToStairsP.count(chd.ground_ud());
        outIsOnRegularSlope = transientUdToSlope.count(chd.ground_ud());
        if (outIsOnStairsP || outIsOnRegularSlope) {
            outSlopeOutwardNorm = (outIsOnStairsP ? transientUdToStairsP.at(chd.ground_ud()) : transientUdToSlope.at(chd.ground_ud()));
            outWalkingUpSlope = (0 < chd.ground_norm_y() && 0 != outSlopeOutwardNorm.GetX()) && (0 > forceX * outSlopeOutwardNorm.GetX());
            outWalkingDownSlope = (0 < forceX * outSlopeOutwardNorm.GetX());
        } else {
            outSlopeOutwardNorm.Set(0, 0, 0);
            outWalkingUpSlope = false;
            outWalkingDownSlope = false;
        }
    }

    /*
    [REMINDER] "checkWalkingOnSlope" only knows authored slopes and p/n-type stairs; a convex corner -- including the
    rounded end of a box barrier, whose "convexRadius" is clamped to its half thickness by "BoxShape", i.e. its top face
    ends one radius before the AABB side and the rest is a curved cap -- is invisible to it.
    A body that was already served as "ground_ud" qualified as ground in "CharacterContactPushbackCollector::AddHit"
    (its normal was within "cDefaultWallDotThreshold" of up), so re-checking the tilt would duplicate that work. What is
    left to decide is the player's intention to get back onto it: pressing into the surface, i.e. the same "force into
    the surface" convention that decides wall climbing. Reporting that through "walkingUpSlope"/"slopeOutwardNorm" lets the
    ground reattachment in "stepSingleChdState" re-serve the corner like a slope instead of dropping the ground for single
    rdfs, which used to flap the state between "Walking" and "InAirIdle1NoJump" and wobble the body sub-pixel while the
    player kept pressing the direction.
    The normal starts as "currChd.ground_norm" (so it is still available on a rdf where the raw manifold drops out) and
    is overwritten by the raw contact with that body this rdf ("prevGroundContactNorm") when one exists, because a tilted
    corner normal need not be the ground candidate that won ("collector.mGroundNormal"), and it is not a wall candidate
    either when it leans past "cDefaultWallDotThreshold".
    */
    inline void checkWalkingUpCorner(const CharacterDownsync& chd, const float forceX, const Vec3& prevGroundContactNorm, bool& outWalkingUpSlope, Vec3& outSlopeOutwardNorm) {
        if (0 == chd.ground_ud() || prevGroundContactNorm.IsNearZero()) {
            // Not standing on anything, or no usable normal for that body.
            return;
        }

        if (0 <= forceX * prevGroundContactNorm.GetX()) {
            // Not pressing into the surface, i.e. not trying to get back onto it. A flat floor or ceiling has no x
            // component in its normal, so it cannot pass this test anyway.
            return;
        }

        outWalkingUpSlope = true;
        outSlopeOutwardNorm = prevGroundContactNorm;
    }
    inline bool isLhsCharacterRoughlyOnRhsTop(const CharacterDownsync& lhsChd, const AABox& rhsAABB) const {
        return (lhsChd.y() + phySys->GetPhysicsSettings().mPenetrationSlop) >= rhsAABB.mMax.GetY();
    }

    inline void rectifyGroundNormal(const uint64_t ud, const bool isOnStairsP, const bool isOnRegularSlope, const bool roughlyOnGroundTop, const Vec3& slopeOutwardNorm, Vec3& groundNormal) {
        if (0 == ud) {
            return;
        }
        if (isOnStairsP || isOnRegularSlope) {
            // [REMINDER] This is an important fix for the seemingly trivial assertion "0 != stairsPToFlatTransitRdfId" in "runTestCase40".
            if (roughlyOnGroundTop) {
                groundNormal = cYAxis;
            } else {
                float bestDot = FLT_MIN;
                const float dot0 = groundNormal.Dot(slopeOutwardNorm);
                const float dot1 = groundNormal.Dot(cXAxis);
                const float dot2 = -dot1;
                const float dot3 = groundNormal.Dot(cYAxis);
                const float dot4 = -dot3;
                if (dot0 > bestDot) {
                    groundNormal = slopeOutwardNorm;
                    bestDot = dot0;
                }
                if (!isOnStairsP) {
                    // By design a p-stairs COULDN'T provide "x-axis only" pushback!
                    if (dot1 > bestDot) {
                        groundNormal = cXAxis;
                        bestDot = dot1;
                    }
                    if (dot2 > bestDot) {
                        groundNormal = -cXAxis;
                        bestDot = dot2;
                    }
                }
                if (dot3 > bestDot) {
                    groundNormal = cYAxis;
                    bestDot = dot3;
                }
                if (dot4 > bestDot) {
                    groundNormal = -cYAxis;
                    bestDot = dot4;
                }
            }
        } else {
            if (groundNormal != cXAxis && groundNormal.IsClose(cXAxis)) {
                groundNormal = cXAxis;
            } else if (groundNormal != -cXAxis && groundNormal.IsClose(-cXAxis)) {
                groundNormal = -cXAxis;
            } else if (groundNormal != cYAxis && groundNormal.IsClose(cYAxis)) {
                groundNormal = cYAxis;
            } else if (groundNormal != -cYAxis && groundNormal.IsClose(-cYAxis)) {
                groundNormal = -cYAxis;
            }
        }
    }

    inline void calcResidueWrtGroundNormal(const Vec3& groundNormal, Vec3& ioVec) {
        const float origLengthSq = ioVec.LengthSq();
        if (IsLengthSquaredNearZero(origLengthSq)) {
            return;
        }
        const float invOrigLength = InvSqrt32(origLengthSq);
        const float toReduceLength = ioVec.Dot(groundNormal);
        const Vec3 residue = (ioVec - toReduceLength * groundNormal);

        const float residueLengthSq = residue.LengthSq();
        const float invResidueLength = InvSqrt32(residueLengthSq);

        const Vec3 residueNorm = invResidueLength*residue;
        ioVec = origLengthSq*invOrigLength*residueNorm;
    }

    inline static int ConvertToIfdId(int rdfId, int delayRdfCnt) {
        if (rdfId < delayRdfCnt) {
            return 0;
        }
        return ((rdfId - delayRdfCnt) >> globalPrimitiveConsts->input_scale_frames());
    }

    inline static int ConvertToGeneratingIfdId(int renderFrameId, int localExtraInputDelayFrames = 0) {
        return ConvertToIfdId(renderFrameId, -localExtraInputDelayFrames);
    }

    inline static int ConvertToDelayedInputFrameId(int renderFrameId) {
        return ConvertToIfdId(renderFrameId, globalPrimitiveConsts->input_delay_frames());
    }

    inline static int ConvertToFirstUsedRenderFrameId(int inputFrameId) {
        return ((inputFrameId << globalPrimitiveConsts->input_scale_frames()) + globalPrimitiveConsts->input_delay_frames());
    }

    inline static int ConvertToLastUsedRenderFrameId(int inputFrameId) {
        return ((inputFrameId << globalPrimitiveConsts->input_scale_frames()) + globalPrimitiveConsts->input_delay_frames() + (1 << globalPrimitiveConsts->input_scale_frames()) - 1);
    }

    inline void ResetPeerInactiveState() {
        for (int i = 0; i < MAX_PEER_INACTIVE_REASON_SLOTS; ++i) {
            peerInactiveStates[i].store(0u, std::memory_order_relaxed);
        }
        inactiveJoinMask.store(0u);
    }

    inline uint64_t GetPeerInactiveMask() {
        return inactiveJoinMask;
    }

    inline static uint64_t EncodePeerInactiveState(bool inactiveBit, uint32_t reason) {
        return ((inactiveBit ? 1ull : 0ull) << 32) | (uint64_t)reason;
    }

    // Lock-free merged probe: low 32 bits = stored reason (0 means active), bit 32 = inactive bit.
    // The caller (C#) owns the meaning of every reason value. Invalid join index returns PEER_INACTIVE_STATE_INVALID.
    inline uint64_t GetPeerInactiveState(uint32_t joinIndex) {
        if (joinIndex < 1u || joinIndex > (uint32_t)MAX_PEER_INACTIVE_REASON_SLOTS) {
            return PEER_INACTIVE_STATE_INVALID;
        }
        return peerInactiveStates[joinIndex - 1u].load(std::memory_order_acquire);
    }

    // Generic set: atomically store "newReason" and set the inactive bit, returning the old packed state
    // (bit 32 = old inactive bit, low 32 = old reason). A zero newReason or invalid index returns
    // PEER_INACTIVE_STATE_INVALID. The caller owns the transition policy and logs from the old state.
    inline uint64_t TrySetPeerInactive(uint32_t joinIndex, uint32_t newReason) {
        if (0u == newReason || joinIndex < 1u || joinIndex > (uint32_t)MAX_PEER_INACTIVE_REASON_SLOTS) {
            return PEER_INACTIVE_STATE_INVALID;
        }
        uint64_t oldState = peerInactiveStates[joinIndex - 1u].exchange(EncodePeerInactiveState(true, newReason), std::memory_order_acq_rel);
        inactiveJoinMask.fetch_or(CalcJoinIndexMask(joinIndex));
        return oldState;
    }

    // Generic conditional clear: if the stored reason is non-zero and entirely allowed by
    // "expectedReasonMask", clear the reason and the inactive bit; otherwise leave both unchanged.
    // Returns the old packed state in either case, so the caller can distinguish "cleared" from "not allowed".
    inline uint64_t TryClearPeerInactive(uint32_t joinIndex, uint32_t expectedReasonMask) {
        if (joinIndex < 1u || joinIndex > (uint32_t)MAX_PEER_INACTIVE_REASON_SLOTS) {
            return PEER_INACTIVE_STATE_INVALID;
        }
        uint64_t oldState = peerInactiveStates[joinIndex - 1u].load(std::memory_order_acquire);
        uint32_t oldReason = (uint32_t)(oldState & 0xFFFFFFFFull);
        if (0u != oldReason && 0u == (oldReason & ~expectedReasonMask)) {
            peerInactiveStates[joinIndex - 1u].store(0u, std::memory_order_release);
            inactiveJoinMask.fetch_and(~CalcJoinIndexMask(joinIndex));
        }
        return oldState;
    }

    inline void ClearAllPeerInactive() {
        ResetPeerInactiveState();
    }

    inline bool SetFrameLogEnabled(bool val) {
        bool oldVal = frameLogEnabled;
        frameLogEnabled = val;
        return oldVal;
    }

    bool GetTrapConfigFromTiledBytes(uint32_t trapId, char* outBytes, long* inOutBytesCntLimit) const;
    int AddTrapToRdf(int inRdfId, uint32_t tpt, float posX, float posY, float posZ, float velX, float velY, float boxHalfSizeX, float boxHalfSizeY, int hpOverride, int bulletTeamIdOverride);
    bool SetTriggerSubCycleIndex(int inRdfId, uint32_t triggerId, int newSubCycleIndex);

    inline const CharacterSpawnerConfig* lowerBoundForSpawnerConfig(int rdfId, const google::protobuf::RepeatedPtrField< ::jtshared::CharacterSpawnerConfig >& characterSpawnerTimeSeq) {
        int sz = characterSpawnerTimeSeq.size();
        int l = 0, r = sz;
        while (l < r) {
            int m = ((l + r) >> 1);
            auto& cand = characterSpawnerTimeSeq[m];
            if (cand.cutoff_rdf_id() == rdfId) {
                return &cand;
            } else if (cand.cutoff_rdf_id() < rdfId) {
                l = m + 1;
            } else {
                r = m;
            }
        }
        if (l >= sz) l = sz - 1;
        return &(characterSpawnerTimeSeq[l]);
    }

    inline const PickableSpawnerConfig* lowerBoundForSpawnerConfig(int rdfId, const google::protobuf::RepeatedPtrField< ::jtshared::PickableSpawnerConfig >& pickableSpawnerTimeSeq) {
        int sz = pickableSpawnerTimeSeq.size();
        int l = 0, r = sz;
        while (l < r) {
            int m = ((l + r) >> 1);
            auto& cand = pickableSpawnerTimeSeq[m];
            if (cand.cutoff_rdf_id() == rdfId) {
                return &cand;
            } else if (cand.cutoff_rdf_id() < rdfId) {
                l = m + 1;
            } else {
                r = m;
            }
        }
        if (l >= sz) l = sz - 1;
        return &(pickableSpawnerTimeSeq[l]);
    }

    void updateChColliderBeforePhysicsUpdate_ThreadSafe(uint64_t ud, CH_COLLIDER_T* chCollider, const float dt, const CharacterDownsync& currChd, const CharacterConfig* cc, const InputInducedMotion* inInputInducedMotion, const bool inGravityDirty, const bool inFrictionDirty);

    virtual RenderFrame* CalcSingleStep(const int currRdfId, int delayedIfdId, InputFrameDownsync* delayedIfd);
    
    virtual void Clear();

    virtual bool ResetStartRdf(char* inBytes, int inBytesCnt);
    virtual bool ResetStartRdf(WsReq* initializerMapData);

    virtual bool initTriggerMainAndSubCycles(RenderFrame* startRdf);

    inline static void AssertNearlySame(const RenderFrame* lhs, const RenderFrame* rhs) {
        JPH_ASSERT(lhs->players_size() == rhs->players_size());
        for (int i = 0; i < lhs->players_size(); i++) {
            auto lhsCh = lhs->players(i);
            auto rhsCh = rhs->players(i);
            BaseBattle::AssertNearlySame(lhsCh, rhsCh);
        }
        JPH_ASSERT(lhs->npc_count() == rhs->npc_count());
        JPH_ASSERT(lhs->npc_id_counter() == rhs->npc_id_counter());
        JPH_ASSERT(lhs->bullet_id_counter() == rhs->bullet_id_counter());
        JPH_ASSERT(lhs->bullet_count() == rhs->bullet_count());
        JPH_ASSERT(lhs->pickable_id_counter() == rhs->pickable_id_counter());
        JPH_ASSERT(lhs->pickable_count() == rhs->pickable_count());
        JPH_ASSERT(lhs->trap_id_counter() == rhs->trap_id_counter());
        JPH_ASSERT(lhs->trigger_count() == rhs->trigger_count());
        
        for (int i = 0; i < lhs->npc_count(); i++) {
            auto lhsCh = lhs->npcs(i);
            if (globalPrimitiveConsts->terminating_character_id() == lhsCh.id()) break;
            auto rhsCh = rhs->npcs(i);
            BaseBattle::AssertNearlySame(lhsCh, rhsCh);
        }

        JPH_ASSERT(lhs->dynamic_trap_count() == rhs->dynamic_trap_count());
        for (int i = 0; i < lhs->dynamic_trap_count(); i++) {
            auto lhsTp = lhs->dynamic_traps(i);
            if (globalPrimitiveConsts->terminating_trap_id() == lhsTp.id()) break;
            auto rhsTp = rhs->dynamic_traps(i);
            BaseBattle::AssertNearlySame(lhsTp, rhsTp);
        }

    }

    inline static void AssertNearlySame(const PlayerCharacterDownsync& lhs, const PlayerCharacterDownsync& rhs) {
        JPH_ASSERT(lhs.beats_cnt() == rhs.beats_cnt());
        JPH_ASSERT(lhs.beaten_cnt() == rhs.beaten_cnt());

        auto lhsChd = lhs.chd();
        auto rhsChd = rhs.chd();
        AssertNearlySame(lhsChd, rhsChd);
    }

    inline static void AssertNearlySame(const NpcCharacterDownsync& lhs, const NpcCharacterDownsync& rhs) {
        // [WARNING] "id"s can be different due to local thread scheduling differences, so not included in comparison.
        JPH_ASSERT(lhs.activated_rdf_id() == rhs.activated_rdf_id());
        JPH_ASSERT(lhs.cached_cue_cmd() == rhs.cached_cue_cmd());
        JPH_ASSERT(lhs.last_fled_rdf_id() == rhs.last_fled_rdf_id());
        JPH_ASSERT(lhs.last_lock_changed_rdf_id() == rhs.last_lock_changed_rdf_id());
        JPH_ASSERT(lhs.goal_as_npc() == rhs.goal_as_npc());

        JPH_ASSERT(lhs.publishing_mask_upon_exhausted() == rhs.publishing_mask_upon_exhausted());
        JPH_ASSERT(lhs.publishing_to_trigger_id_upon_exhausted() == rhs.publishing_to_trigger_id_upon_exhausted());

        JPH_ASSERT(lhs.subscribes_to_trigger_id() == rhs.subscribes_to_trigger_id()); 

        JPH_ASSERT(lhs.captured_by_patrol_cue() == rhs.captured_by_patrol_cue());
        JPH_ASSERT(lhs.frames_in_patrol_cue() == rhs.frames_in_patrol_cue());

        auto lhsChd = lhs.chd();
        auto rhsChd = rhs.chd();
        AssertNearlySame(lhsChd, rhsChd);
    }

    inline static void AssertNearlySame(const CharacterDownsync& lhs, const CharacterDownsync& rhs) {
        JPH_ASSERT(lhs.ch_state() == rhs.ch_state());
        JPH_ASSERT(lhs.frames_in_ch_state() == rhs.frames_in_ch_state());
        JPH_ASSERT(lhs.ground_ud() == rhs.ground_ud());
        JPH_ASSERT(lhs.wall_ud() == rhs.wall_ud());
        JPH_ASSERT(lhs.btn_a_holding_rdf_cnt() == rhs.btn_a_holding_rdf_cnt());
        JPH_ASSERT(lhs.btn_b_holding_rdf_cnt() == rhs.btn_b_holding_rdf_cnt());
        JPH_ASSERT(lhs.btn_c_holding_rdf_cnt() == rhs.btn_c_holding_rdf_cnt());
        JPH_ASSERT(lhs.btn_d_holding_rdf_cnt() == rhs.btn_d_holding_rdf_cnt());
        JPH_ASSERT(lhs.btn_e_holding_rdf_cnt() == rhs.btn_e_holding_rdf_cnt());
        JPH_ASSERT(lhs.btn_f_holding_rdf_cnt() == rhs.btn_f_holding_rdf_cnt());
        JPH_ASSERT(lhs.frames_invincible() == rhs.frames_invincible());
        JPH_ASSERT(lhs.frames_to_omit_soft_pushback() == rhs.frames_to_omit_soft_pushback());
        JPH_ASSERT(lhs.frames_to_recover() == rhs.frames_to_recover());
        JPH_ASSERT(lhs.hit_self_stun_frames() == rhs.hit_self_stun_frames());
        JPH_ASSERT(lhs.locking_on_ud() == rhs.locking_on_ud());
        JPH_ASSERT(lhs.mp_regen_rdf_countdown() == rhs.mp_regen_rdf_countdown());
        JPH_ASSERT(lhs.flying_rdf_countdown() == rhs.flying_rdf_countdown());

        JPH_ASSERT(lhs.lower_part_rdf_cnt() == rhs.lower_part_rdf_cnt());
        JPH_ASSERT(lhs.walkstopping_rdf_countdown() == rhs.walkstopping_rdf_countdown());
        JPH_ASSERT(lhs.fallstopping_rdf_countdown() == rhs.fallstopping_rdf_countdown());
        JPH_ASSERT(lhs.remaining_air_dash_quota() == rhs.remaining_air_dash_quota());
        JPH_ASSERT(lhs.remaining_air_jump_quota() == rhs.remaining_air_jump_quota());
        JPH_ASSERT(lhs.remaining_def1_quota() == rhs.remaining_def1_quota());
        JPH_ASSERT(isNearlySame(lhs.vel_x(), lhs.vel_y(), lhs.vel_z(), rhs.vel_x(), rhs.vel_y(), rhs.vel_z()));
        JPH_ASSERT(isNearlySame(lhs.ground_vel_x(), lhs.ground_vel_y(), lhs.ground_vel_z(), rhs.ground_vel_x(), rhs.ground_vel_y(), rhs.ground_vel_z()));
        JPH_ASSERT(isNearlySame(lhs.x(), lhs.y(), lhs.z(), rhs.x(), rhs.y(), rhs.z()));
        JPH::Quat lhsQ(lhs.q_x(), lhs.q_y(), lhs.q_z(), lhs.q_w()), rhsQ(rhs.q_x(), rhs.q_y(), rhs.q_z(), rhs.q_w());
        JPH_ASSERT(lhsQ.IsClose(rhsQ));
        JPH_ASSERT(lhs.bir_count() == rhs.bir_count());
        JPH_ASSERT(lhs.buff_count() == rhs.buff_count());
        JPH_ASSERT(lhs.debuff_count() == rhs.debuff_count());
        JPH_ASSERT(lhs.ivs_count() == rhs.ivs_count());
        JPH_ASSERT(lhs.kk_count() == rhs.kk_count());
        const int knobCntToCompare = (lhs.kk_count() < static_cast<uint32_t>(lhs.kinematic_knobs_size()) ? static_cast<int>(lhs.kk_count()) : lhs.kinematic_knobs_size());
        for (int i = 0; i < knobCntToCompare && i < rhs.kinematic_knobs_size(); i++) {
            JPH_ASSERT(lhs.kinematic_knobs(i) == rhs.kinematic_knobs(i));
        }
    }

    inline static void AssertNearlySame(const Bullet& lhs, const Bullet& rhs) {
        // [WARNING] "id"s can be different due to local thread scheduling differences, so not included in comparison; same for other "ud"s.
        JPH_ASSERT(lhs.bl_state() == rhs.bl_state());
        JPH_ASSERT(lhs.frames_in_bl_state() == rhs.frames_in_bl_state());
        JPH_ASSERT(lhs.originated_render_frame_id() == rhs.originated_render_frame_id());
        JPH_ASSERT(isNearlySame(lhs.x(), lhs.y(), lhs.z(), rhs.x(), rhs.y(), rhs.z()));
        JPH_ASSERT(isNearlySame(lhs.originated_x(), lhs.originated_y(), lhs.originated_z(), rhs.originated_x(), rhs.originated_y(), rhs.originated_z()));
        JPH_ASSERT(isNearlySame(lhs.ground_vel_x(), lhs.ground_vel_y(), lhs.ground_vel_z(), rhs.ground_vel_x(), rhs.ground_vel_y(), rhs.ground_vel_z()));
        JPH_ASSERT(isNearlySame(lhs.vel_x(), lhs.vel_y(), lhs.vel_z(), rhs.vel_x(), rhs.vel_y(), rhs.vel_z()));
        JPH::Quat lhsQ(lhs.q_x(), lhs.q_y(), lhs.q_z(), lhs.q_w()), rhsQ(rhs.q_x(), rhs.q_y(), rhs.q_z(), rhs.q_w());
        JPH_ASSERT(lhsQ.IsClose(rhsQ));
        JPH_ASSERT(lhs.repeat_quota_left() == rhs.repeat_quota_left());
        JPH_ASSERT(lhs.damage_dealed() == rhs.damage_dealed());
        JPH_ASSERT(lhs.ground_ud() == rhs.ground_ud());

        JPH_ASSERT(lhs.hit_on_ifc() == rhs.hit_on_ifc());
        JPH_ASSERT(lhs.active_skill_hit() == rhs.active_skill_hit());
        JPH_ASSERT(lhs.skill_id() == rhs.skill_id());
        JPH_ASSERT(lhs.team_id() == rhs.team_id());
    }

    inline static void AssertNearlySame(const Trap& lhs, const Trap& rhs) {
        JPH_ASSERT(lhs.trap_state() == rhs.trap_state());
        JPH_ASSERT(lhs.frames_in_trap_state() == rhs.frames_in_trap_state());
        JPH_ASSERT(isNearlySame(lhs.x(), lhs.y(), lhs.z(), rhs.x(), rhs.y(), rhs.z()));
        JPH_ASSERT(isNearlySame(lhs.vel_x(), lhs.vel_y(), lhs.vel_z(), rhs.vel_x(), rhs.vel_y(), rhs.vel_z()));
        JPH::Quat lhsQ(lhs.q_x(), lhs.q_y(), lhs.q_z(), lhs.q_w()), rhsQ(rhs.q_x(), rhs.q_y(), rhs.q_z(), rhs.q_w());
        JPH_ASSERT(lhsQ.IsClose(rhsQ));
        JPH_ASSERT(lhs.id() == rhs.id());
    }
    
protected:
    CH_CACHE_KEY_T chCacheKeyHolder = CH_CACHE_KEY_T(globalPrimitiveConsts->ch_species().none());
    BL_CACHE_KEY_T blCacheKeyHolder = BL_CACHE_KEY_T(BulletType::Undetermined, EMotionType::Dynamic, false, MyObjectLayers::MOVING);
    TP_CACHE_KEY_T tpCacheKeyHolder = TP_CACHE_KEY_T(globalPrimitiveConsts->tpts().none(), EMotionType::Dynamic, false, MyObjectLayers::MOVING);
    TR_CACHE_KEY_T trCacheKeyHolder = TR_CACHE_KEY_T(globalPrimitiveConsts->trts().none(), EMotionType::Static, true, MyObjectLayers::NON_MOVING);
    PK_CACHE_KEY_T pkCacheKeyHolder = PK_CACHE_KEY_T(globalPrimitiveConsts->pkts().none(), EMotionType::Dynamic, false, MyObjectLayers::MOVING);
    HB_SB_CACHE_KEY_T hbSbCacheKeyHolder = { 0, 0 };

    float fallenDeathHeight = 0;

    BodyIDVector staticColliderBodyIDs;
    std::unordered_map<uint64_t, const BodyID*> staticColliderUdToBodyID;

    BodyIDVector bodyIDsToClear;
    BodyIDVector bodyIDsToAdd;
    BodyIDVector bodyIDsToActivate;

    // Backend & Frontend shared functions
    inline void elapse1RdfForRdf(const int currRdfId, RenderFrame* nextRdf);
    inline void elapse1RdfForBl(const int currRdfId, Bullet* bl, const Skill* skill, const BulletConfig* bc);
    inline void elapse1RdfForPlayerChd(const int currRdfId, PlayerCharacterDownsync* playerChd, const CharacterConfig* cc);
    inline void elapse1RdfForNpcChd(const int currRdfId, NpcCharacterDownsync* npcChd, const CharacterConfig* cc);
    inline void elapse1RdfForChd(const int currRdfId, const uint64_t ud, CharacterDownsync* cd, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride);
    inline void elapse1RdfForTrap(const int currRdfId, Trap* tp);
    inline void elapse1RdfForTrigger(Trigger* tr);
    inline void elapse1RdfForPickable(Pickable* pk);
    inline void elapse1RdfForIvSlot(InventorySlot* ivs, const InventorySlotConfig* ivsConfig);

    int moveForwardLastConsecutivelyAllConfirmedIfdId(int proposedIfdEdFrameId, uint64_t skippableJoinMask = 0);

    CH_COLLIDER_T* getOrCreateCachedCharacterCollider_NotThreadSafe(const uint64_t ud, const CharacterConfig* inCc, const float newRadius, const float newHalfHeight, const Vec3Arg& newPos, const QuatArg& newRot);
    CH_COLLIDER_T* getOrCreateCachedPlayerCollider_NotThreadSafe(const uint64_t ud, const PlayerCharacterDownsync& currPlayer, const CharacterConfig* cc, PlayerCharacterDownsync* nextPlayer = nullptr);
    CH_COLLIDER_T* getOrCreateCachedNpcCollider_NotThreadSafe(const uint64_t ud, const NpcCharacterDownsync& currNpc, const CharacterConfig* cc, NpcCharacterDownsync* nextNpc = nullptr);

    BL_COLLIDER_T* getOrCreateCachedBulletCollider_NotThreadSafe(const uint64_t ud, const BulletType blType, const BulletConfig* blConfig, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const Vec3Arg& newPos, const QuatArg& newRot);
    TP_COLLIDER_T* getOrCreateCachedTrapCollider_NotThreadSafe(const uint64_t ud, const TrapConfig* tpConfig, const TrapConfigFromTiled* tpConfigFromTile, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const bool forConstraintHelperBody, const Vec3Arg& newPos, const QuatArg& newRot);
    TR_COLLIDER_T* getOrCreateCachedTriggerCollider_NotThreadSafe(const uint64_t ud, const uint32_t trt, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const Vec3Arg& newPos, const QuatArg& newRot);
    PK_COLLIDER_T* getOrCreateCachedPickableCollider_NotThreadSafe(const uint64_t ud, const uint32_t pType, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const Vec3Arg& newPos, const QuatArg& newRot);

    NON_CONTACT_CONSTRAINT_T* getOrCreateCachedNonContactConstraint_NotThreadSafe(const EConstraintType nonContactConstraintType, const EConstraintSubType nonContactConstraintSubType, Body* body1, Body* body2, JPH::ConstraintSettings* inConstraintSettings);

    HB_SB_COLLIDER_T* getOrCreateCachedHurtboxCollider_NotThreadSafe(const uint64_t ud, const uint32_t speciesId, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const Vec3Arg& newPos, const QuatArg& newRot) {
        // TODO
        return nullptr;
    }

    HB_SB_COLLIDER_T* getOrCreateCachedShieldboxCollider_NotThreadSafe(const uint64_t ud, const uint32_t speciesId, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const Vec3Arg& newPos, const QuatArg& newRot) {
        // TODO
        return nullptr;
    }

    std::unordered_map<uint32_t, const TrapConfigFromTiled*> trapConfigFromTileDict;
    std::unordered_map<uint32_t, TriggerConfigFromTiled*> triggerConfigFromTileDict;

    InputInducedMotionStockCache inputInducedMotionStockCache;
    CollisionUdHolderStockCache_ThreadSafe collisionUdHolderStockCache;
    
    const BattleSpecificConfig* battleSpecificConfig = nullptr;
    const google::protobuf::Map<uint64_t, CharacterBattleSpecificConfig>* characterOverrides = nullptr;

    // Keyed by (sectionIndex << 32) | trapId for trap-spawned TerrainMelee bullets.
    ReusableHashSet<uint64_t> transientTrapTerrainSpikeBulletKeys;
    ReusableHashSet<uint64_t> transientSpringUds;
    ReusableHashSet<uint64_t> transientSlipJumpableUds;
    // Static map barriers marked as cover obstacles: they block characters, bullets and pickables,
    // but dynamic traps (including the traps spawned behind the cover) ignore them.
    ReusableHashSet<uint64_t> transientTrapPassableObstacleUds;

    // The tricky terrain "StairsP/N" increases player control complexity, use with caution, recommended to use only in non-battle.
    ReusableHashMap<uint64_t, Vec3> transientUdToSlope;
    ReusableHashMap<uint64_t, Vec3> transientUdToStairsP;
    ReusableHashMap<uint64_t, Vec3> transientUdToStairsN;
    ReusableHashSet<uint64_t> transientWallGrabProhibitingUds;
    ReusableHashMap<uint64_t, CH_COLLIDER_T*> transientUdToChCollider;
    ReusableHashMap<uint64_t, const BodyID*> transientUdToBodyID;
    ReusableHashMap<uint64_t, TP_COLLIDER_T*> transientUdToTpCollider;
    ReusableHashMap<uint64_t, const BodyID*> transientUdToConstraintHelperBodyID;
    ReusableHashMap<uint64_t, Body*> transientUdToConstraintHelperBody;

    ReusableHashMap<uint64_t, CollisionUdHolder_ThreadSafe*> transientUdToCollisionUdHolder;
    ReusableHashMap<uint64_t, InputInducedMotion*> transientUdToInputInducedMotion;

    ReusableHashMap<uint64_t, const PlayerCharacterDownsync*> transientUdToCurrPlayer;
    ReusableHashMap<uint64_t, PlayerCharacterDownsync*> transientUdToNextPlayer;

    ReusableHashMap<uint64_t, const NpcCharacterDownsync*> transientUdToCurrNpc; // Mainly for "Bullet.offender_ud" referencing characters, and avoiding the unnecessary [joinIndex change in `leftShiftDeadNpcs` of DLLMU-v2.3.4](https://github.com/genxium/DelayNoMoreUnity/blob/v2.3.4/shared/Battle_builders.cs#L580)
    ReusableHashMap<uint64_t, NpcCharacterDownsync*> transientUdToNextNpc;
    // Per-NPC vision-bullet candidates for the current RDF: prepopulated single-threaded in
    // "batchPutIntoPhySysFromCache", written only by the owning NPC's job, cleared in
    // "batchRemoveFromPhySysAndCache". The map is mutable so a const filter pointer can
    // hand each job access to its own slot.
    mutable ReusableHashMap<uint64_t, NpcVisionBulletResult> transientUdToNpcVisionBulletResult;

    ReusableHashMap<uint64_t, const Bullet*> transientUdToCurrBl;
    ReusableHashMap<uint64_t, Bullet*> transientUdToNextBl;

    ReusableHashMap<uint64_t, const Trap*> transientUdToCurrTrap;
    ReusableHashMap<uint64_t, Trap*> transientUdToNextTrap;

    ReusableHashMap<uint64_t, const Trigger*> transientUdToCurrTrigger;
    ReusableHashMap<uint64_t, Trigger*> transientUdToNextTrigger;

    ReusableHashMap<uint64_t, const Pickable*> transientUdToCurrPickable;
    ReusableHashMap<uint64_t, Pickable*> transientUdToNextPickable;

    // [REMINDER] One set of player uds per PICKABLE SLOT, written only by that slot's "pk-post-physics-update" job (jobs are disjoint
    // by index), so no locking is needed. It exists because a holder carries one record per contact MANIFOLD: a compound player
    // would otherwise decrement "remaining_recur_quota" once per part. Cleared at the start of "batchPutIntoPhySysFromCache"
    // and again at the end of "batchRemoveFromPhySysAndCache"; "clear()" keeps each set's table (capacity < 128 never
    // deallocates), so steady state is alloc-free.
    std::vector<absl::flat_hash_set<uint64_t>> transientSeenPlayerUdsPerPkSlot;

    // Rebuilt from "StepResult.fulfilled_triggers" in "CalcSingleStep" for the trigger-subscription check;
    // reserved once in "ResetStartRdf" and cleared per rdf so steady state does not allocate.
    absl::flat_hash_set<uint32_t> transientFulfilledTriggerIds;

    ReusableHashMap<uint64_t, BattleAtomicInt> transientOffenderUdToSuperAtkGaugeInc;
    ReusableHashMap<uint64_t, BattleAtomicInt> transientOffenderUdToBeatsCntInc;

    std::unordered_map<uint64_t, RefConst<Shape>> transientUdToTerrainSpikeShape; // [REMINDER] The "JPH::Shape" instances held by "transientUdToTerrainSpikeShape" DON'T share heap-memory with those "JPH::Body.mShape" held by "cachedXxColliders". See comments around "cachedBlColliders" for more information.
    // Each damage_providing_section keeps its own TerrainMelee shape, with the same ownership as transientUdToTerrainSpikeShape.
    std::unordered_map<uint64_t, std::vector<RefConst<Shape>>> transientUdToTrapTerrainSpikeShapes;
    std::unordered_map<uint64_t, RefConst<Shape>> transientUdToColliderShapeOverrides; // See "transientUdToTerrainSpikeShape" for heap-memory management concerns.

    virtual const Shape* calcBodyShapeFromSerializedInput(const SerializableConvexPolygon* convexPolygon, Vec3& outAnchor, Quat& outRot, Vec3& outSlopeEdgeNorm, Shape::ShapeResult& outShapeResult) {
        int pointsCnt = convexPolygon->points_size();
        float recalcAnchorX = 0.0f, recalcAnchorY = 0.0f; 
        float xExtent = 0.f, yExtent = 0.f;
        for (int i = 0; i < pointsCnt; i++) {
            auto& pi = convexPolygon->points(i);
            for (int j = i + 1; j < pointsCnt; j++) {
                auto& pj = convexPolygon->points(j);
                float dxAbs = std::abs(pj.x() - pi.x());
                float dyAbs = std::abs(pj.y() - pi.y());
                if (dxAbs > xExtent) xExtent = dxAbs;
                if (dyAbs > yExtent) yExtent = dyAbs;
            }
            recalcAnchorX += pi.x();
            recalcAnchorY += pi.y();
        }

        recalcAnchorX /= pointsCnt;
        recalcAnchorY /= pointsCnt;

        outAnchor.Set(recalcAnchorX, recalcAnchorY, 0);
        outRot.Set(0, 0, 0, 1);

        if (convexPolygon->is_box()) {
            if (0 != convexPolygon->box_q_x()   
            || 0 != convexPolygon->box_q_y()
            || 0 != convexPolygon->box_q_z()
            || 0 != convexPolygon->box_q_w()
            ) {
                outRot.Set(convexPolygon->box_q_x(), convexPolygon->box_q_y(), convexPolygon->box_q_z(), convexPolygon->box_q_w());
            }

            float xHalfExtent = 0.5f * xExtent, yHalfExtent = 0.5f * yExtent;
            float convexRadius = (xHalfExtent + yHalfExtent) * 0.5;
            if (globalPrimitiveConsts->default_barrier_half_thickness() < convexRadius) {
                convexRadius = globalPrimitiveConsts->default_barrier_half_thickness(); // Required by the underlying body creation 
            }
            Vec3 halfExtent(xHalfExtent, yHalfExtent, globalPrimitiveConsts->default_barrier_half_thickness());
            BoxShapeSettings boxShapeSettings(halfExtent, convexRadius);
            return new BoxShape(boxShapeSettings, outShapeResult);
        } else {
            float slopeEdgeBestDot = FLT_MIN;
            std::vector<PbVec2> effConvexPolygonPoints;
            effConvexPolygonPoints.reserve(pointsCnt);
            for (auto& srcPoint : convexPolygon->points()) {
                effConvexPolygonPoints.push_back(srcPoint);
            }

            std::sort(effConvexPolygonPoints.begin(), effConvexPolygonPoints.end(), [recalcAnchorX, recalcAnchorY](const PbVec2& a, const PbVec2& b) {
                const double dxA = (a.x() - recalcAnchorX);
                const double dyA = (a.y() - recalcAnchorY);
                const double dxB = (b.x() - recalcAnchorX);
                const double dyB = (b.y() - recalcAnchorY);
                double crossProduct = dxA * dyB - dyA * dxB;

                if (crossProduct != 0) {
                    return (crossProduct < 0);
                } else {
                    double distA2 = dxA * dxA + dyA * dyA;
                    double distB2 = dxB * dxB + dyB * dyB;
                    return (distA2 < distB2);
                }
            });

            std::vector<JPH::Vec3> parsedPoints;
            parsedPoints.reserve(2 * pointsCnt);
            for (int pi = 0; pi < pointsCnt; pi++) {
                auto fromI = pi;
                auto toI = fromI + 1;
                if (toI >= pointsCnt) {
                    toI = 0;
                }

                auto& p1 = effConvexPolygonPoints[fromI];
                auto& p2 = effConvexPolygonPoints[toI];

                auto x1 = p1.x() - recalcAnchorX;
                auto y1 = p1.y() - recalcAnchorY;
                auto x2 = p2.x() - recalcAnchorX;
                auto y2 = p2.y() - recalcAnchorY;

                Vec3 candidateSlopeEdge(x2-x1, y2-y1, 0);
                Vec3 candidateSlopeEdgeNorm = candidateSlopeEdge.Normalized();
        
                float dot1 = candidateSlopeEdgeNorm.Dot(yTurned45DegsAroundZAxis);
                float dot2 = candidateSlopeEdgeNorm.Dot(yTurnedNegative45DegsAroundZAxis);
                float dot3 = candidateSlopeEdgeNorm.Dot(yTurned135DegsAroundZAxis);
                float dot4 = candidateSlopeEdgeNorm.Dot(yTurnedNegative135DegsAroundZAxis);

                float candidateDot = max(max(dot1, dot2), max(dot3, dot4));
                if (candidateDot > slopeEdgeBestDot) {
                    outSlopeEdgeNorm = candidateSlopeEdgeNorm;
                    slopeEdgeBestDot = candidateDot;
                }

                parsedPoints.push_back(Vec3(x1, y1, +globalPrimitiveConsts->default_barrier_half_thickness()));
                parsedPoints.push_back(Vec3(x1, y1, -globalPrimitiveConsts->default_barrier_half_thickness()));
            }

            ConvexHullShapeSettings bodyShapeSettings(parsedPoints.data(), parsedPoints.size());
            const ConvexHullShape* bodyShape = new ConvexHullShape(bodyShapeSettings, outShapeResult);
            return bodyShape;
        }
    }

    virtual const CharacterDownsync* immutableCurrChdPtrFromUd(uint64_t ud) const {
        uint64_t udt = getUDT(ud);
        return immutableCurrChdPtrFromUd(udt, ud);
    }

    virtual const CharacterDownsync& immutableCurrChdFromUd(uint64_t ud) const {
        uint64_t udt = getUDT(ud);
        return immutableCurrChdFromUd(udt, ud);
    }

    virtual CharacterDownsync* mutableNextChdFromUd(uint64_t ud) const {
        uint64_t udt = getUDT(ud);
        return mutableNextChdFromUd(udt, ud);
    }

    virtual NpcVisionBulletResult* mutableNpcVisionBulletResult(uint64_t npcUd) const override {
        auto it = transientUdToNpcVisionBulletResult.find(npcUd);
        return it == transientUdToNpcVisionBulletResult.end() ? nullptr : &it->second;
    }

    virtual inline const CharacterDownsync& immutableCurrChdFromUd(uint64_t udt, uint64_t ud) const {
        return (UDT_PLAYER == udt ? transientUdToCurrPlayer.at(ud)->chd() : transientUdToCurrNpc.at(ud)->chd());
    }

    virtual inline const CharacterDownsync* immutableCurrChdPtrFromUd(uint64_t udt, uint64_t ud) const {
        if (UDT_PLAYER == udt) {
            auto it = transientUdToCurrPlayer.find(ud);
            if (it == transientUdToCurrPlayer.end()) {
                return nullptr;
            }
            return &(it->second->chd());
        }

        auto it = transientUdToCurrNpc.find(ud);
        if (it == transientUdToCurrNpc.end()) {
            return nullptr;
        }

        return &(it->second->chd());
    }

    inline CharacterDownsync* mutableNextChdFromUd(uint64_t udt, uint64_t ud) const {
        if (UDT_PLAYER == udt) {
            if (!transientUdToNextPlayer.count(ud)) return nullptr;
            return transientUdToNextPlayer.at(ud)->mutable_chd();
        } else if (UDT_NPC == udt) {
            if (!transientUdToNextNpc.count(ud)) return nullptr;
            return transientUdToNextNpc.at(ud)->mutable_chd();
        } else {
            return nullptr;
        }
    }

    inline void calcChCacheKey(const CharacterConfig* cc, CH_CACHE_KEY_T& ioCacheKey) {
        ioCacheKey.speciesId = cc->species_id();
    }

    inline void calcBlCacheKey(const BulletType immediateBType, const EMotionType immediateMotionType, const bool immediateIsSensor, const ObjectLayer immediateObjLayer, BL_CACHE_KEY_T& ioCacheKey) {
        ioCacheKey.bType = immediateBType;
        ioCacheKey.motionType = immediateMotionType;
        ioCacheKey.isSensor = immediateIsSensor;
        ioCacheKey.objLayer = immediateObjLayer;
    }

    inline void calcTpCacheKey(const uint32_t immediateTpt, const EMotionType immediateMotionType, const bool immediateIsSensor, const ObjectLayer immediateObjLayer, TP_CACHE_KEY_T& ioCacheKey, const bool immediateHasExtraCollidingSections = false, const uint64_t immediateCompoundGeometrySignature = 0) {
        ioCacheKey.tpt = immediateTpt;
        ioCacheKey.motionType = immediateMotionType;
        ioCacheKey.isSensor = immediateIsSensor;
        ioCacheKey.objLayer = immediateObjLayer;
        ioCacheKey.hasExtraCollidingSections = immediateHasExtraCollidingSections;
        ioCacheKey.compoundGeometrySignature = immediateCompoundGeometrySignature;
    }

    inline void calcTrCacheKey(const uint32_t immediateTrt, const EMotionType immediateMotionType, const bool immediateIsSensor, const ObjectLayer immediateObjLayer, TR_CACHE_KEY_T& ioCacheKey) {
        ioCacheKey.trt = immediateTrt;
        ioCacheKey.motionType = immediateMotionType;
        ioCacheKey.isSensor = immediateIsSensor;
        ioCacheKey.objLayer = immediateObjLayer;
    }

    inline void calcPkCacheKey(const uint32_t pType, const EMotionType immediateMotionType, const bool immediateIsSensor, const ObjectLayer immediateObjLayer, PK_CACHE_KEY_T& ioCacheKey) {
        ioCacheKey.pType = pType;
        ioCacheKey.motionType = immediateMotionType;
        ioCacheKey.isSensor = immediateIsSensor;
        ioCacheKey.objLayer = immediateObjLayer;
    }

    inline void calcHbSbCacheKey(const uint64_t udt, const uint32_t speciesId, HB_SB_CACHE_KEY_T& ioCacheKey) {
        ioCacheKey.udt = udt;
        ioCacheKey.speciesId = speciesId;
    }

    /*
    Multipart character support: one "JPH::Character" whose shape is a "MutableCompoundShape" built from
    "CharacterConfig.parts". A part's 32-bit compound user data ("CompoundShape::GetCompoundUserData") is
    "partIdx | (role << PART_TAG_ROLE_SHIFT)"; the BODY keeps the usual "UDT_PLAYER"/"UDT_NPC" user data.

    [LIMITATION] Multipart character compound shapes are created once per cached character collider and are
    never reshaped through placement-new. "getOrCreateCachedCharacterCollider_NotThreadSafe" only updates the
    body transform for the "parts_size() > 0" path; only the single-capsule path reconstructs its
    "RotatedTranslatedShape"/"CapsuleShape" in place and calls "BodyInterface::NotifyShapeChanged". This is
    safe while "CharacterConfig.parts" is immutable per species. If per-part sizes/offsets ever become
    dynamic, update the sub-shapes through "MutableCompoundShape::ModifyShape/ModifyShapes/AddShape/RemoveShape"
    (which recalculate its internal child AABB tree), then call "BodyInterface::NotifyShapeChanged" so the
    body's mass properties and the broadphase AABB tree are refreshed; do not placement-new the compound
    shape in place.
    */
    static constexpr int32_t cMaxCharacterParts = 8;
    static constexpr int32_t PART_KNOB_STRIDE = 1; // one float (radians about +Z) per part in "CharacterDownsync.kinematic_knobs"
    static constexpr uint32_t PART_TAG_IDX_BITS = 12;
    static constexpr uint32_t PART_TAG_IDX_MASK = (1u << PART_TAG_IDX_BITS) - 1u;
    static constexpr uint32_t PART_TAG_ROLE_SHIFT = PART_TAG_IDX_BITS;

    static inline uint32_t makePartTag(const uint32_t partIdx, const uint32_t role) {
        return (role << PART_TAG_ROLE_SHIFT) | (partIdx & PART_TAG_IDX_MASK);
    }

    static inline uint32_t partIdxOfTag(const uint32_t tag) {
        return (tag & PART_TAG_IDX_MASK);
    }

    static inline uint32_t roleOfTag(const uint32_t tag) {
        return (tag >> PART_TAG_ROLE_SHIFT);
    }

    // [REMINDER] Keep in sync with "CharacterPartKind".
    static inline uint32_t tagRoleOfPartKind(const CharacterPartKind kind) {
        switch (kind) {
        case CharacterPartKind::CPK_HURTBOX:
            return 1;
        case CharacterPartKind::CPK_SHIELD:
            return 2;
        case CharacterPartKind::CPK_TERRAIN_ONLY:
            return 3;
        default:
            return 0;
        }
    }

    static inline void decodePartTag(const CompoundShape* compound, const SubShapeID& subShapeID, uint32_t& outPartIdx, uint32_t& outRole) {
        SubShapeID remainder;
        outPartIdx = compound->GetSubShapeIndexFromID(subShapeID, remainder);
        outRole = roleOfTag(compound->GetCompoundUserData(outPartIdx));
    }

    static inline uint32_t roleOfSubShapeInCompound(const CompoundShape* compound, const SubShapeID& subShapeID) {
        uint32_t partIdx = 0;
        uint32_t role = 0;
        decodePartTag(compound, subShapeID, partIdx, role);
        return role;
    }

    static inline uint32_t roleOfSubShape(const Shape* shape, const SubShapeID& subShapeID) {
        if (nullptr == shape || EShapeType::Compound != shape->GetType()) {
            return 0;
        }
        return roleOfSubShapeInCompound(static_cast<const CompoundShape*>(shape), subShapeID);
    }

    static inline uint32_t decodePartTagOfShape(const Shape* shape, const SubShapeID& subShapeID, uint32_t& outPartIdx) {
        outPartIdx = 0;
        if (nullptr == shape || EShapeType::Compound != shape->GetType()) {
            return 0;
        }
        uint32_t role = 0;
        decodePartTag(static_cast<const CompoundShape*>(shape), subShapeID, outPartIdx, role);
        return role;
    }

    static inline bool isTerrainOnlySubShape(const Shape* shape, const SubShapeID& subShapeID) {
        return (3 == roleOfSubShape(shape, subShapeID));
    }

    static inline bool isTerrainOnlySubShape(const CompoundShape* compound, const SubShapeID& subShapeID) {
        return (3 == roleOfSubShapeInCompound(compound, subShapeID));
    }

    static inline const CharacterPartConfig* partConfigOfSubShape(const CharacterConfig* cc, const Shape* shape, const SubShapeID& subShapeID) {
        if (nullptr == cc || 0 == cc->parts_size() || nullptr == shape || EShapeType::Compound != shape->GetType()) {
            return nullptr;
        }
        const CompoundShape* compound = static_cast<const CompoundShape*>(shape);
        SubShapeID remainder;
        const uint32_t idx = compound->GetSubShapeIndexFromID(subShapeID, remainder);
        if (idx >= static_cast<uint32_t>(cc->parts_size())) {
            return nullptr;
        }
        return &cc->parts(idx);
    }

    static inline bool partServesAsGroundOrWall(const CharacterPartConfig& part) {
        switch (part.serves_as_ground_or_wall()) {
        case GroundWallServing::GROUND_WALL_SERVING_ALWAYS:
            return true;
        case GroundWallServing::GROUND_WALL_SERVING_NEVER:
            return false;
        default:
            return (2 != tagRoleOfPartKind(part.kind()));
        }
    }

    static inline bool acceptsTerrainOnlyPeer(const uint64_t peerUdt) {
        return (UDT_OBSTACLE == peerUdt || UDT_TRAP == peerUdt);
    }

    // Whether a "CharacterDownsync.ground_ud" belongs to a character body or one of its hit/shield boxes.
    // Such a ground is a foothold to stand on, but never a landing surface for quota refills.
    static inline bool isCharacterGroundUd(const uint64_t groundUd) {
        if (0 == groundUd) {
            return false;
        }
        const uint64_t groundUdt = getUDT(groundUd);
        if (UDT_PLAYER == groundUdt || UDT_NPC == groundUdt) {
            return true;
        }
        uint64_t effChUdt = 0, effChUd = 0;
        return calcCharacterUserDataFromHbSbUd(groundUd, effChUdt, effChUd);
    }

    // Aggregated verdict of all contacts between one bullet and ONE multipart character in a single frame.
    typedef struct PartHitVerdict {
        bool absorb;      // any "CPK_SHIELD" sub-shape was hit => total absorb
        int32_t yieldPct; // otherwise the max "damage_yield_pct" among the hit "CPK_HURTBOX" sub-shapes
    } PART_HIT_VERDICT;

    RefConst<Shape> createCharacterCompoundShape(const CharacterConfig* cc);

    InputFrameDownsync* getOrPrefabInputFrameDownsync(int inIfdId, uint32_t inSingleJoinIndex, uint64_t inSingleInput, bool fromUdp, bool fromTcp, bool& outExistingInputMutated);

    /* 
    [WARNING] 

    The following functions "batchPutIntoPhySysFromCache & batchNonContactConstraintsSetupFromCache & batchRemoveFromPhySysAndCache" are all single-threaded, using "getOrCreateCachedXxx_NotThreadSafe" extensively. Why are they NOT made multi-threaded? Here're a few concerns.
    
    - C++11 (or any later version) "new" used in "createDefaultXxx" is thread-safe, but thread-safe "new/delete" will have "lock contention" for the non-thread-safe "sbrk" anyway regardless of thread-local-cache optimization, see https://app.yinxiang.com/fx/b5affa04-b7d0-412f-9c74-6cf5f2bc6def for more information. 
    - Operation "activeXxxColliders.push_back(...)" is not thread-safe, and we can use preallocated vector with an atomic counter to solve this.
    - Operation "transientUdToXxx[]" is not thread-safe either, especially the setter "transientUdToXxx[ud] = Xxx", we have to choose a map class which is built thread-safe instead (like ConcurrentHashMap in Java).
        - Same applies to "cachedXxColliders[]" and "cachedNonContactConstraints[]". 
    - Failure of "FrontendTest/runTestCase11" might occurr due to multi-threaded randomness of vector traversal of "activeXxxColliders" even if all the above succeeded.
    - Single-threaded traversals in "batchXxx" for just setting positions, activating/deactivating "BodyID"s in batch is already very efficient -- same big-O time comlexity as just dispatching the jobs -- while multi-threaded overhead and the use of "bi" instead of "biNoLock" might be slower when there's no heavy workload like "BroadPhase/NarrowPhaseQuery".
    - Invocations to "biNoLock->CreateBody(...)", "biNoLock->NotifyShapeChanged(...)" and "biNoLock->SetPositionAndRotation(...)" are most likely to induce QuadTree structure change or re-balancing, and would be expensive in multi-threaded handling too, thus they are currently done in "batchXxx".
        - Invocations to "bi->SetGravityFactor(...)", "bi->SetFriction(...)" and "bi->SetRestitution(...)" won't induce QuadTree structure change or re-balancing, hence they are currently done in a multi-threaded manner.    

    On the contrary, "Body* BodyInterface::CreateBody(const BodyCreationSettings &inSettings)" works well in multi-threaded context because
    - It DOESN'T care about de-duplication w.r.t. my custom definition of "key"s, e.g. the key of "cachedChColliders[]". 
    - It USES "BodyID" which is essentially an "array index" for "BodyManager::mBodies", moreover [BodyManager::AddBody](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Body/BodyManager.cpp#L294) also uses a mutex [BodyManager.mBodiesMutex](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Body/BodyManager.h#L332), hence it would be AT BEST just equivalent to the aforementioned "preallocated vector with an atomic counter" solution. 
    */
    void batchPutIntoPhySysFromCache(const int currRdfId, const RenderFrame* currRdf, RenderFrame* nextRdf, const float dt);
    void batchNonContactConstraintsSetupFromCache(const int currRdfId, const RenderFrame* currRdf, RenderFrame* nextRdf);
    void batchRemoveFromPhySysAndCache(const int currRdfId, const RenderFrame* currRdf);

    inline bool isFreeForGroundReattachment(const CharacterState chState) {
        return nonAttackingSet.count(chState) && !proactiveJumpingSet.count(chState) && !atkedSet.count(chState) && !noOpSet.count(chState);
    }

    void updateBtnHoldingByInput(const CharacterDownsync& currChd, const InputFrameDecoded& decodedInputHolder, CharacterDownsync* nextChd);

    void deriveCharacterOpPattern(const int currRdfId, const CharacterDownsync& currChd, const Vec3& currChdFacing, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CharacterDownsync* nextChd, bool currEffInAir, bool notDashing, const InputFrameDecoded& ifDecoded, int& outPatternId, int& outEffDx, int& outEffDy);

    void processSingleCharacterInput(const int currRdfId, float dt, int patternId, int effDx, int effDy, bool slowDownToAvoidOverlap, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, uint64_t ud, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking, bool currInBlockStun, bool currAtked, bool currParalyzed, const bool currIsFlying, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CharacterDownsync* nextChd, RenderFrame* nextRdf, bool& usedSkill, const CH_COLLIDER_T* chCollider, InputInducedMotion* ioInputInducedMotion, bool& ioGravityDirty, bool& ioFrictionDirty);

    void grantDodgeFrames(const CharacterConfig* cc, CharacterDownsync* nextChd, int& outNewEffDodgeRdfCnt);
    bool shouldGrantDodgeByBulletHit(const CharacterDownsync& currChd, const uint64_t udtLhs, const Bullet& rhsCurrBl, const CharacterConfig* cc, const BulletConfig** outDodgeBulletConfig) const;
    void calcFallenDeath(const RenderFrame* currRdf, RenderFrame* nextRdf);
    bool isInBlownUpStartup(const CharacterDownsync& cd, const CharacterConfig* cc);
    bool isInJumpStartup(const CharacterDownsync& cd, const CharacterConfig* cc);
    bool isJumpStartupJustEnded(const CharacterDownsync& currCd, const CharacterDownsync* nextCd, const CharacterConfig* cc);
    void jamBtnHolding(CharacterDownsync* nextChd);
    inline static void resetInputInducedMotion(InputInducedMotion* ioInputInducedMotion, const bool resetVelCOM=false) {
        ioInputInducedMotion->forceCOM.Set(0, 0, 0);
        ioInputInducedMotion->torqueCOM.Set(0, 0, 0);
        if (resetVelCOM) {
            ioInputInducedMotion->velCOM.Set(0, 0, 0);
            ioInputInducedMotion->angVelCOM.Set(0, 0, 0);
        }
    }


    void prepareJumpStartup(const int currRdfId, const CharacterDownsync& currChd, const bool currIsFlying, const uint64_t currChdUd, const MassProperties& massProps, const Vec3& currChdFacing, const int patternId, CharacterDownsync* nextChd, const bool currEffInAir, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, const bool currParalyzed, const CH_COLLIDER_T* chCollider, const bool currInJumpStartup, const bool currDashing, InputInducedMotion* ioInputInducedMotion);

    void processInertiaWalkingHandleZeroEffDx(const int currRdfId, float dt, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, CharacterDownsync* nextChd, int effDy, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, bool effInAir, bool currParalyzed, const bool isInWalkingAtkAndNotRecovered, const uint64_t ud, const CH_COLLIDER_T* chCollider, const bool currDashing, InputInducedMotion* ioInputInducedMotion, bool& ioGravityDirty, bool& ioFrictionDirty);
    void processInertiaWalking(const int currRdfId, float dt, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, CharacterDownsync* nextChd, bool currEffInAir, int effDx, int effDy, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, bool currParalyzed, bool currInBlockStun, const uint64_t ud, const CH_COLLIDER_T* chCollider, const bool currInJumpStartup, const bool nextInJumpStartup, const bool currDashing, InputInducedMotion* ioInputInducedMotion, bool& ioGravityDirty, bool& ioFrictionDirty);

    void processInertiaFlyingHandleZeroEffDxAndDy(const int currRdfId, float dt, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, CharacterDownsync* nextChd, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, bool currParalyzed, const bool isInWalkingAtkAndNotRecovered, const uint64_t ud, const CH_COLLIDER_T* chCollider, const bool currDashing, InputInducedMotion* ioInputInducedMotion, bool& ioGravityDirty, bool& ioFrictionDirty);

    void processInertiaFlying(const int currRdfId, float dt, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, CharacterDownsync* nextChd, int effDx, int effDy, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, bool currParalyzed, bool currInBlockStun, const uint64_t ud, const CH_COLLIDER_T* chCollider, const bool currInJumpStartup, const bool nextInJumpStartup, const bool currDashing, InputInducedMotion* ioInputInducedMotion, bool& ioGravityDirty, bool& ioFrictionDirty);

    void calcSingleBulletEffDamage(const int currRdfId, const CharacterDownsync* nextVictimChd, const Vec3 nextVictimFacing, const CharacterConfig* nextVictimCc, const Bullet* rhsCurrBl, const BulletConfig* rhsBlConfig, const bool isAllyTargetingBl, int* outBulletEffDamage, int* outBulletDef1QuotaReduction, bool* outSuccessfulDef1);
    void calcSingleBulletEffDamage(const int currRdfId, const Trap* nextVictimTp, const TrapConfig* nextVictimTpConfig, const TrapConfigFromTiled* nextVictimTpConfigFromTiled, const Bullet* rhsCurrBl, const BulletConfig* rhsBlConfig, int* outBulletEffDamage);

    void handleLhsCharacterCollisionWithRhsBullet(
        const int currRdfId,
        RenderFrame* nextRdf,
        const uint64_t udLhs, const uint64_t udtLhs, const CharacterDownsync* currChd, const bool currIsFlying, CharacterDownsync* nextChd, const Vec3& nextChdFacing,
        const uint64_t udRhs, const uint64_t udtRhs,
        const ContactPoints& inContactPoints,
        const int32_t damageYieldPct, const bool absorb,
        uint32_t& outNewEffDebuffSpeciesId, int& outNewDamage, bool& outNewEffAtked, bool& outNewEffBlownUp, int& outNewEffFramesToRecover, int& outEffDef1QuotaReduction, float& outNewEffPushbackVelX, float& outNewEffPushbackVelY, uint64_t& outClosestOffenderUd, int& outClosestOffenderBulletTeamId, float& outClosestOffenderScore, Vec3& outClosestOffenderPosDiff, bool& outShouldSkipGroundServing, bool& outShouldSkipWallServing);

    void handleLhsTrapCollisionWithRhsBullet(
    const int currRdfId, 
    RenderFrame* nextRdf,
    const uint64_t udLhs, const uint64_t udtLhs, const Trap* currTp, const TrapConfig* tpConfig, const TrapConfigFromTiled* tpConfigFromTile, Trap* nextTp,
    const uint64_t udRhs, const uint64_t udtRhs, 
    const ContactPoints& contactPointsLhs,
    int& outNewDamage, float& outNewEffPushbackVelX, float& outNewEffPushbackVelY);

    /*
    ============================== PREALLOCATED SLOT SPAWNING ==============================

    Every TOP-LEVEL "RenderFrame" array ("players", "npcs", "bullets", "pickables", "dynamic_traps", "triggers") is
    PREALLOCATED at frame creation: "ArenaAllocRdf" adds the ring frames' arrays at the matching
    "*_prealloc_*_capacity()" constant, "preallocateRdfArrays" adds the room-capacity "players" and the start rdf's
    "triggers"/"dynamic_traps" at reset/step, and the start rdf comes from the factory
    ("JoltCSharpBindings.NewPreallocatedRdf" / "TestHelper::NewPreallocatedRdf").
    "CopyRdf" copies by the count bookkeeper with plain "mutable_xxx(i)" and never grows an array. A per-rdf
    spawner, including one called from a parallel job, takes its slot like this (slot writes are disjoint; job
    completion order may still permute slots/IDs, which is accepted as id-order chaos after rollback chasing):

        auto slotIdx = mNextRdfXxxCount.fetch_add(1, std::memory_order_relaxed);   // atomic: disjoint indices
        if (slotIdx >= globalPrimitiveConsts->*_capacity()) { --mNextRdfXxxCount; return ...; }
        Xxx* slot = mutablePreallocatedSlot(nextRdf->mutable_xxx(), slotIdx);     // index write, never "add_*()"
        if (nullptr == slot) { --mNextRdfXxxCount; return ...; }
        ... write ONLY "slot"'s fields ...

    Scalar repeated fields ("aiming_rays", "fulfilled_triggers", "prepared_trigger_uds") use the same atomic counter
    and capacity check, then "stepResult->set_xxx(slotIdx, value)". Their slot order (and duplicate prepared-trigger
    UDs) is job-completion dependent by design and accepted as out-of-order rollback behavior.

    [WARNING] NEVER call "RenderFrame.add_xxx()" from code reachable by the parallel jobs of "CalcSingleStep".
    Protobuf repeated fields keep their length in a plain non-atomic counter and grow by reallocating the element
    array, so two concurrent "add_xxx()" calls corrupt the field -- exactly the "Check failed: index < current_size_"
    crash caused by two NPCs dropping pickables in the same rdf. Index writes are safe instead because they read the
    (unchanged) element array and touch only the caller's own message.

    "add_xxx()" is legitimate ONLY in the preallocation sites ("ArenaAllocRdf"/"preallocateRdfArrays"/the frame
    factories) and on the per-character / per-trap nested arrays ("inventory_slots"/"buff_list"/...) that exactly one
    job owns at a time; "CopyRdf" itself must not grow any top-level array. When a spawn capacity is exceeded, call
    "reportPreallocationOverflow(...)" so debug builds log "Increase your preallocation size to allow more
    Player/NPC/Bullet/Trap/Pickable/Trigger" and assert; Release builds clamp or drop the spawn without logging.
    =======================================================================================
    */
    template <typename MsgT>
    static inline MsgT* mutablePreallocatedSlot(google::protobuf::RepeatedPtrField<MsgT>* slots, const uint32_t slotIdx) {
        if (slotIdx >= static_cast<uint32_t>(slots->size())) {
            return nullptr;
        }
        return slots->Mutable(static_cast<int>(slotIdx));
    }

    /*
    Melee self-stun requests are counted per rdf and committed single-threaded after
    "postPhysicsUpdateMTBarrier2". The buffer is sized in "ResetStartRdf" to the bullet preallocation
    capacity, so it lives off the stack and is reused without per-rdf allocation.
    */
    struct PendingMeleeSelfStun {
        uint64_t offenderUd = 0;
        uint32_t activeSkillId = 0;
        int32_t activeSkillHit = 0;
        int32_t stunFrames = 0;
    };
    std::vector<PendingMeleeSelfStun> pendingMeleeSelfStuns;

    /*
    Reflecting Pool: players record "I pressed F on this shop trigger" into this small fixed buffer from the
    character jobs; the single-threaded tail picks the lowest player UD per trigger (deterministic tie-break) and
    opens the wish window. The open/done state itself lives in the Trigger fields that are already part of every
    RenderFrame and copied by CopyRdf, so rollback restores it without any additional snapshot state.
    */
    struct PendingShopOpen {
        uint64_t triggerUd = 0;
        uint64_t playerUd = 0;
    };
    std::vector<PendingShopOpen> pendingShopOpens;
    std::atomic<int> mNextRdfShopOpenCnt{0};
    static constexpr int REFLECTING_POOL_OPEN_REQUEST_CAPACITY = 16;

    bool addBlHitToNextFrame(const int currRdfId, RenderFrame* nextRdf, const Bullet* referenceBullet, const Vec3& newPos, const int damageDealed);
    bool addVfxAsBlHitToNextFrame(const int currRdfId, RenderFrame* nextRdf, const uint32_t skillId, const Vec3& newPos, const Quat& newRot);
    bool addNewCharacterBulletToNextFrame(const int currRdfId, const CharacterDownsync* currChd, const Vec3& currChdFacing, const CharacterConfig* cc, const bool currParalyzed, const bool currEffInAir, const Skill* skillConfig, const int activeSkillHit, const uint32_t activeSkillId, RenderFrame* nextRdf, const Bullet* referenceBullet, const BulletConfig* referenceBulletConfig, const uint64_t offenderUd, const int bulletTeamId, const Vec3* explicitSpawnOrigin = nullptr, const Quat* explicitSpawnRotation = nullptr, const uint64_t nextHopperTargetUd = 0, const uint64_t nextHopperPreviousVictimUd = 0);
    bool addNewTerrainSpikeToNextFrame(const int currRdfId, const Vec3& pos, const Quat& rot, RenderFrame* nextRdf, const uint64_t offenderUd, const int bulletTeamId, const uint32_t terrainSpikeSectionIndex = 0);

    /*
    "hopper_missile" homing, see "BulletConfig.hopper_missile" & the "missile_*" fields for the semantics.

    - "isHopperMissileTargetEligible" checks ONLY the game-state preconditions of a candidate target: a living, non-invincible character of a different "bullet_team_id".

    - "searchHopperMissileTargetInVision" runs the bullet's narrow phase vision cone (plus a line-of-sight "CastRay") around the bullet, just like "BaseNpcReaction::extractKeyEntitiesInVision" does for an NPC; it returns "preferredUd" if that one is still in sight, otherwise the nearest opponent in sight iff "allowSearch", or 0.

    - "stepHopperMissileHoming" refreshes "Bullet.target_ud" and then rotates the bullet's heading & velocity toward it, KEEPING the velocity magnitude.
    */
    bool isHopperMissileTargetEligible(const uint64_t candUd, const int selfBulletTeamId) const;
    uint64_t searchHopperMissileTargetInVision(const Bullet& currBl, const BulletConfig* blConfig, const uint64_t preferredUd, const bool allowSearch, const Vec3Arg& selfBlPos, const BodyID& selfBodyID) const;
    uint64_t searchBulletTargetInVision(const Bullet& currBl, const BulletConfig* blConfig, const uint64_t preferredUd, const bool allowSearch, const Vec3Arg& selfBlPos, const uint64_t offenderUd, const BodyID& selfBodyID, const uint64_t excludedUd = 0) const;
    void stepHopperMissileHoming(const int currRdfId, const Bullet& currBl, Bullet* nextBl, const BulletConfig* blConfig, const float dt);

    bool addNewNpcToNextFrame(int currRdfId, float x, float y, float qx, float qy, float qz, float qw, uint32_t chSpeciesId, int teamId, NpcGoal initGoal, int initFramesToRecover, RenderFrame* nextRdf, uint32_t publishingToTriggerIdUponExhausted, uint64_t waveNpcKilledMaskCounter, uint32_t subscribesToTriggerId, const uint64_t dropPktSpawnKey, const uint32_t prevFrameNpcCount);

    void summonNpc(const int currRdfId, const Bullet& bl, const uint32_t chSpeciesId, const int initFramesToRecover, RenderFrame* nextRdf, const uint32_t prevFrameNpcCount);

    /*
    One candidate of a resolved kill-drop table within a battle: the pickup to spawn, plus the UPPER BOUND of
    the weight interval it owns -- the prefix sum of weights up to and including it. Keeping the bound instead
    of the raw weight makes the draw a single "upper_bound", with no parallel array to fall out of step and no
    field that is dead once the table is built.

    Index 0 is always the "None" candidate, so index 0 means "no drop" without a second flag, and a table's
    total is simply "back().cumulativeWeight"; an empty table means nothing is droppable. Entries keep their
    AUTHORED order (the "None" entry aside) because nothing is sorted, which keeps the draw identical on every
    peer. Tables are built once per battle from "CharacterConfig.drop_options", replaced wholesale by the
    level's "BattleSpecificConfig.per_species_drop_options_override" /
    "CharacterBattleSpecificConfig.drop_options_override".
    */
    struct ResolvedDropOption {
        uint32_t pickupType = 0;
        uint32_t cumulativeWeight = 0;
    };
    using ResolvedDropTable = std::vector<ResolvedDropOption>;
    std::unordered_map<uint32_t, ResolvedDropTable> resolvedDropBySpecies;
    std::unordered_map<uint64_t, ResolvedDropTable> resolvedDropByUd; // Per-character battle-scope overrides.
    bool resolvedDropOptionsReady = false;

    int addPkConsumedToNextFrame(const int currRdfId, RenderFrame* nextRdf, const Pickable* referencePk, const uint64_t pickerUd);
    int addNewPickableToNextFrame(const int currRdfId, RenderFrame* nextRdf, const uint32_t pType, const Vec3& newPos, const Vec3& newVel, const int quota, const int lifetimeRdfCount);
    int resolveTrapBulletTeamId(const Trap& currTp, const TrapConfigFromTiled* tpConfigFromTile) const;
    
    void processWallGrabbingPostPhysicsUpdate(const int currRdfId, const CharacterDownsync& currChd, CharacterDownsync* nextChd, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, const CH_COLLIDER_T* cv, bool inJumpStartupOrJustEnded);

    bool transitToDying(const int currRdfId, const CharacterDownsync& currChd, const bool cvInAir, CharacterDownsync* nextChd);
    bool transitToDying(const int currRdfId, const PlayerCharacterDownsync& currPlayer, const bool cvInAir, PlayerCharacterDownsync* nextPlayer);
    bool transitToDying(const int currRdfId, const NpcCharacterDownsync& currNpc, const bool cvInAir, NpcCharacterDownsync* nextNpc);
    bool transitToDying(const int currRdfId, const Trap& currTp, Trap* nextTp);

    static uint64_t calcBeatsCntCreditorUd(const CharacterDownsync& deadChd, const uint64_t deadUd);
    void queueBeatsCntInc(const CharacterDownsync& deadChd, const uint64_t deadUd);
    void applyBeatsCntInc(const uint64_t creditorUd, const int inc);
    void creditKillerOf(const CharacterDownsync& deadChd, const uint64_t deadUd);

    void processDelayedBulletSelfVel(const int currRdfId, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, CharacterDownsync* nextChd, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, const bool currParalyzed, const bool nextEffInAir, InputInducedMotion* ioInputInducedMotion);

    virtual void stepSingleChdState(const int currRdfId, const RenderFrame* currRdf, RenderFrame* nextRdf, StepResult* stepResult, const float dt, const uint64_t ud, const uint64_t udt, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CH_COLLIDER_T* single, const CharacterDownsync& currChd, const bool currIsFlying, CharacterDownsync* nextChd, bool& groundBodyIsChCollider, bool& isDead, bool& cvOnWall, bool& cvSupported, bool& cvInAir, bool& inJumpStartupOrJustEnded, CharacterBase::EGroundState& cvGroundState, InputInducedMotion* inputInducedMotion, uint64_t& outClosestOffenderUd, int& outClosestOffenderBulletTeamId, float& outClosestOffenderScore, Vec3& outClosestOffenderPosDiff, Quat& outNextChdQ, Vec3& outNextChdFacing);

    void handoverImpactCooldown(CharacterDownsync* nextChd, const BulletConfig* activeBulletConfig);

    virtual void postStepSingleChdStateCorrection(const int currRdfId, const uint64_t udt, const uint64_t ud, const CH_COLLIDER_T* chCollider, const CharacterDownsync& currChd, const bool currIsFlying, CharacterDownsync* nextChd, const Quat nextChdQ, const Vec3 nextChdFacing, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, bool cvSupported, bool cvInAir, bool cvOnWall, bool currNotDashing, bool currEffInAir, bool oldNextNotDashing, bool oldNextEffInAir, bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const InputInducedMotion* inputInducedMotion, StepResult* stepResult);

    void calcAimingRay(const uint64_t udt, const uint64_t ud, const CharacterDownsync& nextChd, const Vec3 nextChdFacing, const BodyID& selfBodyID, StepResult* stepResult);

    virtual void topoSortTriggerConfigFromTiledList(WsReq* initializerMapData);
    virtual void stepOtherSingleTriggerState(const int currRdfId, const Trigger& currTrigger, Trigger* nextTrigger, RenderFrame* nextRdf, StepResult* stepResult);
    virtual void stepReflectingPoolTriggerState(const int currRdfId, const Trigger& currTrigger, Trigger* nextTrigger, RenderFrame* nextRdf, StepResult* stepResult);
    void settleReflectingPoolInteractions(const int currRdfId, RenderFrame* nextRdf, const InputFrameDownsync* ifd, const uint32_t playersCnt);
    virtual void stepSingleIndiWaveNpcSpawner(const int currRdfId, const Trigger& currTrigger, Trigger* nextTrigger, RenderFrame* nextRdf, StepResult* stepResult, const uint32_t prevFrameNpcCount);
    virtual void stepSingleIndiWavePickableSpawner(const int currRdfId, const Trigger& currTrigger, Trigger* nextTrigger, RenderFrame* nextRdf, StepResult* stepResult);

    void leftShiftDeadNpcs(const int currRdfId, RenderFrame* nextRdf);
    void leftShiftDeadBullets(const int currRdfId, RenderFrame* nextRdf);
    void leftShiftDeadDynamicTraps(const int currRdfId, RenderFrame* nextRdf);
    void leftShiftDeadTriggers(const int currRdfId, RenderFrame* nextRdf);
    void leftShiftDeadPickables(const int currRdfId, RenderFrame* nextRdf);

    template <typename OwnerT>
    void leftShiftDeadBlImmuneRecords(const int currRdfId, OwnerT* nextOwner);
    void leftShiftDeadBuffs(const int currRdfId, CharacterDownsync* nextChd);
    void leftShiftDeadDebuffs(const int currRdfId, CharacterDownsync* nextChd);
    
    inline void ClearBuff(Buff* buff) {
        buff->set_species_id(globalPrimitiveConsts->terminating_buff_species_id());
    }

    inline void ClearBuffList(CharacterDownsync* mutableChd) {
        mutableChd->set_buff_count(0);
        if (0 >= mutableChd->buff_list_size()) return;
        Buff* toSingle = mutableChd->mutable_buff_list(0);
        ClearBuff(toSingle);
    }

    inline void ClearDebuff(Debuff* debuff) {
        debuff->set_species_id(globalPrimitiveConsts->terminating_debuff_species_id());
    }

    inline void ClearDebuffList(CharacterDownsync* mutableChd) {
        mutableChd->set_debuff_count(0);
        if (0 >= mutableChd->debuff_list_size()) return;
        Debuff* toSingle = mutableChd->mutable_debuff_list(0);
        ClearDebuff(toSingle);
    }

    inline void ClearInventorySlot(InventorySlot* ivs) {
        ivs->set_stock_type(InventorySlotStockType::NoneIv);
        ivs->set_quota(0);
        ivs->set_gauge_charged(0);
        ivs->set_frames_to_recover(0);
        ivs->set_adhoc_skill_id(globalPrimitiveConsts->no_skill());
    }

    inline void ClearInventory(CharacterDownsync* mutableChd) {
        /*
        [REMINDER]
        - Traverse by the LOGICAL count "ivs_count" rather than by the physical "inventory_slots_size()", and DO NOT shrink "inventory_slots" here -- each slot keeps its FIXED index for the whole battle.
        - "ivs_count" is maintained as "<= inventory_slots_size()" by "FillInventoryFromConfig" (which excludes trailing "NoneIv" slots from the count but keeps them as capacity); the clamp below only keeps "mutable_inventory_slots(k)" in range should that invariant ever be violated.
        */
        const int physicalSlotCnt = mutableChd->inventory_slots_size();
        const int effSlotCnt = (mutableChd->ivs_count() < physicalSlotCnt ? mutableChd->ivs_count() : physicalSlotCnt);
        for (int k = 0; k < effSlotCnt; k++) {
            ClearInventorySlot(mutableChd->mutable_inventory_slots(k));
        }
        mutableChd->set_ivs_count(0);

        /*
        [REMINDER] See corresponding comments in "CopyChd".
        */
        if (mutableChd->has_atk1_magazine()) {
            ClearInventorySlot(mutableChd->mutable_atk1_magazine());
        }

        if (mutableChd->has_super_atk_gauge()) {
            ClearInventorySlot(mutableChd->mutable_super_atk_gauge());
        }
    }

    inline void ClearBulletImmuneRecord(BulletImmuneRecord* bir) {
        bir->set_bullet_id(globalPrimitiveConsts->terminating_bullet_id());
        bir->set_remaining_lifetime_rdf_count(0);
    }

    inline void ClearBulletImmuneRecords(CharacterDownsync* mutableChd) {
        mutableChd->set_bir_count(0);
        if (0 < mutableChd->bullet_immune_records_size()) {
            BulletImmuneRecord* toSingle = mutableChd->mutable_bullet_immune_records(0);
            ClearBulletImmuneRecord(toSingle);
        }
    }

    inline void ClearBulletImmuneRecords(Trap* mutableTrap) {
        mutableTrap->set_bir_count(0);
        if (0 < mutableTrap->bullet_immune_records_size()) {
            BulletImmuneRecord* toSingle = mutableTrap->mutable_bullet_immune_records(0);
            ClearBulletImmuneRecord(toSingle);
        }
    }

    inline void ClearTrigger(Trigger* trigger) {
        trigger->set_id(globalPrimitiveConsts->terminating_trigger_id());
    }

    inline void ClearDynamicTrap(Trap* trap) {
        ClearBulletImmuneRecords(trap);
        trap->set_id(globalPrimitiveConsts->terminating_trap_id());
        trap->set_hp(0);
        trap->set_constraint_bias(0);
        trap->set_damaged_hint_rdf_countdown(0);
        trap->set_damaged_elemental_attrs(0);
        trap->set_team_id(globalPrimitiveConsts->terminating_bullet_team_id());
    }

    inline void ClearBullet(Bullet* bullet) {
        bullet->set_id(globalPrimitiveConsts->terminating_bullet_id());
    }

    inline void ClearPickable(Pickable* pickable) {
        pickable->set_id(globalPrimitiveConsts->terminating_pickable_id());
    }

    void ClearNpcChd(NpcCharacterDownsync* npc);
    void ClearChd(CharacterDownsync* chd);

    void CopyIfd(const InputFrameDownsync* from, InputFrameDownsync* to);
    void CopyRdf(const RenderFrame* from, RenderFrame* to);
    void CopyPlayerChd(const PlayerCharacterDownsync* from, PlayerCharacterDownsync* to);
    void CopyNpcChd(const NpcCharacterDownsync* from, NpcCharacterDownsync* to);
    void CopyChd(const CharacterDownsync* from, CharacterDownsync* to);
    void CopyBullet(const Bullet* from, Bullet* to);
    void CopyTrap(const Trap* from, Trap* to);
    void CopyTrigger(const Trigger* from, Trigger* to);
    void CopyPickable(const Pickable* from, Pickable* to);
    void copyStepResult(const StepResult* from, StepResult* to);

    bool FillInventorySlotFromConfig(const InventorySlotConfig* from, InventorySlot* to);
    bool FillInventoryFromConfig(const CharacterConfig* chConfig, CharacterDownsync* mutableChd, const CharacterBattleSpecificConfig* ccOverride);
    /*
    Death/revive variant of "FillInventoryFromConfig": the configured slots, magazine and super gauge reset exactly
    as before, but slots carrying an adhoc pickup ("adhoc_skill_id" set by "grantAdhocSkillToInventory") are written
    back with their contents, stock type and "ivs_count" coverage. Only the respawn refill uses this; "ResetStartRdf"
    keeps the plain refill so a level restart/save never carries adhoc items into the next run.
    */
    void refillInventoryFromConfigPreservingAdhoc(const CharacterConfig* chConfig, CharacterDownsync* mutableChd, const CharacterBattleSpecificConfig* ccOverride);

    void fillKinematicKnobsFromConfig(const CharacterConfig* cc, CharacterDownsync* mutableChd);

    static inline void ensureKinematicKnobCapacity(CharacterDownsync* chd, const int requiredCnt) {
        while (chd->kinematic_knobs_size() < requiredCnt) {
            chd->add_kinematic_knobs(0.0f);
        }
    }

    /// The "init_skill_transit" table that actually decides whether a pattern yields a skill: a per-ud override wins over the species config.
    const google::protobuf::Map<int32_t, uint32_t>* effectiveInitSkillTransit(const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride) const;

    /*
    Intercepts the "encodedPattern -> skillId" step of init-skill resolution with the per-species skill-tree ladders,
    READ-ONLY w.r.t. battle state: "encoded_pattern_skill_tree_claim_mask" names the bits that may rewrite this cell,
    and their intersection with "skill_tree_state" keys "tree_mask_skill_transit". There is one mask per cell, so a
    higher level or better gear does not add a table entry -- it rewrites "skill_tree_state", and this lookup resolves
    the new id on the next init. A miss on either map, or a zero intersection, returns "baseSkillId", i.e. the authored
    "init_skill_transit" value. The cancel-transit path does not consult this function: a cancel is resolved against
    the active skill's own bullet config, so its graph follows whichever skill the init cell resolved to.
    */
    int skillTreeLookup(const CharacterConfig* cc, const uint64_t skillTreeState, const int encodedPattern, const int baseSkillId) const;

    /*
    Keeps the charge's recovery timer armed for a character sitting in "Atk7_Charging". "pattern_hold_b" used to be
    the only tick that did this; since an A rising edge now overwrites that pattern in the slot, both branches call
    this so the two can never drift apart.
    */
    void armChargingRecoveryIfNeeded(const CharacterDownsync& currChd, CharacterDownsync* nextChd, const Skill* activeSkillConfig, const CharacterConfig* cc) const;

    /*
    The claim-keyed config resolution is stateless, so it is exposed as static members: the battle uses them, and the C
    API ("joltc_api.cpp") answers the same questions for a species id without needing a battle instance. Keeping one
    implementation is the point -- the managed side used to carry a copy of these rules, which drifted.
    */
public:
    /*
    The claim key shared by every claim-keyed config: "claim mask & state". Progress adds bits in ascending order, so
    the intersection is always a prefix of the cell's mask rather than an arbitrary subset, and 0 means "no claim",
    i.e. the baseline.
    */
    static inline uint64_t claimKey(const uint64_t claimMask, const uint64_t skillTreeState) {
        return claimMask & skillTreeState;
    }

    static uint64_t claimMaskForPattern(const CharacterConfig* cc, const int encodedPattern);

    /*
    Resolve a claim-keyed per-character resource, READ-ONLY w.r.t. battle state. The magazine and the gauge key off
    their trigger cell (plain "PatternB", "PatternInventorySlotC"), the two quotas off their own claim mask; a miss
    keeps the species field, and a zero quota cap means the capability is unavailable. "FillInventoryFromConfig" and
    the per-frame slot elapse are the only callers, so a mask change materializes the new claim in the same frame.
    */
    static const InventorySlotConfig* resolveAtk1MagazineConfig(const CharacterConfig* cc, const uint64_t skillTreeState);
    static const InventorySlotConfig* resolveSuperAtkGaugeConfig(const CharacterConfig* cc, const uint64_t skillTreeState);
    static uint32_t resolveAirJumpQuotaCap(const CharacterConfig* cc, const uint64_t skillTreeState);
    static uint32_t resolveAirDashQuotaCap(const CharacterConfig* cc, const uint64_t skillTreeState);

    /*
    Capsule shape for a character state. "calcChdShapeByChState" is the rule; the downsync overload only supplies the
    one fact the rule needs from the character ("Atked1" distinguishes in-air from grounded).
    */
    static void calcChdShapeByChState(const CharacterState chState, const uint64_t groundUd, const CharacterConfig* cc, float& outCapsuleRadius, float& outCapsuleHalfHeight);
    static void calcChdShape(const CharacterDownsync* chd, const CharacterState chState, const CharacterConfig* cc, float& outCapsuleRadius, float& outCapsuleHalfHeight) {
        calcChdShapeByChState(chState, chd->ground_ud(), cc, outCapsuleRadius, outCapsuleHalfHeight);
    }

    /*
    Pose of a non-melee bullet whose hitbox offset is carried from the shooter at the Startup -> Active transition
    ("BulletConfig.startup_carries_hitbox_offset"). Both the first Active render state and the collider placed by
    "batchPutIntoPhySysFromCache" must call this with the same shooter state, otherwise the shot snaps on screen.
    */
    static void calcStartupCarryBulletPose(const CharacterDownsync& chd, const Skill* skill, const BulletConfig* bulletConfig, Vec3& outPos, Quat& outRot, const bool active = false, const int activeFrames = 0, const float dt = 0.0f);

protected:

    bool useSkill(const int currRdfId, RenderFrame* nextRdf, const CharacterDownsync& currChd, const Vec3& currChdFacing, uint64_t ud, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CharacterDownsync* nextChd, int effDx, int effDy, int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking, bool currInBlockStun, bool currAtked, bool currParalyzed, int& outSkillId, const Skill*& outSkill, const BulletConfig*& outPivotBc);

    bool applySkillById(const int currRdfId, RenderFrame* nextRdf, const CharacterDownsync& currChd, const Vec3& currChdFacing, uint64_t ud, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CharacterDownsync* nextChd, bool currEffInAir, bool currParalyzed, int targetSkillId, int& outSkillId, const Skill*& outSkill, const BulletConfig*& outPivotBc);

    bool useInventorySlot(const int currRdfId, RenderFrame* nextRdf, const int slotArrIdx, const CharacterDownsync& currChd, const Vec3& currChdFacing, uint64_t ud, const CharacterConfig* cc, const CharacterBattleSpecificConfig* chOverride, CharacterDownsync* nextChd, bool currEffInAir, bool currParalyzed, int& outSkillId, const Skill*& outSkill, const BulletConfig*& outPivotBc);

    bool grantAdhocSkillToInventory(const uint32_t adhocSkillId, const int amount, CharacterDownsync* nextChd);
    static bool IsChargingAtkChState(CharacterState chState) {
        return (CharacterState::Atk7_Charging == chState);
    }

    inline const CharacterBattleSpecificConfig* getChOverride(const uint64_t ud) {
        if (!characterOverrides || !characterOverrides->count(ud)) return nullptr;
        return &(characterOverrides->at(ud));
    }

    inline const CharacterConfig* getCc(uint32_t speciesId) const {
        auto& ccs = globalConfigConsts->character_configs();
        JPH_ASSERT(ccs.contains(speciesId));
        auto& v = ccs.at(speciesId);
        return &v;
    }

    inline const TriggerConfig* getTriggerConfig(uint32_t tt) {
        auto& tcs = globalConfigConsts->trigger_configs();
        JPH_ASSERT(tcs.contains(tt));
        auto& v = tcs.at(tt);
        return &v;
    }

    CH_COLLIDER_T* createDefaultCharacterCollider(const CharacterConfig* cc, const Vec3Arg& newPos, const QuatArg& newRot, const uint64_t newUd, BodyInterface* inBodyInterface);

    inline EMotionType calcBlMotionType(const BulletType blType) {
        /*
         Kindly note that in Jolt, "NonDynamics v.s. NonDynamics" (e.g. "Kinematic v.s. Static" or even "Kinematic v.s. Kinematic") WOULDN'T be automatically handled by "ContactConstraintManager" (https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/ContactConstraintManager.cpp#L1108). 
         
         It's very deep in the collision handling callstack (https://github.com/genxium/JoltDLLMU/blob/main/JoltBindings/RuleOfThumb.md) and there's no simple hook to override this behavior while integrating well with the existing solver.
         
         By the time of writing, I think it's both difficult and unnecessary to find a way of adding "Kinematic-Static ContactConstraint" or "Kinematic-Kinematic ContactConstraint" into "ContactConstraintManager".
        */
        switch (blType) {
            case BulletType::MagicalFireball:
            case BulletType::Melee:
                return EMotionType::Kinematic;
            case BulletType::MechanicalCartridge:
            case BulletType::MechanicalBouncerSpherical:
            case BulletType::GroundWave:
                return EMotionType::Dynamic;
            default:
                return EMotionType::Static;
        }
    }

    inline bool calcBlIsSensor(const BulletType blType) {
        switch (blType) {
            case BulletType::MechanicalCartridge:
            case BulletType::MechanicalBouncerSpherical:
                return false;
            default:
                return true;
        }
    }

    BL_COLLIDER_T* createDefaultBulletCollider(const BulletType blType, const ConvexShapeSettings* shapeSettings, const EMotionType motionType, const bool isSensor, const Vec3Arg& newPos, const QuatArg& newRot, BodyInterface* inBodyInterface);

    TP_COLLIDER_T* createDefaultTrapCollider(const Vec3Arg& newHalfExtent, const Vec3Arg& newPos, const QuatArg& newRot, const float newConvexRadius, const EMotionType motionType, const bool isSensor, const ObjectLayer objLayer, BodyInterface* inBodyInterface);
    /*
    [LIMITATION] A trap collider with "extra_colliding_sections" uses a "MutableCompoundShape" created once per
    cached collider. "getOrCreateCachedTrapCollider_NotThreadSafe" skips the single-box placement-new and
    "NotifyShapeChanged" update block for this path and only sets the body transform, relying on the compound
    trap's geometry being static. "TP_CACHE_KEY_T" therefore includes a signature of the effective box sizes,
    density, spin-dependent thickness, "colliding_section_override" and "extra_colliding_sections", so a slightly
    different compound trap cannot pop a pooled body whose shape was built for another layout.
    If dynamic primary box sizes or extra sections are ever needed for compound traps, update the sub-shapes via
    "MutableCompoundShape::ModifyShape/ModifyShapes/AddShape/RemoveShape" (which recalculate its internal child
    AABB tree) and then call "BodyInterface::NotifyShapeChanged" so the body bounds and broadphase AABB tree are
    refreshed; placement-new is not supported for this cached shape.
    */
    TP_COLLIDER_T* createDefaultCompoundTrapCollider(const TrapConfigFromTiled* tpConfigFromTile, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const float halfThickness, const float newConvexRadius, const float newDensity, const Vec3Arg& newPos, const QuatArg& newRot, const EMotionType motionType, const bool isSensor, const ObjectLayer objLayer);

    TR_COLLIDER_T* createDefaultTriggerCollider(const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const float newConvexRadius, const Vec3Arg& newPos, const QuatArg& newRot, BodyInterface* inBodyInterface);

    TR_COLLIDER_T* createDefaultPickableCollider(const uint32_t pType, const float immediateBoxHalfSizeX, const float immediateBoxHalfSizeY, const float newConvexRadius, const Vec3Arg& newPos, const QuatArg& newRot, BodyInterface* inBodyInterface);

    NON_CONTACT_CONSTRAINT_T*  createDefaultNonContactConstraint(const EConstraintType nonContactConstraintType, const EConstraintSubType nonContactConstraintSubType, Body* inBody1, Body* inBody2, JPH::ConstraintSettings* inConstraintSettings);

    inline float lerp(float from, float to, float step) {
        float diff = (to - from);
        if (IsLengthSquaredNearZero(diff * diff)) {
            return to;
        }
        float proposed = from + step;
        if (0 < step && proposed > to) {
            return to;
        }

        if (0 > step && proposed < to) {
            return to;
        }

        return proposed;
    }

    inline bool updatePlayerInputFronts(int inIfdId, int inSingleJoinIndexArrIdx, int inSingleInput) {
        int existingPlayerInputFrontId = playerInputFrontIds[inSingleJoinIndexArrIdx];
        if (inIfdId <= existingPlayerInputFrontId) {
            return false;
        }
        auto it = playerInputFrontIdsSorted.find(existingPlayerInputFrontId);
        if (it != playerInputFrontIdsSorted.end()) {
            playerInputFrontIdsSorted.erase(it);
        }
        playerInputFrontIds[inSingleJoinIndexArrIdx] = inIfdId;
        playerInputFronts[inSingleJoinIndexArrIdx] = inSingleInput;
        playerInputFrontIdsSorted.insert(inIfdId);
        return true;
    }

    inline bool isBulletJustActive(const Bullet* bullet, const BulletConfig* bc, int currRdfId) const {
        // [WARNING] Practically a bullet might propagate for a few render frames before hitting its visually "VertMovingTrapLocalIdUponActive"!
        if (BulletState::Active != bullet->bl_state()) {
            return false;
        }
        int visualBufferRdfCnt = 3;
        return visualBufferRdfCnt >= bullet->frames_in_bl_state();
    }

    bool isBulletAlive(const Bullet* bullet, const BulletConfig* bc, const int currRdfId) const;

    inline bool isTrapAlive(const Trap* trap, int currRdfId) const {
        return !(TrapState::TpDead == trap->trap_state() && globalPrimitiveConsts->dying_frames_to_recover() < trap->frames_in_trap_state());
    }

    inline bool isTrapCollidable(const Trap* trap, const uint32_t tpt, const TrapState trapState) {
        if (globalPrimitiveConsts->tpts().boss_door() == tpt) {
            return TrapState::TpIdle == trapState || TrapState::TpActivated == trapState;
        } else if (globalPrimitiveConsts->tpts().brick() == tpt
            || globalPrimitiveConsts->tpts().powder_bucket() == tpt) {
            return TrapState::TpIdle == trapState;
        } else if (globalPrimitiveConsts->tpts().conveyor_belt() == tpt
            || globalPrimitiveConsts->tpts().spring() == tpt
            || globalPrimitiveConsts->tpts().rigid_toy() == tpt) {
            return true;
        } else {
            return false;
        }
    }

    inline bool isTriggerAlive(const Trigger* trigger, int currRdfId) const {
        return !(TriggerState::TrDead == trigger->state() && globalPrimitiveConsts->dying_frames_to_recover() < trigger->frames_in_state());
    }

    inline bool isPickableAlive(const Pickable* pickable, int currRdfId) const {
        return (PickableState::PIdle == pickable->pk_state() || 0 < pickable->remaining_lifetime_rdf_count());
    }

    inline bool isNpcJustDead(const CharacterDownsync* chd) const {
        return (0 >= chd->hp() && globalPrimitiveConsts->dying_frames_to_recover() == chd->frames_to_recover());
    }

    inline bool isNpcDeadToDisappear(const CharacterDownsync* chd) const {
        return (0 >= chd->hp() && 0 >= chd->frames_to_recover());
    }

    inline bool publishToTrigger(const int currRdfId, uint64_t publishingMask, uint64_t offenderUd, int offenderBulletTeamId, Trigger* nextRdfTrigger, const TriggerConfig& targetTriggerConfig) {
        uint64_t oldRemainingMask = nextRdfTrigger->sub_cycle_mask_to_fulfill();
        uint64_t newRemainingMask = (oldRemainingMask ^ publishingMask);
        nextRdfTrigger->set_sub_cycle_mask_to_fulfill(newRemainingMask);
        if (targetTriggerConfig.mixed_cycle()) {
            nextRdfTrigger->set_main_cycle_mask_to_fulfill(newRemainingMask);
        }
        nextRdfTrigger->set_offender_ud(offenderUd);
        nextRdfTrigger->set_offender_bullet_team_id(offenderBulletTeamId);
        return true;
    }

    inline bool isBattleSettled(const StepResult* stepResult) const {
        for (uint32_t i = 0; i < stepResult->fulfilled_triggers_cnt(); i++) {
            auto& fulfilledTrigger = stepResult->fulfilled_triggers(i);
            if (globalPrimitiveConsts->trts().victory() == fulfilledTrigger.trt()) {
                return true;
            }
        }
        return false;
    }

    /*
    [WARNING] The trigger steps are not assumed to be single-threaded: "mNextRdfFulfilledTriggerCount" is atomic and
    "fulfilled_triggers" is preallocated, so this follows the PREALLOCATED SLOT SPAWNING rule -- an index write into
    the caller's own slot, never "add_fulfilled_triggers()". Past the preallocated capacity the report is dropped
    (with the cursor rolled back) instead of growing the repeated field.
    */
    inline void recordFulfilledTrigger(StepResult* stepResult, const Trigger* currTrigger) {
        const uint32_t slotIdx = mNextRdfFulfilledTriggerCount.fetch_add(1, std::memory_order_relaxed);
        Trigger* slot = mutablePreallocatedSlot(stepResult->mutable_fulfilled_triggers(), slotIdx);
        if (nullptr == slot) {
            reportPreallocationOverflow("FulfilledTrigger");
            --mNextRdfFulfilledTriggerCount;
            return;
        }
        CopyTrigger(currTrigger, slot);
    }
    
    virtual bool allocPhySys() = 0;
    virtual bool deallocPhySys();

    void stringifyPlayerInputsInIfdBuffer(std::ostringstream& oss, int joinIndexArrIdx) {
        if (0 >= ifdBuffer.Cnt) return;
        bool nonEmpty = false;
        for (int ifdId = ifdBuffer.StFrameId; ifdId < ifdBuffer.EdFrameId; ifdId++) {
            auto ifd = ifdBuffer.GetByFrameId(ifdId);
            if (nullptr == ifd) break;
            uint64_t cmd = ifd->input_list(joinIndexArrIdx);
            if (nonEmpty) {
                oss << "; ";
            } else {
                oss << "[";
                nonEmpty = true;
            }
            oss << "{j:" << ifdId << ", si:" << cmd << ", c:" << ifd->confirmed_list() << ", uc:" << ifd->udp_confirmed_list() << "}"; // "si" == "self input"
        }
        if (nonEmpty) {
            oss << "]";
        }
    }

private:
    Vec3 safeDeactiviatedPosition;
    InputFrameDecoded ifDecodedHolder;

public:
    // BaseBattleCollisionFilter
    virtual void FindTrapConfig(const uint32_t trapSpeciesId, const uint32_t trapId, const std::unordered_map<uint32_t, const TrapConfigFromTiled*> inTrapConfigFromTileDict, const TrapConfig*& outTpConfig, const TrapConfigFromTiled*& outTpConfigFromTiled, const google::protobuf::Map<uint32_t, TrapConfig>& trapConfigs) const;

    virtual void FindBulletConfig(const uint32_t skillId, const uint32_t skillHit, const Skill*& outSkill, const BulletConfig*& outBulletConfig, const google::protobuf::Map<uint32_t, Skill>& skillConfigs) const;

    virtual bool shouldCharacterSeeTrap(const uint64_t udLhs, const uint64_t udtLhs, const CharacterDownsync* lhsCurrChd, const uint64_t udRhs, const Body& rhs) const {
        if (!transientUdToCurrTrap.count(udRhs)) return false;
        // [TODO] Check "CharacterConfig", trap visibility could be character-dependent.
        const Trap* currTp = transientUdToCurrTrap.at(udRhs);
        auto tpt = currTp->tpt();
        if (globalPrimitiveConsts->tpts().conveyor_belt() == tpt) {
            return true;
        } else if (globalPrimitiveConsts->tpts().spring() == tpt) {
            return true;
        } else if (globalPrimitiveConsts->tpts().rigid_toy() == tpt) {
            return true;
        } else if (globalPrimitiveConsts->tpts().boss_door() == tpt) {
            return (TrapState::TpIdle == currTp->trap_state() || TrapState::TpActivated == currTp->trap_state());
        } else {
            return false;
        }
    }

    virtual bool canForceCrouching(const uint64_t udLhs, const uint64_t udtLhs, const CharacterDownsync* lhsCurrChd, const uint64_t udRhs) const {
        if (transientSlipJumpableUds.count(udRhs)) {
            return false;
        }
        return true;
    }

    virtual JPH::ValidateResult validateLhsCharacterContact(const CharacterDownsync* lhsCurrChd, const CharacterDownsync* rhsCurrChd) const {
        // [WARNING] This overload is ALSO called by the vision/aiming-ray body filters, so the species-level
        // "CharacterConfig.omit_soft_pushback" must NOT be added here: it would make an always-omit character permanently
        // unseen by NPCs. The static trait is scoped to the physical-contact paths instead ("OnContactValidate" rejects and
        // "OnContactCommon" turns into a sensor); only the transient countdown keeps its historical shared behavior.
        if (0 < lhsCurrChd->frames_to_omit_soft_pushback() || 0 < rhsCurrChd->frames_to_omit_soft_pushback()) {
            return JPH::ValidateResult::RejectContact;
        }
        return JPH::ValidateResult::AcceptContact;
    }

    virtual JPH::ValidateResult validateLhsCharacterContact(const CharacterDownsync* lhsCurrChd, const Bullet* rhsCurrBl) const {
        if (BulletState::Active != rhsCurrBl->bl_state()) {
            return JPH::ValidateResult::RejectContact;
        }

        if (lhsCurrChd->bullet_team_id() == rhsCurrBl->team_id()) {
            if (!rhsCurrBl->for_ally()) {
                return JPH::ValidateResult::RejectContact;
            }
        }

        if (invincibleSet.count(lhsCurrChd->ch_state())) {
            if (!rhsCurrBl->for_ally()) {
                return JPH::ValidateResult::RejectContact;
            }
        }
        return JPH::ValidateResult::AcceptContact;
    }

    virtual JPH::ValidateResult validateLhsCharacterContact(const CharacterDownsync* lhsCurrChd, const Trap* rhsCurrTrap) const {
        const uint32_t tpt = rhsCurrTrap->tpt();
        return JPH::ValidateResult::AcceptContact;
    }

    virtual JPH::ValidateResult validateLhsCharacterContact(const CharacterDownsync* lhsCurrChd, const Trigger* rhsCurrTrigger) const {
        const uint32_t trt = rhsCurrTrigger->trt();
        
        if (
            (globalPrimitiveConsts->trts().by_movement() == trt || globalPrimitiveConsts->trts().by_pattern_f() == trt || TRT_REFLECTING_POOL == trt)
            && 
            (TriggerState::TrReady == rhsCurrTrigger->state() && 0 < rhsCurrTrigger->quota())   
        ) {
            return JPH::ValidateResult::AcceptContact;
        }
        return JPH::ValidateResult::RejectContact;
    }

    virtual JPH::ValidateResult validateLhsCharacterContact(const uint64_t udLhs, const uint64_t udtLhs,
        const AABox* lhsAABB,
        const CharacterDownsync* lhsCurrChd, const CharacterDownsync* lhsNextChd, const uint64_t udRhs, const uint64_t udtRhs, const Body& rhs, const JPH::CollideShapeResult* inCollisionResult = nullptr) const {

        auto* lhsCc = getCc(lhsCurrChd->species_id());
        bool isRegularSlipJumpable = transientSlipJumpableUds.count(udRhs);
        bool isStairsP = transientUdToStairsP.count(udRhs);
        bool isStairsN = transientUdToStairsN.count(udRhs);
        if (isRegularSlipJumpable || isStairsP || isStairsN) {
            int gracePeriodRdfCnt = (isStairsP ? 10*globalPrimitiveConsts->default_slip_jump_grace_period_rdf_cnt() : globalPrimitiveConsts->default_slip_jump_grace_period_rdf_cnt());
            // Check early returns
            if (lhsCc->omit_gravity()) {
                return JPH::ValidateResult::RejectContact;
            } else if (lhsCurrChd->omit_gravity()) {
                return JPH::ValidateResult::RejectContact;
            } else if (CharacterState::InAirIdle1BySlipJump == lhsCurrChd->ch_state() && lhsCurrChd->frames_in_ch_state() < gracePeriodRdfCnt) {
                return JPH::ValidateResult::RejectContact;
            } else if (CharacterState::InAirIdle1BySlipJump == lhsNextChd->ch_state() && lhsNextChd->frames_in_ch_state() <= gracePeriodRdfCnt) {
                return JPH::ValidateResult::RejectContact;
            } else {
                // [REMINDER] When "inJumpStartupOrJustEnded" there's lifting force applied, hence a "RejectContact" returned here has no impact to the regular jumping functionality. 
                if (isRegularSlipJumpable) {
                    /*
                    [REMINDER] "vel_y > 0" alone is NOT a safe "rising through the shelf" test: a character resting on a
                    shelf's end corner keeps the contact normal pointing up into it, and the diagonal normal leaves a small
                    positive "vel_y" every rdf. Rejecting on the velocity alone then dropped the very ground contact it was
                    standing on, once per rdf, which flapped its state between "Walking" and "InAirIdle1NoJump" (every
                    shelf in the shaft climb is authored with "providesSlipJump = true"). A body that is already the
                    character's ground must always keep its contact; the jump-up-through-a-shelf behaviour only needs the
                    rejection while the character is rising past a shelf it is NOT standing on.
                    */
                    if (0 < lhsCurrChd->vel_y() && lhsCurrChd->ground_ud() != udRhs) {
                        return JPH::ValidateResult::RejectContact;
                    }
                } else if (isStairsP) {
                    if (!lhsChdShouldCollideStairsPByChStateAndInputInducedMotion(udLhs, udtLhs, lhsAABB, *lhsCurrChd, udRhs, udtRhs, rhs)) {
/*
#ifndef NDEBUG
                        std::ostringstream oss;
                        oss << "validateLhsCharacterContact/lhsChdShouldCollideStairsPByChStateAndInputInducedMotion returning false for udRhs=" << udRhs << "";
                        Debug::Log(oss.str(), DColor::Orange);
#endif
*/
                        return JPH::ValidateResult::RejectContact;
                    }

                    const AABox& rhsAABB = rhs.GetWorldSpaceBounds();
                    bool lhsRoughlyOnTop = isLhsCharacterRoughlyOnRhsTop(*lhsCurrChd, rhsAABB);
                    if (!lhsRoughlyOnTop && nullptr != inCollisionResult) {
                        if (0 > inCollisionResult->mPenetrationAxis.GetY() && 0 < inCollisionResult->mPenetrationDepth && (lhsCurrChd->y() + 10*phySys->GetPhysicsSettings().mPenetrationSlop > rhsAABB.mMax.GetY())) {
                            lhsRoughlyOnTop = true;
/*
#ifndef NDEBUG
                            std::ostringstream oss;
                            oss << "validateLhsCharacterContact accepting stairsPUdRhs=" << udRhs << " because [lhsChd.y=" << lhsCurrChd->y() << ", penetrationSlop=" << phySys->GetPhysicsSettings().mPenetrationSlop << ", rhsAABB.mMaxY=" << rhsAABB.mMax.GetY() << "], mPenetrationAxis=(" << inCollisionResult->mPenetrationAxis.GetX() << "," << inCollisionResult->mPenetrationAxis.GetY() << "), mPenetrationDepth=" << inCollisionResult->mPenetrationDepth;
#endif
*/
                        }
                    }
                    if (!lhsRoughlyOnTop) {
                        const Vec3& stairsNorm = transientUdToStairsP.at(udRhs);
                        const float stairsVelC = (lhsCurrChd->vel_x() * stairsNorm.GetX() + lhsCurrChd->vel_y() * stairsNorm.GetY() + lhsCurrChd->vel_z() * stairsNorm.GetZ())*globalPrimitiveConsts->estimated_seconds_per_rdf();
                        if (globalPrimitiveConsts->length_eps() < stairsVelC) {
/*
#ifndef NDEBUG
                            std::ostringstream oss;
                            if (nullptr != inCollisionResult) {
                                oss << "validateLhsCharacterContact rejecting stairsPUdRhs=" << udRhs << " because (false == lhsRoughlyOnTop && stairsVelC=" << stairsVelC << "), [lhsChd.y=" << lhsCurrChd->y() << ", penetrationSlop=" << phySys->GetPhysicsSettings().mPenetrationSlop << ", rhsAABB.mMaxY=" << rhsAABB.mMax.GetY() << "], mPenetrationAxis=(" << inCollisionResult->mPenetrationAxis.GetX() << "," << inCollisionResult->mPenetrationAxis.GetY() << "), mPenetrationDepth=" << inCollisionResult->mPenetrationDepth;
                            } else {
                                oss << "validateLhsCharacterContact rejecting stairsPUdRhs=" << udRhs << " because (false == lhsRoughlyOnTop && stairsVelC=" << stairsVelC << "), [lhsChd.y=" << lhsCurrChd->y() << ", penetrationSlop=" << phySys->GetPhysicsSettings().mPenetrationSlop << ", rhsAABB.mMaxY=" << rhsAABB.mMax.GetY() << "]";  
                            }
                            Debug::Log(oss.str(), DColor::Orange);
#endif
*/
                            return JPH::ValidateResult::RejectContact;
/*
#ifndef NDEBUG
                        } else if (udRhs != lhsCurrChd->ground_ud()) {
                            std::ostringstream oss;
                            oss << "validateLhsCharacterContact accepting isStairsP udRhs=" << udRhs << " because (false == lhsRoughlyOnTop && 0 >= stairsVelC), lhsCurrChd->ground_ud=" << lhsCurrChd->ground_ud();
                            Debug::Log(oss.str(), DColor::Orange);
#endif
*/
                        }
                    }
                } else if (isStairsN) {
                    if (!lhsChdShouldCollideStairsNByInputInducedMotion(udLhs, udtLhs, lhsAABB, *lhsCurrChd, udRhs, udtRhs, rhs)) {
                        return JPH::ValidateResult::RejectContact;
                    }
                    const Vec3& stairsNorm = transientUdToStairsN.at(udRhs);
                    const float stairsVelC = (lhsCurrChd->vel_x() * stairsNorm.GetX() + lhsCurrChd->vel_y() * stairsNorm.GetY() + lhsCurrChd->vel_z() * stairsNorm.GetZ())*globalPrimitiveConsts->estimated_seconds_per_rdf();
                    if (globalPrimitiveConsts->length_eps() < stairsVelC) {
                        return JPH::ValidateResult::RejectContact;
                    }
#ifndef NDEBUG
                    /*
                    std::ostringstream oss;
                    oss << "validateLhsCharacterContact accepting isStairsN udRhs=" << udRhs << " because (0 >= stairsVelC), when slipjumping: lhsNextChd->ch_state=" << lhsNextChd->ch_state() << ", lhsCurrChd->ground_ud=" << lhsCurrChd->ground_ud();
                    Debug::Log(oss.str(), DColor::Yellow);
                    */
#endif
                }
            }
        }

        switch (udtRhs) {
        case UDT_PLAYER: {
            if (!transientUdToCurrPlayer.count(udRhs)) {
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrPlayer = transientUdToCurrPlayer.at(udRhs);
            auto& rhsCurrChd = rhsCurrPlayer->chd();
            return validateLhsCharacterContact(lhsCurrChd, &rhsCurrChd);
        }
        case UDT_NPC: {
            if (!transientUdToCurrNpc.count(udRhs)) {
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrNpc = transientUdToCurrNpc.at(udRhs);
            if (globalPrimitiveConsts->terminating_character_id() == rhsCurrNpc->id()) {
                // obsolete
                return JPH::ValidateResult::RejectContact;
            } 
            auto& rhsCurrChd = rhsCurrNpc->chd();
            return validateLhsCharacterContact(lhsCurrChd, &rhsCurrChd);
        }
        case UDT_BL: {
            if (!transientUdToCurrBl.count(udRhs)) {
/*
#ifndef NDEBUG
                std::ostringstream oss;
                auto bulletId = getUDPayload(udRhs);
                oss << "validateLhsCharacterContact/currBl with udRhs=" << udRhs << ", id=" << bulletId << " is NOT FOUND";
                Debug::Log(oss.str(), DColor::Orange);
#endif
*/
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrBl = transientUdToCurrBl.at(udRhs);
            if (globalPrimitiveConsts->terminating_bullet_id() == rhsCurrBl->id()) {
                // obsolete
                return JPH::ValidateResult::RejectContact;
            } 
            return validateLhsCharacterContact(lhsCurrChd, rhsCurrBl);
        }
        case UDT_TRAP: {
            if (!transientUdToCurrTrap.count(udRhs)) {
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrTp = transientUdToCurrTrap.at(udRhs);
            if (globalPrimitiveConsts->terminating_trap_id() == rhsCurrTp->id()) {
                // obsolete
                return JPH::ValidateResult::RejectContact;
            } 
            return validateLhsCharacterContact(lhsCurrChd, rhsCurrTp);
        }
        case UDT_TRIGGER: {
            if (!transientUdToCurrTrigger.count(udRhs)) {
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrTr = transientUdToCurrTrigger.at(udRhs);
            if (globalPrimitiveConsts->terminating_trigger_id() == rhsCurrTr->id()) {
                // obsolete
                return JPH::ValidateResult::RejectContact;
            } 
            // Trigger sensors are player-only interaction volumes: no NPC reaction consumes NPC-trigger contacts, and
            // VisionBodyFilter/VisionRayCastBodyFilter reuse this validator, where an accepted trigger would act as an
            // opaque body and hide the player behind an unconsumed trigger box (e.g. Wolf1 idling at the Ready
            // Reflecting Pool chest). Reject every trigger for non-players so this holds for all trigger types.
            if (UDT_PLAYER != udtLhs) {
                return JPH::ValidateResult::RejectContact;
            }
            return validateLhsCharacterContact(lhsCurrChd, rhsCurrTr);
        }
        case UDT_PICKABLE: {
            if (UDT_PLAYER != udtLhs) {
                return JPH::ValidateResult::RejectContact;
            }
            if (!transientUdToCurrPickable.count(udRhs)) {
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrPk = transientUdToCurrPickable.at(udRhs);
            if (globalPrimitiveConsts->terminating_pickable_id() == rhsCurrPk->id()) {
                // obsolete
                return JPH::ValidateResult::RejectContact;
            }

            if (PickableState::PIdle == rhsCurrPk->pk_state() && globalPrimitiveConsts->default_pickable_startup_frames() < rhsCurrPk->frames_in_pk_state() && 0 < rhsCurrPk->remaining_recur_quota()) {
                return JPH::ValidateResult::AcceptContact;
            }

            return JPH::ValidateResult::RejectContact;
        }
        default:
            return JPH::ValidateResult::AcceptContact;
        }
    }

    virtual bool lhsChdShouldColliderStairsPByPositionRelation(const uint64_t udRhs, const AABox* eoiAABB, const ConvexHullShape* stairsCastedShape, const Mat44& stairsCOMTransform, const Vec3& stairOutwardNorm) const {
        const Vec3& eoiCenter = eoiAABB->GetCenter();
        const Vec3 eoiBottomCenter(eoiCenter.GetX(), eoiAABB->mMin.GetY(), eoiCenter.GetZ());
        const float eoiC = eoiBottomCenter.Dot(stairOutwardNorm);
        const Vec3 stairsP1 = stairsCOMTransform.GetTranslation() + stairsCastedShape->GetPoint(0);
        const Vec3 stairsP2 = stairsCOMTransform.GetTranslation() + stairsCastedShape->GetPoint(1);
        const Vec3 stairsP3 = stairsCOMTransform.GetTranslation() + stairsCastedShape->GetPoint(2);
        const Vec3 stairsP4 = stairsCOMTransform.GetTranslation() + stairsCastedShape->GetPoint(3);
        const float stairsC1 = stairsP1.Dot(stairOutwardNorm), stairsC2 = stairsP2.Dot(stairOutwardNorm), stairsC3 = stairsP3.Dot(stairOutwardNorm), stairsC4 = stairsP4.Dot(stairOutwardNorm);
        const float stairsC = min(min(stairsC1, stairsC2), min(stairsC3, stairsC4));

        if (eoiC >= stairsC) {
/*
#ifndef NDEBUG
            std::ostringstream oss;
            oss << "lhsChdShouldColliderStairsNByPositionRelation returning true for udRhs=" << udRhs << ", eoiC=" << eoiC << ", stairsC=" << stairsC << ", ([stairsC1=" << stairsC1 << "], [stairsC2=" << stairsC2 << "], [stairsC3=" << stairsC3 << "], [stairsC4=" << stairsC4 << "])";
            Debug::Log(oss.str(), DColor::Orange);
#endif
*/

            return true;
        }
/*
#ifndef NDEBUG
        std::ostringstream oss;
        oss << "lhsChdShouldColliderStairsNByPositionRelation returning false for udRhs=" << udRhs << ", eoiC=" << eoiC << ", stairsC=" << stairsC << ", ([stairsC1=" << stairsC1 << "], [stairsC2=" << stairsC2 << "], [stairsC3=" << stairsC3 << "], [stairsC4=" << stairsC4 << "])";
        Debug::Log(oss.str(), DColor::Orange);
#endif
*/
        return false;
    }

    virtual bool lhsChdShouldColliderStairsNByPositionRelation(const AABox* eoiAABB, const BoxShape* stairsCastedShape, const Mat44& stairsCOMTransform, const Vec3& stairOutwardNorm) const {
        const Vec3& eoiCenter = eoiAABB->GetCenter();
        const Vec3 eoiBottomCenter(eoiCenter.GetX(), eoiAABB->mMin.GetY(), eoiCenter.GetZ());

        const Vec3 origBottomLeft(-stairsCastedShape->GetHalfExtent().GetX(), -stairsCastedShape->GetHalfExtent().GetY(), 0);
        const Vec3 origBottomRight(+stairsCastedShape->GetHalfExtent().GetX(), -stairsCastedShape->GetHalfExtent().GetY(), 0);
        const Vec3 origTopLeft(-stairsCastedShape->GetHalfExtent().GetX(), +stairsCastedShape->GetHalfExtent().GetY(), 0);
        const Vec3 origTopRight(+stairsCastedShape->GetHalfExtent().GetX(), +stairsCastedShape->GetHalfExtent().GetY(), 0);

        const Vec3 bottomLeft = stairsCOMTransform * origBottomLeft;
        const Vec3 bottomRight = stairsCOMTransform * origBottomRight;
        const Vec3 topLeft = stairsCOMTransform * origTopLeft;
        const Vec3 topRight = stairsCOMTransform * origTopRight;


        const float eoiC = eoiBottomCenter.Dot(stairOutwardNorm);
        const float stairsC1 = bottomLeft.Dot(stairOutwardNorm), stairsC2 = bottomRight.Dot(stairOutwardNorm), stairsC3 = topLeft.Dot(stairOutwardNorm), stairsC4 = topRight.Dot(stairOutwardNorm);
        const float stairsC = min(min(stairsC1, stairsC2), min(stairsC3, stairsC4));

        if (eoiC >= stairsC) {
            return true;
        }

        return false;
    }

    virtual bool lhsChdShouldColliderSlipJumpableByPositionRelation(const AABox* eoiAABB, const AABox& slipJumpableAABB) const {
        if (eoiAABB->mMin.GetY() >= slipJumpableAABB.mMin.GetY()) {
            return true;
        }
        return false;
    }

    virtual bool lhsChdShouldCollideStairsPByChStateAndInputInducedMotion(const uint64_t udLhs, const uint64_t udtLhs, 
        const AABox* eoiAABB,
        const CharacterDownsync& lhsCurrChd, const uint64_t udRhs, const uint64_t udtRhs, const JPH::Body& rhs) const {
        if (inAirSet.count(lhsCurrChd.ch_state())) {
            return true;
        }

        if (lhsCurrChd.ground_ud() == udRhs) {
            return true;
        }

        const Shape* stairsShape = rhs.GetShape();
        const ConvexHullShape* stairsCastedShape = static_cast<const ConvexHullShape*>(stairsShape);
        const Mat44& stairsCOMTransform = rhs.GetCenterOfMassTransform();
        const Vec3& stairOutwardNorm = transientUdToStairsP.at(udRhs);

        if (lhsChdShouldColliderStairsPByPositionRelation(udRhs, eoiAABB, stairsCastedShape, stairsCOMTransform, stairOutwardNorm)) {
            if (transientUdToInputInducedMotion.count(udLhs)) {
                const InputInducedMotion* inputInducedMotion = transientUdToInputInducedMotion.at(udLhs);

                if (inputInducedMotion->stairsIntended) {
                    return true;
                }
            }
        }

        return false;
    }

    virtual bool lhsChdShouldCollideStairsNByInputInducedMotion(const uint64_t udLhs, const uint64_t udtLhs, 
        const AABox* eoiAABB,
        const CharacterDownsync& lhsCurrChd, const uint64_t udRhs, const uint64_t udtRhs, const JPH::Body& rhs) const {

        if (!transientUdToInputInducedMotion.count(udLhs)) {
            const Shape* stairsShape = rhs.GetShape();
            const BoxShape* stairsCastedShape = static_cast<const BoxShape*>(stairsShape);
            const Mat44& stairsCOMTransform = rhs.GetCenterOfMassTransform();
            const Vec3& stairOutwardNorm = transientUdToStairsN.at(udRhs);
            if (lhsChdShouldColliderStairsNByPositionRelation(eoiAABB, stairsCastedShape, stairsCOMTransform, stairOutwardNorm)) {
                return true;
            }
        }

        const InputInducedMotion* inputInducedMotion = transientUdToInputInducedMotion.at(udLhs);
        if (!inputInducedMotion->stairsIntended) {
            const Shape* stairsShape = rhs.GetShape();
            const BoxShape* stairsCastedShape = static_cast<const BoxShape*>(stairsShape);
            const Mat44& stairsCOMTransform = rhs.GetCenterOfMassTransform();
            const Vec3& stairOutwardNorm = transientUdToStairsN.at(udRhs);
            if (lhsChdShouldColliderStairsNByPositionRelation(eoiAABB, stairsCastedShape, stairsCOMTransform, stairOutwardNorm)) {
                return true;
            }
        }

        return false;
    }

    virtual JPH::ValidateResult validateLhsCharacterContact(const uint64_t udLhs, const uint64_t udtLhs,
        const JPH::Body& lhs, // the "Character"
        const uint64_t udRhs, const uint64_t udtRhs, const JPH::Body& rhs, const JPH::CollideShapeResult* inCollisionResult) const {
        switch (udtLhs) {
            case UDT_PLAYER: {
                const AABox& lhsAABB = lhs.GetWorldSpaceBounds();
                auto lhsCurrPlayer = transientUdToCurrPlayer.at(udLhs);
                auto& lhsCurrChd = lhsCurrPlayer->chd();
                auto lhsNextPlayer = transientUdToNextPlayer.at(udLhs);
                auto& lhsNextChd = lhsNextPlayer->chd();
                return validateLhsCharacterContact(udLhs, udtLhs, &lhsAABB, &lhsCurrChd, &lhsNextChd, udRhs, udtRhs, rhs, inCollisionResult);
            }
            case UDT_NPC: {
                const AABox& lhsAABB = lhs.GetWorldSpaceBounds();
                auto lhsCurrNpc = transientUdToCurrNpc.at(udLhs);
                auto& lhsCurrChd = lhsCurrNpc->chd();
                auto lhsNextNpc = transientUdToNextNpc.at(udLhs);
                auto& lhsNextChd = lhsNextNpc->chd();
                return validateLhsCharacterContact(udLhs, udtLhs, &lhsAABB, &lhsCurrChd, &lhsNextChd, udRhs, udtRhs, rhs, inCollisionResult);
            }
            default:
                return JPH::ValidateResult::AcceptContact;
        }
    }

    JPH::ValidateResult validateLhsCharacterContactWithCurrChd(const uint64_t udLhs, const uint64_t udtLhs,
        const JPH::Body& lhs, // the "Character"
        const CharacterDownsync* lhsCurrChd,
        const uint64_t udRhs, const uint64_t udtRhs, const JPH::Body& rhs, const JPH::CollideShapeResult* inCollisionResult) const {
        switch (udtLhs) {
            case UDT_PLAYER: {
                const AABox& lhsAABB = lhs.GetWorldSpaceBounds();
                auto lhsNextPlayer = transientUdToNextPlayer.at(udLhs);
                auto& lhsNextChd = lhsNextPlayer->chd();
                return validateLhsCharacterContact(udLhs, udtLhs, &lhsAABB, lhsCurrChd, &lhsNextChd, udRhs, udtRhs, rhs, inCollisionResult);
            }
            case UDT_NPC: {
                const AABox& lhsAABB = lhs.GetWorldSpaceBounds();
                auto lhsNextNpc = transientUdToNextNpc.at(udLhs);
                auto& lhsNextChd = lhsNextNpc->chd();
                return validateLhsCharacterContact(udLhs, udtLhs, &lhsAABB, lhsCurrChd, &lhsNextChd, udRhs, udtRhs, rhs, inCollisionResult);
            }
            default:
                return JPH::ValidateResult::AcceptContact;
        }
    }

    virtual JPH::ValidateResult validateLhsCharacterAimingRayContact(const uint64_t udtLhs, const CharacterDownsync* lhsCurrChd, const CharacterDownsync* lhsNextChd, const uint64_t udRhs, const uint64_t udtRhs, const Body& rhs) const {
        if (transientSlipJumpableUds.count(udRhs)) {
            // [REMINDER] Intentionally NOT including "transientUdToStairsP" or "transientUdToStairsN" here, because they usually look impenetrable.
            return JPH::ValidateResult::RejectContact;
        }

        if (nullptr != lhsCurrChd) {
            if (UDT_PLAYER == udtRhs && transientUdToCurrPlayer.count(udRhs)) {
                if (lhsCurrChd->bullet_team_id() == transientUdToCurrPlayer.at(udRhs)->chd().bullet_team_id()) {
                    return JPH::ValidateResult::RejectContact;
                }
            } else if (UDT_NPC == udtRhs && transientUdToCurrNpc.count(udRhs)) {
                if (lhsCurrChd->bullet_team_id() == transientUdToCurrNpc.at(udRhs)->chd().bullet_team_id()) {
                    return JPH::ValidateResult::RejectContact;
                }
            }
        }

        switch (udtRhs) {
        case UDT_PLAYER: {
            if (!transientUdToCurrPlayer.count(udRhs)) {
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrPlayer = transientUdToCurrPlayer.at(udRhs);
            auto& rhsCurrChd = rhsCurrPlayer->chd();
            return validateLhsCharacterContact(lhsCurrChd, &rhsCurrChd);
        }
        case UDT_NPC: {
            if (!transientUdToCurrNpc.count(udRhs)) {
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrNpc = transientUdToCurrNpc.at(udRhs);
            if (globalPrimitiveConsts->terminating_character_id() == rhsCurrNpc->id()) {
                // obsolete
                return JPH::ValidateResult::RejectContact;
            } 
            auto& rhsCurrChd = rhsCurrNpc->chd();
            return validateLhsCharacterContact(lhsCurrChd, &rhsCurrChd);
        }
        case UDT_BL: {
            if (!transientUdToCurrBl.count(udRhs)) {
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrBl = transientUdToCurrBl.at(udRhs);
            if (globalPrimitiveConsts->terminating_bullet_id() == rhsCurrBl->id()) {
                // obsolete
                return JPH::ValidateResult::RejectContact;
            } 
            return validateLhsCharacterContact(lhsCurrChd, rhsCurrBl);
        }
        case UDT_TRAP: {
            if (!transientUdToCurrTrap.count(udRhs)) {
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrTp = transientUdToCurrTrap.at(udRhs);
            if (globalPrimitiveConsts->terminating_trap_id() == rhsCurrTp->id()) {
                // obsolete
                return JPH::ValidateResult::RejectContact;
            } 
            return validateLhsCharacterContact(lhsCurrChd, rhsCurrTp);
        }
        case UDT_TRIGGER: {
            if (!transientUdToCurrTrigger.count(udRhs)) {
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrTr = transientUdToCurrTrigger.at(udRhs);
            if (globalPrimitiveConsts->terminating_trigger_id() == rhsCurrTr->id()) {
                // obsolete
                return JPH::ValidateResult::RejectContact;
            } 
            if (globalPrimitiveConsts->trts().by_attack() == rhsCurrTr->trt() && TriggerState::TrReady == rhsCurrTr->state() && 0 < rhsCurrTr->quota()) {
                return JPH::ValidateResult::AcceptContact;
            }
            return JPH::ValidateResult::RejectContact;
        }
        case UDT_PICKABLE:
            return JPH::ValidateResult::RejectContact;
        default:
            return JPH::ValidateResult::AcceptContact;
        }
    }

    virtual JPH::ValidateResult validateLhsBulletContact(const Bullet* lhsCurrBl, const uint64_t udRhs, const uint64_t udtRhs, const Body& rhs) const {
        if (transientSlipJumpableUds.count(udRhs)) {
            const Skill* lhsSkill = nullptr;
            const BulletConfig* lhsBlConfig = nullptr;
            if (0 < lhsCurrBl->active_skill_hit()) {
                FindBulletConfig(lhsCurrBl->skill_id(), lhsCurrBl->active_skill_hit(), lhsSkill, lhsBlConfig, globalConfigConsts->skill_configs());
            }
            if (nullptr != lhsBlConfig && lhsBlConfig->ignore_slip_jumpable_platforms()) {
                return JPH::ValidateResult::RejectContact;
            }
        }

        switch (udtRhs) {
        case UDT_PLAYER: {
            auto rhsCurrPlayer = transientUdToCurrPlayer.at(udRhs);
            auto& rhsCurrChd = rhsCurrPlayer->chd();
            if (lhsCurrBl->team_id() == rhsCurrChd.bullet_team_id()) {
                return JPH::ValidateResult::RejectContact;
            }
            if (invincibleSet.count(rhsCurrChd.ch_state())) {
                return JPH::ValidateResult::RejectContact;
            }
            return JPH::ValidateResult::AcceptContact;
        }
        case UDT_NPC: {
            auto rhsCurrNpc = transientUdToCurrNpc.at(udRhs);
            auto& rhsCurrChd = rhsCurrNpc->chd();
            if (lhsCurrBl->team_id() == rhsCurrChd.bullet_team_id()) {
                return JPH::ValidateResult::RejectContact;
            }
            if (invincibleSet.count(rhsCurrChd.ch_state())) {
                return JPH::ValidateResult::RejectContact;
            }
            return JPH::ValidateResult::AcceptContact;

        }
        case UDT_BL: {
            const Bullet* rhsCurrBl = transientUdToCurrBl.at(udRhs);
            if (lhsCurrBl->team_id() == rhsCurrBl->team_id()) {
                return JPH::ValidateResult::RejectContact;
            }
            if (BulletState::Active != lhsCurrBl->bl_state()) {
                return JPH::ValidateResult::RejectContact;
            }

            if (BulletState::Active != rhsCurrBl->bl_state()) {
                return JPH::ValidateResult::RejectContact;
            }
            return JPH::ValidateResult::AcceptContact;
        }
        case UDT_TRIGGER: {
            if (!transientUdToCurrTrigger.count(udRhs)) {
                return JPH::ValidateResult::RejectContact;
            }
            auto rhsCurrTr = transientUdToCurrTrigger.at(udRhs);
            if (globalPrimitiveConsts->terminating_trigger_id() == rhsCurrTr->id()) {
                // obsolete
                return JPH::ValidateResult::RejectContact;
            }
            if (globalPrimitiveConsts->trts().by_attack() == rhsCurrTr->trt() && TriggerState::TrReady == rhsCurrTr->state() && 0 < rhsCurrTr->quota()) {
                return JPH::ValidateResult::AcceptContact;
            }
            return JPH::ValidateResult::RejectContact;
        }
        case UDT_PICKABLE: {
            return JPH::ValidateResult::RejectContact;
        }
        case UDT_TRAP:
        case UDT_OBSTACLE:
            if (globalPrimitiveConsts->terrain_spike_skill_id() == lhsCurrBl->skill_id()) {
                return JPH::ValidateResult::RejectContact;
            }
            return JPH::ValidateResult::AcceptContact;
        default:
            return JPH::ValidateResult::AcceptContact;
        }
    }

    virtual JPH::ValidateResult validateLhsBulletContact(const uint64_t udLhs,
        const JPH::Body& lhs, // the "Bullet"
        const uint64_t udRhs, const uint64_t udtRhs, const JPH::Body& rhs) const {
        const Bullet* lhsCurrBl = transientUdToCurrBl.at(udLhs);
        return validateLhsBulletContact(lhsCurrBl, udRhs, udtRhs, rhs);
    }

    virtual RVec3 getColliderPositionByUd(const uint64_t ud, const BodyInterface* bi) const {
        if (transientUdToChCollider.count(ud)) {
            CH_COLLIDER_T* chCollider = transientUdToChCollider.at(ud);
            return chCollider->GetPosition();
        }

        if (!transientUdToBodyID.count(ud)) {
            return Vec3::sNaN();
        }

        const BodyID* bodyID = transientUdToBodyID.at(ud); 
        if (nullptr == bodyID || bodyID->IsInvalid()) {
            return Vec3::sNaN();
        }

        return bi->GetPosition(*bodyID);
    }

    /*
    [TEST-ONLY] Returns the shape of the COLLIDER CACHED for "speciesId" (i.e. after "batchRemoveFromPhySysAndCache"
    put it back to the pool), or nullptr when the species has never been instantiated. Used by the CppTests to
    assert that a multipart species really builds a compound with the expected sub-shape tags. Not used by the engine.
    */
    const Shape* getCachedChShapeBySpecies(const uint32_t speciesId) const {
        CH_CACHE_KEY_T key(speciesId);
        auto it = cachedChColliders.find(key);
        if (it == cachedChColliders.end() || it->second.empty()) {
            return nullptr;
        }
        return it->second.back()->GetShape();
    }

public:
    /*
    Resolves what a dying NPC drops, or "pkts().none()" when it drops nothing.

    The effective table is chosen at DEATH time, narrowest first: the character's battle-scope override
    ("CharacterBattleSpecificConfig.drop_options_override"), then the level's per-species override
    ("BattleSpecificConfig.per_species_drop_options_override"), then "CharacterConfig.drop_options". Selection
    inside the table is a weighted draw keyed on AGREED inputs only -- "currRdfId" (the frame it dies in) and
    "ud" (derived from its npc id) -- so no per-NPC state has to be carried across frames or copied by
    "CopyNpcChd", and no peer needs a second source of truth.

    Tables are built once per battle by "ensureResolvedDropOptions", which is called from "ResetStartRdf" and at
    the top of "CalcSingleStep"; every later call is a flag check. They are dropped in "Clear()" so a reused
    battle re-resolves them against the next level's config.
    */
    uint32_t calcDeterministicExhaustedDropPkt(const uint64_t ud, const uint32_t speciesId, const int currRdfId);
    void ensureResolvedDropOptions();
    const ResolvedDropTable* findResolvedDropTable(const uint64_t ud, const uint32_t speciesId) const;
    static uint32_t pickDropOptionIdx(const ResolvedDropTable& table, const uint64_t h);

    // #JPH::ContactListener
    /*
    [WARNING] For rollback-netcode implementation, only "OnContactAdded" and "OnContactPersisted" are to be concerned with, MOREOVER there's NO NEED to clear "contact cache" upon each "Step".

    In a Jolt PhysicsSystem, all EMotionType pairs will trigger "OnContactAdded" or "OnContactPersisted" when they come into contact geometrically (e.g. Kinematic v.s. Kinematic, Kinematic v.s. Static), but NOT ALL EMotionType pairs will create "ContactConstraint" instances (e.g. Kinematic v.s. Kinematic, Kinematic v.s. Static, see https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/ContactConstraintManager.cpp#L1108).

    Moreover, Jolt calls "OnContactAdded" and "OnContactPersisted" in a multi-threaded manner, so the codes of "OnContactCommon" MUST BE thread-safe. How does Jolt keep itself thread-safe for the complicated collision detection and constraint solver? Take "ContactConstraintManager" as an example,
    
    - by calling "PhysicsSystem::JobFindCollisions", it only appends newly discovered constraints, making use of counter "ContactConstraintManager.mNumConstraints"(https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/ContactConstraintManager.h#L515) to guarantee thread-safety of the constraint collection "ContactConstraintManager.mConstraints"(https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/ContactConstraintManager.cpp#L1126) -- a similar technique like that of "<proj-root>/JoltBindings/joltc/RingBufferMt";
    
    - by calling of "PhysicsSystem::JobSolvePositionConstraints" (https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/PhysicsSystem.cpp#L503, kindly note that "inCollisionSteps" of each "PhysicsSystem::Update" is always 1 in my current implementation of rollback-chasing), it only fetches "next island", making use of counter "PhysicsUpdateContext.mSolvePositionConstraintsNextIsland"(https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/PhysicsUpdateContext.h#L93) to guarantee thread-safety of the island collection "IslandBuilder::mIslandsSorted"(https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/IslandBuilder.cpp#L408).

    However, there's a "determinism caveat" associated with the aforementioned "PhysicsSystem::JobFindCollisions" and "PhysicsSystem::JobSolvePositionConstraints" -- as the appending and consuming of "ContactConstraintManager.mConstraints" and "IslandBuilder::mIslandsSorted" are randomized by multi-threading, you will execute "[AxisConstraintPart::SolvePositionConstraintWithMassOverride](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/ConstraintPart/AxisConstraintPart.h#L605) -> [Body::Add/SubPositionStep](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Body/Body.h#L342)" in a random order (i.e. whether "IslandBuilder::mIslandsSorted" is sorted or not doesn't matter, the randomness comes from multi-threading intrinsically) -- hence the solved positions & velocities would NOT be perfectly deterministic due to the lack of associativity in floating number calculations.     
    */

    /*
    On the other hand, it's INTENTIONALLY AVOIDED to call "CharacterContactPushbackCollector" within "OnContactCommon" -- take "Character" as an example,  
    - during BroadPhase multi-threading, a same "Character" might enter "OnContactCommon" from different threads concurrently, if we'd like to manage "CharacterContactPushbackCollector.mGroundBestDot" in a thread-safe manner, the same "do { ...... compare_exchange_weak(...) ...... } while(0 < retryCnt)" trick in "RingBufferMt::DryPut/Pop/PopTail" can be used; 
    - HOWEVER it's NOT worth such hassle! It's much simpler to handle "same-(character/bullet/trap)-NarrowPhase-in-same-thread" in later traversal (i.e. to call "PostSimulationWithCollector -> CharacterContactPushbackCollector") -- by ONLY making use of BroadPhase multi-threading to solve constraints (including "regular NonContactConstraint" and "ContactConstraint") we balance both efficiency and simplicity.  
    */
    virtual void OnContactCommon(const JPH::Body& inBody1,
        const JPH::Body& inBody2,
        const JPH::ContactManifold& inManifold,
        JPH::ContactSettings& ioSettings) {

        uint64_t ud1 = inBody1.GetUserData();
        uint64_t ud2 = inBody2.GetUserData();

        uint64_t udt1 = getUDT(ud1);
        uint64_t udt2 = getUDT(ud2);

        if (transientCollisionHolderApplicableUdtPairs.count({ udt1, udt2 })) {
            if (transientUdToCollisionUdHolder.count(ud1)) {
                CollisionUdHolder_ThreadSafe* udHolder = transientUdToCollisionUdHolder.at(ud1);
                udHolder->Add_ThreadSafe(ud2, inManifold.mRelativeContactPointsOn1, inManifold.mWorldSpaceNormal, inBody2.GetID(), inManifold.mSubShapeID2, inManifold.mSubShapeID1, inManifold.mPenetrationDepth);
            }

            if (transientUdToCollisionUdHolder.count(ud2)) {
                CollisionUdHolder_ThreadSafe* udHolder = transientUdToCollisionUdHolder.at(ud2);
                udHolder->Add_ThreadSafe(ud1, inManifold.mRelativeContactPointsOn2, -inManifold.mWorldSpaceNormal, inBody1.GetID(), inManifold.mSubShapeID1, inManifold.mSubShapeID2, inManifold.mPenetrationDepth);
            }
        }

        float pseudoKinematicFactor1 = 0.f;
        float pseudoKinematicFactor2 = 0.f;
        const CharacterConfig* cc1 = nullptr;
        const CharacterConfig* cc2 = nullptr;
        bool bothDynamic = inBody1.IsDynamic() && inBody2.IsDynamic();

        if (UDT_TRAP == udt1) {
            uint32_t trapId = getUDPayload(ud1);
            if (trapConfigFromTileDict.count(trapId)) {
                const TrapConfigFromTiled* trapConfigFromTiled = trapConfigFromTileDict.at(trapId);
                if (globalPrimitiveConsts->tpts().conveyor_belt() == trapConfigFromTiled->tpt()) {
                    const AABox& trapAABB = inBody1.GetWorldSpaceBounds();
                    const AABox& rhsAABB = inBody2.GetWorldSpaceBounds();
                    bool isConveyorBelow = (trapAABB.mMax.GetY() < rhsAABB.mMax.GetY());
                    Vec3 conveyorInitVel(trapConfigFromTiled->init_linear_vel_x(), trapConfigFromTiled->init_linear_vel_y(), trapConfigFromTiled->init_linear_vel_z());
                    Vec3 body1LinearSurfaceVel = inBody1.GetRotation() * (isConveyorBelow ? conveyorInitVel : -conveyorInitVel);
                    Vec3 body2LinearSurfaceVel = inBody2.GetLinearVelocity();
                    ioSettings.mRelativeLinearSurfaceVelocity = (body2LinearSurfaceVel - body1LinearSurfaceVel);
                } else if (globalPrimitiveConsts->tpts().spring() == trapConfigFromTiled->tpt()) {
                    if (UDT_PLAYER == udt2 || UDT_NPC == udt2) {
                        //ioSettings.mCombinedFriction = 0.0f;
                        //ioSettings.mCombinedRestitution = 1.0f;
                    }
                }

                auto& trapConfigs = globalConfigConsts->trap_configs();
                if (bothDynamic && trapConfigs.count(trapConfigFromTiled->tpt())) {
                    const TrapConfig& tpConfig = trapConfigs.at(trapConfigFromTiled->tpt());
                    pseudoKinematicFactor1 = tpConfig.pseudo_kinematic_factor();
                }
            }
        } else if (UDT_PLAYER == udt1 || UDT_NPC == udt1) {
            const CharacterDownsync* currChd = immutableCurrChdPtrFromUd(udt1, ud1);
            if (bothDynamic && nullptr != currChd) {
                cc1 = getCc(currChd->species_id());
                pseudoKinematicFactor1 = cc1->pseudo_kinematic_factor();
            }
        }

        if (UDT_TRAP == udt2) {
            uint32_t trapId = getUDPayload(ud2);
            if (trapConfigFromTileDict.count(trapId)) {
                const TrapConfigFromTiled* trapConfigFromTiled = trapConfigFromTileDict.at(trapId);
                if (globalPrimitiveConsts->tpts().conveyor_belt() == trapConfigFromTiled->tpt()) {
                    const AABox& lhsAABB = inBody1.GetWorldSpaceBounds();
                    const AABox& trapAABB = inBody2.GetWorldSpaceBounds();
                    bool isConveyorBelow = (trapAABB.mMax.GetY() < lhsAABB.mMax.GetY());
                    Vec3 conveyorInitVel(trapConfigFromTiled->init_linear_vel_x(), trapConfigFromTiled->init_linear_vel_y(), trapConfigFromTiled->init_linear_vel_z());
                    Vec3 body1LinearSurfaceVel = inBody1.GetLinearVelocity();
                    Vec3 body2LinearSurfaceVel = inBody2.GetRotation() * (isConveyorBelow ? conveyorInitVel : -conveyorInitVel);
                    ioSettings.mRelativeLinearSurfaceVelocity = body2LinearSurfaceVel - body1LinearSurfaceVel;
                } else if (globalPrimitiveConsts->tpts().spring() == trapConfigFromTiled->tpt()) {
                    if (UDT_PLAYER == udt1 || UDT_NPC == udt1) {
                        //ioSettings.mCombinedFriction = 0.0f;
                        //ioSettings.mCombinedRestitution = 1.0f;
                    }
                } 

                auto& trapConfigs = globalConfigConsts->trap_configs();
                if (bothDynamic && trapConfigs.count(trapConfigFromTiled->tpt())) {
                    const TrapConfig& tpConfig = trapConfigs.at(trapConfigFromTiled->tpt());
                    pseudoKinematicFactor2 = tpConfig.pseudo_kinematic_factor();
                }
            }
        } else if (UDT_PLAYER == udt2 || UDT_NPC == udt2) {
            const CharacterDownsync* currChd = immutableCurrChdPtrFromUd(udt2, ud2);
            if (bothDynamic && nullptr != currChd) {
                cc2 = getCc(currChd->species_id());
                pseudoKinematicFactor2 = cc2->pseudo_kinematic_factor();
            }
        }
        
        if (bothDynamic && UDT_OBSTACLE == udt1 && UDT_OBSTACLE != udt2) {
            pseudoKinematicFactor1 = 1.f;
            pseudoKinematicFactor2 = 0.f;
        }
            
        if (bothDynamic && UDT_OBSTACLE != udt1 && UDT_OBSTACLE == udt2) {
            pseudoKinematicFactor1 = 0.f;
            pseudoKinematicFactor2 = 1.f;
        }

        if (
            (UDT_PLAYER == udt1 || UDT_NPC == udt1)
            &&
            (UDT_PLAYER == udt2 || UDT_NPC == udt2)
        ) {
            const CharacterDownsync* lhsCurrChd = immutableCurrChdPtrFromUd(udt1, ud1);
            const CharacterDownsync* rhsCurrChd = immutableCurrChdPtrFromUd(udt2, ud2);
            if (nullptr != lhsCurrChd && nullptr != rhsCurrChd) {
                if (lhsCurrChd->bullet_team_id() == rhsCurrChd->bullet_team_id()) {
                    // [WARNING] Merely setting "ioSettings.mInvMassScale1 = ioSettings.mInvMassScale2 = 0.0f" would NOT ignore `non-penetration constraint` resolving of `ContactManager`.
                    ioSettings.mIsSensor = true;
                }
                if (invincibleSet.count(lhsCurrChd->ch_state()) || invincibleSet.count(rhsCurrChd->ch_state())) {
                    ioSettings.mIsSensor = true;
                }
                // "omit_soft_pushback" is the unconditional species trait; the countdown is the temporary dodge/melee window.
                if (0 < lhsCurrChd->frames_to_omit_soft_pushback() || (nullptr != cc1 && cc1->omit_soft_pushback())
                    || 0 < rhsCurrChd->frames_to_omit_soft_pushback() || (nullptr != cc2 && cc2->omit_soft_pushback())) {
                    ioSettings.mIsSensor = true;
                }
                if (lhsCurrChd->ground_ud() == ud2 || rhsCurrChd->ground_ud() == ud1) {
                    // [REMINDER] In this case, we want the "character stepping on character" situation to end asap.
                    ioSettings.mCombinedFriction = 0.05f;
                }
            }
        }
        
        {
            const bool shieldIsLeft = (UDT_PLAYER_SHIELDBOX == udt1 || UDT_NPC_SHIELDBOX == udt1);
            const bool shieldIsRight = (UDT_PLAYER_SHIELDBOX == udt2 || UDT_NPC_SHIELDBOX == udt2);
            if (shieldIsLeft != shieldIsRight) {
                const uint64_t shieldUd = (shieldIsLeft ? ud1 : ud2);
                const uint64_t peerUd = (shieldIsLeft ? ud2 : ud1);
                const uint64_t peerUdt = (shieldIsLeft ? udt2 : udt1);
                if (UDT_BL != peerUdt) {
                    bool servesAsGroundOrWall = false;
                    if (UDT_PLAYER == peerUdt || UDT_NPC == peerUdt) {
                        const CharacterDownsync* peerChd = immutableCurrChdPtrFromUd(peerUdt, peerUd);
                        if (nullptr != peerChd && (peerChd->ground_ud() == shieldUd || peerChd->wall_ud() == shieldUd)) {
                            servesAsGroundOrWall = true;
                        }
                    }
                    if (!servesAsGroundOrWall) {
                        ioSettings.mIsSensor = true;
                    }
                }
            }
        }

        if (bothDynamic && (0.f != pseudoKinematicFactor1 || 0.f != pseudoKinematicFactor2)) {
            const float invMassScale1 = max(0.f, 1.f - pseudoKinematicFactor1);
            const float invMassScale2 = max(0.f, 1.f - pseudoKinematicFactor2);
            ioSettings.mInvMassScale1 = invMassScale1;
            ioSettings.mInvMassScale2 = invMassScale2;
            // ContactSettings scales inverse mass and inverse inertia separately; keep them
            // together so a pseudo-kinematic body is not torqued by the contact either.
            ioSettings.mInvInertiaScale1 = invMassScale1;
            ioSettings.mInvInertiaScale2 = invMassScale2;
        }

        // Others are intentionally left blank by the time of writing.
    }

    virtual void OnContactAdded(
        const JPH::Body& inBody1,
        const JPH::Body& inBody2,
        const JPH::ContactManifold& inManifold,
        JPH::ContactSettings& ioSettings) override {
        OnContactCommon(inBody1, inBody2, inManifold, ioSettings);
    }

    // Called whenever a contact point is being persisted (i.e., it already existed in the previous frame).
    virtual void OnContactPersisted(
        const JPH::Body& inBody1,
        const JPH::Body& inBody2,
        const JPH::ContactManifold& inManifold,
        JPH::ContactSettings& ioSettings) override {
        OnContactCommon(inBody1, inBody2, inManifold, ioSettings);
    }

    bool partNeverBlocksCharacters(const CharacterDownsync* chd, const Shape* shape, const uint32_t partIdx) const {
        if (nullptr == chd || nullptr == shape || EShapeType::Compound != shape->GetType()) {
            return false;
        }
        const CharacterConfig* cc = getCc(chd->species_id());
        if (nullptr == cc || partIdx >= static_cast<uint32_t>(cc->parts_size())) {
            return false;
        }
        return !partServesAsGroundOrWall(cc->parts(partIdx));
    }

    // Called to validate if a contact should be allowed.
    virtual JPH::ValidateResult OnContactValidate(
        const JPH::Body& inBody1,
        const JPH::Body& inBody2,
        JPH::RVec3Arg inBaseOffset,
        const JPH::CollideShapeResult& inCollisionResult) override {
        /*
        [TODO]

        Better override "JPH::PhysicsSystem" to take "BaseBattle" instance as a member for earlier access to "transientUdToXxx" in "JPH::PhysicsSystem.mSimCollideBodyVsBody" (i.e. before any ShapeVsShape calculation).
        */
        uint64_t ud1 = inBody1.GetUserData();
        uint64_t ud2 = inBody2.GetUserData();

        uint64_t udt1 = getUDT(ud1);
        uint64_t udt2 = getUDT(ud2);

        if ((UDT_TRAP == udt1 && transientTrapPassableObstacleUds.count(ud2))
            || (UDT_TRAP == udt2 && transientTrapPassableObstacleUds.count(ud1))) {
            return JPH::ValidateResult::RejectContact;
        }

        const JPH::Body* lhs = &inBody1;
        const JPH::Body* rhs = &inBody2;
        /*
        [REMINDER]

        It's thread-safe to read from "transientUdToXxx" in "OnContactValidate" due to synchronization provided by [prePhysicsUpdateMTBarrier](https://github.com/genxium/JoltDLLMU/blob/55f1ff9b6fc16299b5680543e4de5d0723a03f28/JoltBindings/joltc/BaseBattle.cpp#L982). 

        */
        if (transientUdToConstraintHelperBodyID.count(ud2) && inBody2.IsSensor()) return JPH::ValidateResult::RejectContact;
        if (transientUdToConstraintHelperBodyID.count(ud1) && inBody1.IsSensor()) return JPH::ValidateResult::RejectContact;

        {
            const bool shieldIsLeft = (UDT_PLAYER_SHIELDBOX == udt1 || UDT_NPC_SHIELDBOX == udt1);
            const bool shieldIsRight = (UDT_PLAYER_SHIELDBOX == udt2 || UDT_NPC_SHIELDBOX == udt2);
            if (shieldIsLeft != shieldIsRight) {
                const uint64_t shieldUd = (shieldIsLeft ? ud1 : ud2);
                const uint64_t peerUd = (shieldIsLeft ? ud2 : ud1);
                const uint64_t peerUdt = (shieldIsLeft ? udt2 : udt1);
                if (UDT_BL != peerUdt) {
                    bool servesAsGroundOrWall = false;
                    if (UDT_PLAYER == peerUdt || UDT_NPC == peerUdt) {
                        const CharacterDownsync* peerChd = immutableCurrChdPtrFromUd(peerUdt, peerUd);
                        if (nullptr != peerChd && (peerChd->ground_ud() == shieldUd || peerChd->wall_ud() == shieldUd)) {
                            servesAsGroundOrWall = true;
                        }
                    }
                    if (!servesAsGroundOrWall) {
                        return JPH::ValidateResult::RejectContact;
                    }
                }
            }
        }

        bool origUdt1IsCharacter = (UDT_PLAYER == udt1 || UDT_NPC == udt1);
        bool needCharacterSwap = (UDT_PLAYER == udt2 || UDT_NPC == udt2) && !origUdt1IsCharacter;
        bool needBulletSwap = !needCharacterSwap && !origUdt1IsCharacter && (UDT_BL == udt2) && (UDT_BL != udt1);
        if (
            needCharacterSwap || needBulletSwap
        ) {
            std::swap(udt1, udt2);
            std::swap(ud1, ud2);
            lhs = &inBody2;
            rhs = &inBody1;
        }

        bool lhsIsCharacter = (UDT_PLAYER == udt1 || UDT_NPC == udt1);

        if (transientSlipJumpableUds.count(ud2)) {
            // Check early returns
            const AABox* eoiAABB = &(lhs->GetWorldSpaceBounds()); // "eoi" = "Entity Of Interest" 
            const AABox& slipJumpableAABB = rhs->GetWorldSpaceBounds(); 
            if (!lhsChdShouldColliderSlipJumpableByPositionRelation(eoiAABB, slipJumpableAABB)) {
                return JPH::ValidateResult::RejectContact;
            }
        } else if (transientUdToStairsP.count(ud2)) {
            // Check early returns
            if (!transientUdToCurrPlayer.count(ud1) && !transientUdToCurrNpc.count(ud1) && !transientUdToCurrPickable.count(ud1)) {
                // [WARNING] NOT every type of entity can collider with "P-type stair"
                return JPH::ValidateResult::RejectContact;    
            }

            if (!lhsIsCharacter) {
                const AABox* eoiAABB = &(lhs->GetWorldSpaceBounds());
                const Shape* stairsShape = rhs->GetShape();
                const ConvexHullShape* stairsCastedShape = static_cast<const ConvexHullShape*>(stairsShape);
                const Mat44& stairsCOMTransform = rhs->GetCenterOfMassTransform();
                const Vec3& stairOutwardNorm = transientUdToStairsP.at(ud2);
                if (!lhsChdShouldColliderStairsPByPositionRelation(ud2, eoiAABB, stairsCastedShape, stairsCOMTransform, stairOutwardNorm)) {
                    return JPH::ValidateResult::RejectContact;
                }
            }
        } else if (transientUdToStairsN.count(ud2)) {
            // Check early returns
            if (!lhsIsCharacter) {
                const AABox* eoiAABB = &(lhs->GetWorldSpaceBounds());
                const Shape* stairsShape = rhs->GetShape();
                const BoxShape* stairsCastedShape = static_cast<const BoxShape*>(stairsShape);
                const Mat44& stairsCOMTransform = rhs->GetCenterOfMassTransform();
                const Vec3& stairOutwardNorm = transientUdToStairsN.at(ud2);
                if (!lhsChdShouldColliderStairsNByPositionRelation(eoiAABB, stairsCastedShape, stairsCOMTransform, stairOutwardNorm)) {
                    return JPH::ValidateResult::RejectContact;
                }
            }
        }

        JPH::CollideShapeResult reversedCollisionResult;
        const JPH::CollideShapeResult* effCollisionResult = &inCollisionResult;
        if (needCharacterSwap) {
            reversedCollisionResult = inCollisionResult.Reversed();
            effCollisionResult = &reversedCollisionResult;
        }

        const CharacterDownsync* lhsCurrChd = (UDT_PLAYER == udt1 || UDT_NPC == udt1 ? immutableCurrChdPtrFromUd(udt1, ud1) : nullptr);
        const CharacterDownsync* rhsCurrChd = (UDT_PLAYER == udt2 || UDT_NPC == udt2 ? immutableCurrChdPtrFromUd(udt2, ud2) : nullptr);

        /*
        "CharacterConfig.omit_soft_pushback" is the species-level trait and only affects the physical character-vs-character
        contact: unlike the transient countdown checked in "validateLhsCharacterContact(CharacterDownsync*, CharacterDownsync*)",
        it must not hide the character from the vision / aiming-ray filters that reuse that predicate.
        */
        if (nullptr != lhsCurrChd && nullptr != rhsCurrChd
            && (getCc(lhsCurrChd->species_id())->omit_soft_pushback() || getCc(rhsCurrChd->species_id())->omit_soft_pushback())) {
            return JPH::ValidateResult::RejectContact;
        }

        uint32_t lhsPartIdx = 0, rhsPartIdx = 0;
        const uint32_t lhsPartRole = decodePartTagOfShape(lhs->GetShape(), effCollisionResult->mSubShapeID1, lhsPartIdx);
        const uint32_t rhsPartRole = decodePartTagOfShape(rhs->GetShape(), effCollisionResult->mSubShapeID2, rhsPartIdx);

        /*
        [REMINDER] Multipart veto: a "CPK_TERRAIN_ONLY" sub-shape (leg) only exists for obstacles/traps, i.e. it
        never blocks characters or bullets but still supports the body and stops it at walls. Because the two
        sub-shape IDs belong to "lhs"/"rhs" respectively (and "effCollisionResult" already accounts for the swap),
        both sides must be tested.
        */
        if (3 == lhsPartRole && !acceptsTerrainOnlyPeer(udt2)) {
            return JPH::ValidateResult::RejectContact;
        }
        if (3 == rhsPartRole && !acceptsTerrainOnlyPeer(udt1)) {
            return JPH::ValidateResult::RejectContact;
        }

        /*
        [REMINDER] "GROUND_WALL_SERVING_NEVER" also means "does not block a character": the contact itself is rejected
        here, otherwise the contact constraint would still push the character even though it can no longer become its
        "ground_ud"/"wall_ud". Arms keep colliding with obstacles/traps and still absorb bullets (a separate path).
        */
        if ((UDT_PLAYER == udt1 || UDT_NPC == udt1) && partNeverBlocksCharacters(rhsCurrChd, rhs->GetShape(), rhsPartIdx)) {
            return JPH::ValidateResult::RejectContact;
        }
        if ((UDT_PLAYER == udt2 || UDT_NPC == udt2) && partNeverBlocksCharacters(lhsCurrChd, lhs->GetShape(), lhsPartIdx)) {
            return JPH::ValidateResult::RejectContact;
        }

        switch (udt1)
        {
        case UDT_PLAYER:
        case UDT_NPC:
            if (nullptr == lhsCurrChd) {
                return validateLhsCharacterContact(ud1, udt1, *lhs, ud2, udt2, *rhs, effCollisionResult);
            }
            return validateLhsCharacterContactWithCurrChd(ud1, udt1, *lhs, lhsCurrChd, ud2, udt2, *rhs, effCollisionResult);
        case UDT_BL:
            return validateLhsBulletContact(ud1, *lhs, ud2, udt2, *rhs);
        default:
            return JPH::ValidateResult::AcceptContact;
        }
    }
};


#endif
