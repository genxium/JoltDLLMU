#ifndef FRONTEND_BATTLE_H_
#define FRONTEND_BATTLE_H_ 1

#include "BaseBattle.h"
#include <map>
#ifndef NDEBUG
#include "DebugLog.h"
#endif

using namespace JPH;
using namespace jtshared;

class JOLTC_EXPORT FrontendBattle : public BaseBattle {
public:
    FrontendBattle(int renderBufferSize, int inputBufferSize, TempAllocator* inGlobalTempAllocator, bool isOnlineBattleMode) : BaseBattle(renderBufferSize, inputBufferSize, inGlobalTempAllocator, FrontendBattle::ArenaAllocStepResult) {
        timerRdfId = globalPrimitiveConsts->starting_input_frame_id();
        onlineBattleMode = isOnlineBattleMode;

        downsyncSnapshotHolder = google::protobuf::Arena::Create<DownsyncSnapshot>(&pbSemiPermAllocator);
        produceDownsyncSnapshotHolder = google::protobuf::Arena::Create<DownsyncSnapshot>(&pbSemiPermAllocator);
        peerUpsyncSnapshotHolder = google::protobuf::Arena::Create<WsReq>(&pbSemiPermAllocator);
        selfUpsyncReqHolder = google::protobuf::Arena::Create<WsReq>(&pbSemiPermAllocator);
        JPH_ASSERT(nullptr != downsyncSnapshotHolder->GetArena()); // [WARNING] Otherwise too inefficient in memory usage, e.g. when calling "unsafe_arena_set_allocated_xxx" would "delete" existing field first
        JPH_ASSERT(nullptr != produceDownsyncSnapshotHolder->GetArena()); // [WARNING] Same reason as "downsyncSnapshotHolder"; this holder is the producer's, separate from the receive/parse holder.
        JPH_ASSERT(nullptr != peerUpsyncSnapshotHolder->GetArena()); // [WARNING] Otherwise too inefficient in memory usage, e.g. when calling "unsafe_arena_set_allocated_xxx" would "delete" existing field first
        JPH_ASSERT(nullptr != selfUpsyncReqHolder->GetArena()); // [WARNING] Otherwise too inefficient in memory usage, e.g. when calling "unsafe_arena_set_allocated_xxx" would "delete" existing field first

        allocPhySys();
        jobSys = new JobSystemThreadPool(cMaxPhysicsJobs, cMaxPhysicsBarriers, thread::hardware_concurrency() - 1);
    }

    virtual ~FrontendBattle() {
        // Calls base destructor (implicitly)
        if (nullptr != downsyncSnapshotHolder) {
            downsyncSnapshotHolder = nullptr;
        }
        if (nullptr != produceDownsyncSnapshotHolder) {
            produceDownsyncSnapshotHolder = nullptr;
        }
        if (nullptr != peerUpsyncSnapshotHolder) {
            peerUpsyncSnapshotHolder = nullptr;
        }
        if (nullptr != selfUpsyncReqHolder) {
            selfUpsyncReqHolder = nullptr;
        }
#ifndef NDEBUG
        Debug::Log("~FrontendBattle/C++\n", DColor::Green);
#endif
    }

public:
    /*
    At any point of time it's maintained that "timerRdfId >= rdfBuffer.StFrameId", for obvious reason. 

    Backend also has a "backendTimerRdfId" maintained on C# side, which is NOT coupled with "Step(...)" or "UpsertSelfCmd(...)".
    */
    int timerRdfId;
    int udpLcacIfdId = -1; // ALWAYS maintained "udpLcacIfdId >= lcacIfdId"
    int localExtraInputDelayFrames = 0;
    int chaserRdfId = globalPrimitiveConsts->terminating_render_frame_id();
    int chaserRdfIdLowerBound = globalPrimitiveConsts->terminating_render_frame_id();
    uint32_t selfJoinIndex = globalPrimitiveConsts->magic_join_index_invalid();
    int selfJoinIndexInt = (int)selfJoinIndex;
    int selfJoinIndexArrIdx = selfJoinIndexInt-1;
    uint64_t selfJoinIndexMask = 0u;
    const char* selfPlayerId = nullptr;
    int selfCmdAuthKey = 0;

    bool UpsertSelfCmd(uint64_t inSingleInput, int* outChaserRdfId);
    bool UpsertSelfCmd(uint64_t inSingleInput, int* outChaserRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);

    bool ProduceUpsyncSnapshotRequest(int seqNo, int proposedBatchIfdIdSt, int proposedBatchIfdIdEd, int* outLastIfdId, char* outBytesPreallocatedStart, long* outBytesCntLimit);

    bool OnUpsyncSnapshotReqReceived(char* inBytes, int inBytesCnt, int* outChaserRdfId, int* outUdpLcacIfdId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId);
    bool OnUpsyncSnapshotReceived(const uint32_t peerJoinIndex, const UpsyncSnapshot& upsyncSnapshot, int* outChaserRdfId, int* outUdpLcacIfdId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId);

    bool OnDownsyncSnapshotReceived(char* inBytes, int inBytesCnt, int* outPostTimerRdfEvictedCnt, int* outPostTimerRdfDelayedIfdEvictedCnt, int* outChaserRdfId, int* outLcacIfdId, int* outUdpLcacIfdId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId);
    bool OnDownsyncSnapshotReceived(const DownsyncSnapshot* downsyncSnapshot, int* outPostTimerRdfEvictedCnt, int* outPostTimerRdfDelayedIfdEvictedCnt, int* outChaserRdfId, int* outLcacIfdId, int* outUdpLcacIfdId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId);

    /*
    [WARNING] Assembles a "DownsyncSnapshot" from this battle's own ring buffers without copying:
    "ref_rdf" / "ref_step_result" borrow the "rdfBuffer" / "stepResultBuffer" cells and every
    "ifd_batch" entry borrows the "ifdBuffer" object; the borrowed pointers are attached only inside
    the call and released before returning. No simulation is stepped here: the batch is
    [lcacIfdId + 1, ConvertToDelayedInputFrameId(timerRdfId)) (the ifds whose whole
    "1 << input_scale_frames" rdf range is already applied by "timerRdfId") and "ref_rdf_id" is the
    first rdf of the timer's consumed-ifd range, hence already present in "rdfBuffer".
    Returns false (and writes 0 to "*outBytesCntLimit") if those ring cells can no longer be resolved
    (e.g. the batch or ref rdf was evicted) or if the snapshot exceeds "*outBytesCntLimit"; that
    validation is a runtime check, so a Release build refuses instead of attaching a null cell.

    [WARNING] The batch is this frontend's current view, not an all-confirmed one: if a remote
    player's inputs for an ifd in the batch have not arrived via upsync yet, the prefabbed
    (hold-last) input is what gets serialized. That is intentional -- the Lobby owner's frontend is the
    authority -- because every receiver copies the batch and sets "confirmed_list = allConfirmedMask"
    ("OnDownsyncSnapshotReceived"), and a late actual upsync for such an ifd is dropped
    ("alreadyTcpConfirmed" in "getOrPrefabInputFrameDownsync"); the Lobby owner also adopts its own
    loopback snapshot. Broadcasting the snapshot therefore makes the prediction the ground truth for
    every peer, the Lobby owner included. Do not cap this batch to an all-confirmed front without
    revisiting that authority model.

    Accepted generic authority behavior: any still-unconfirmed remote input in the batch is force-confirmed by
    the owner's snapshot, regardless of command type. This can be observed on disconnect/rejoin, the
    freeze-avalanche breaker, or a badly jittered link where the owner runs ahead. A one-shot command such as the
    ReflectingPool choice/cancel bits is one case, not a special protocol path: if it sits in such an IFD, the
    prefabbed copy becomes authoritative and the late upsync is dropped as "alreadyTcpConfirmed". That loses the
    input once, not simulation consistency; the wish UI retries the same command a bounded number of times. A card
    that has not submitted a choice is unaffected by a forced-confirmed zero: the open window lives in the RDF and
    zero input is a no-op, so it stays until choice/cancel (or timeout in Arena); only an IFD carrying the open
    request or a submitted command can lose something.
    */
    bool ProduceDownsyncSnapshot(char* outBytesPreallocatedStart, long* outBytesCntLimit, int* outRefRdfId);

    bool WriteSingleStepFrameLog(int currRdfId, RenderFrame* nextRdf, int fromRdfId, int toRdfId, int delayedIfdId, InputFrameDownsync* delayedIfd, bool isChasing, bool snatched=false);
    bool Step(); // [WARNING] Implicitly calls "handleIncorrectlyRenderedPrediction" if needed
    bool ChaseRolledBackRdfs(int* outNewChaserRdfId, bool toTimerRdfId = false);

    inline bool GetRdfAndIfdIds(int* outTimerRdfId, int* outChaserRdfId, int* outChaserRdfIdLowerBound, int* outLcacIfdId, int* outUdpLcacIfdId, int* outTimerRdfIdGenIfdId, int* outTimerRdfIdToUseIfdId) {
        *outTimerRdfId = timerRdfId;
        *outChaserRdfId = chaserRdfId;
        *outChaserRdfIdLowerBound = chaserRdfIdLowerBound;
        *outLcacIfdId = lcacIfdId;
        *outUdpLcacIfdId = udpLcacIfdId;
        *outTimerRdfIdGenIfdId = BaseBattle::ConvertToGeneratingIfdId(timerRdfId);
        *outTimerRdfIdToUseIfdId = BaseBattle::ConvertToDelayedInputFrameId(timerRdfId);
        return true;
    }

    inline bool DirectSnatch() {
        if (timerRdfId > chaserRdfIdLowerBound) {
            return false;
        }
        chaserRdfId = chaserRdfIdLowerBound;
        timerRdfId = chaserRdfIdLowerBound;
        return true;
    }

    virtual void Clear();

    bool ResetStartRdf(char* inBytes, int inBytesCnt, const uint32_t inSelfJoinIndex, const char * const inSelfPlayerId, const int inSelfCmdAuthKey);
    bool ResetStartRdf(WsReq* initializerMapData, const uint32_t inSelfJoinIndex, const char * const inSelfPlayerId, const int inSelfCmdAuthKey);

    /* Test hooks, mirroring "BackendBattle::produceDownsyncSnapshotForTest" & friends. */
    bool produceDownsyncSnapshotForTest(uint64_t unconfirmedMask, int stIfdId, int edIfdId, bool withRefRdf, int refRdfId, DownsyncSnapshot** outResult) {
        return produceDownsyncSnapshot(unconfirmedMask, stIfdId, edIfdId, withRefRdf, refRdfId, outResult);
    }
    void releaseProduceDownsyncSnapshotOwnershipForTest(DownsyncSnapshot* downsyncSnapshot) {
        releaseProduceDownsyncSnapshotOwnership(downsyncSnapshot);
    }
    const DownsyncSnapshot* getProduceDownsyncSnapshotHolderForTest() const {
        return produceDownsyncSnapshotHolder;
    }
    int getCachedCompoundTrapSubShapeCountForTest(const uint32_t tpt) const {
        for (const auto& kv : cachedTpColliders) {
            if (kv.first.tpt != tpt || !kv.first.hasExtraCollidingSections || kv.second.empty()) continue;
            const Shape* shape = kv.second.back()->GetShape();
            if (EShapeType::Compound != shape->GetType()) return 0;
            return (int)static_cast<const CompoundShape*>(shape)->GetNumSubShapes();
        }
        return -1;
    }

    static inline StepResult* ArenaAllocStepResult(google::protobuf::Arena* theAllocator) {
        auto* stepResult = google::protobuf::Arena::Create<StepResult>(theAllocator);
        // Preallocate aiming rays 
        while (stepResult->aiming_rays_size() < globalPrimitiveConsts->default_prealloc_bullet_capacity()) {
            stepResult->add_aiming_rays();
        }
        /*
        "fulfilled_triggers" is count-driven like "aiming_rays": the slots are preallocated so a fulfilled trigger is
        written in place instead of growing the repeated field (see "BaseBattle::stepOtherSingleTriggerState" and
        friends, and "BaseBattle::copyStepResult").
        */
        while (stepResult->fulfilled_triggers_size() < cPreallocFulfilledTriggerCnt) {
            stepResult->add_fulfilled_triggers();
        }
        while (stepResult->prepared_trigger_uds_size() < globalPrimitiveConsts->default_prealloc_prepared_trigger_ud_capacity()) {
            stepResult->add_prepared_trigger_uds(0);
        }
        stepResult->set_fulfilled_triggers_cnt(0);
        stepResult->set_prepared_trigger_uds_cnt(0);
        return stepResult;
    }

protected:
    // True for every online frontend, not just Steam Arena: it selects the online physics settings below; only
    // offline mode recycles timerRdfId.
    bool onlineBattleMode = false;



    void regulateCmdBeforeRender(const int currRdfId, const int delayedIfdId, InputFrameDownsync* delayedIfd); // [WARNING] Implicitly calls "handleIncorrectlyRenderedPrediction" if needed

    void handleIncorrectlyRenderedPrediction(int inputFrameId, bool fromSelf, bool fromUdp, bool fromRegulateBeforeRender);

    int moveForwardUdpLastConsecutivelyAllConfirmedIfdId(int proposedIfdEdFrameId, uint64_t skippableJoinMask = 0);

    DownsyncSnapshot* downsyncSnapshotHolder = nullptr;
    DownsyncSnapshot* produceDownsyncSnapshotHolder = nullptr;
    WsReq* peerUpsyncSnapshotHolder = nullptr;
    WsReq* selfUpsyncReqHolder = nullptr;
    // Reused by "ProduceUpsyncSnapshotRequest" so the network send path does not allocate a fresh buffer per call.
    std::vector<uint64_t> upsyncCmdListScratch;

    bool produceDownsyncSnapshot(uint64_t unconfirmedMask, int stIfdId, int edIfdId, bool withRefRdf, int refRdfId, DownsyncSnapshot** pOutResult);
    void releaseProduceDownsyncSnapshotOwnership(DownsyncSnapshot* downsyncSnapshot);

    virtual bool allocPhySys() override {
        if (nullptr != phySys) return false;
        phySys = new PhysicsSystem();
        phySys->Init(cMaxBodies, cNumBodyMutexes, cMaxBodyPairs, cMaxContactConstraints, bpLayerInterface, ovbLayerFilter, ovoLayerFilter);
        phySys->SetBodyActivationListener(&bodyActivationListener);
        phySys->SetGravity(Vec3(0, globalPrimitiveConsts->gravity_y(), 0));
        phySys->SetContactListener(this);

        /*
        - When "PhysicsSettings.mUseBodyPairContactCache == true", Jolt will use caches extensively and might impact some "traversal-order-sensitive floating number calculation" during "rollback-chasing".
            - ["CachedBodyPair"](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/ContactConstraintManager.cpp#L823) of ["ManifoldCache"](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/ContactConstraintManager.h#L416)
        - When "PhysicsSettings.mDeterministicSimulation == true", the engine sorts "regular Constraints" and "ContactConstraints" before solving them](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/PhysicsSystem.cpp#L1415).
        - When "PhysicsSettings.mConstraintWarmStart == true", Jolt uses "warm start" to solve constraints (https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Constraints/ContactConstraintManager.cpp), which will certainly impact determinism in "rollback-chasing".
            - [One of the calls to ContactConstraintManager::WarmStartVelocityConstraints](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/PhysicsSystem.cpp#L1348)
        - Moreover, the impact of "PhysicsSettings.mUseManifoldReduction" precedes the solver of "ContactConstraintManager".
       */
        PhysicsSettings clonedPhySettings = phySys->GetPhysicsSettings();
        clonedPhySettings.mUseManifoldReduction = true;
        clonedPhySettings.mMinVelocityForRestitution = globalPrimitiveConsts->default_min_speed_for_restitution();

        if (onlineBattleMode) {
            clonedPhySettings.mConstraintWarmStart = false; // [WARNING] A practical test case to verify that this setting matters is "FrontendTest/runTestCase11".
            clonedPhySettings.mUseBodyPairContactCache = false; // [WARNING] By keeping "mConstraintWarmStart = false", a practical test case to verify that this setting matters is "FrontendTest/runTestCase11" with "cLengthEps <= 1e-10" (i.e. if "cLengthEps >= 1e-2" this setting doesn't matter).
        } else {
            clonedPhySettings.mConstraintWarmStart = true;
            clonedPhySettings.mUseBodyPairContactCache = true;
        }

        if (0.0f != globalPrimitiveConsts->baumgarte_factor()) {
            clonedPhySettings.mBaumgarte = globalPrimitiveConsts->baumgarte_factor(); 
        }

        if (0.0f != globalPrimitiveConsts->penetration_slop()) {
            clonedPhySettings.mPenetrationSlop = globalPrimitiveConsts->penetration_slop(); 
        }

        if (0.0f != globalPrimitiveConsts->max_penetration_distance()) {
            clonedPhySettings.mMaxPenetrationDistance = globalPrimitiveConsts->max_penetration_distance(); 
        }

        if (0u != globalPrimitiveConsts->default_phy_sys_num_vel_steps()) {
            clonedPhySettings.mNumVelocitySteps = globalPrimitiveConsts->default_phy_sys_num_vel_steps(); 
        }

        if (0u != globalPrimitiveConsts->default_phy_sys_num_pos_steps()) {
            clonedPhySettings.mNumPositionSteps = globalPrimitiveConsts->default_phy_sys_num_pos_steps(); 
        }

        if (0u != globalPrimitiveConsts->speculative_contact_distance()) {
            clonedPhySettings.mSpeculativeContactDistance = globalPrimitiveConsts->speculative_contact_distance(); 
        }
      
        phySys->SetPhysicsSettings(clonedPhySettings);
        antiGravityNorm = (-1.0f * phySys->GetGravity()).Normalized();
        gravityMagnitude = phySys->GetGravity().Length();

        bi = &(phySys->GetBodyInterface());
        biNoLock = &(phySys->GetBodyInterfaceNoLock());
        narrowPhaseQueryNoLock = &(phySys->GetNarrowPhaseQueryNoLock());

        return true;
    }
};

#endif
