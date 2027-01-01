#ifndef BACKEND_BATTLE_H_
#define BACKEND_BATTLE_H_ 1

#include "BaseBattle.h"
#ifndef NDEBUG
#include "DebugLog.h"
#endif

using namespace JPH;

class JOLTC_EXPORT BackendBattle : public BaseBattle {
public:
    BackendBattle(int renderBufferSize, int inputBufferSize, TempAllocator* inGlobalTempAllocator) : BaseBattle(renderBufferSize, inputBufferSize, inGlobalTempAllocator, BackendBattle::ArenaAllocStepResult)  {
        downsyncSnapshotHolder = google::protobuf::Arena::Create<DownsyncSnapshot>(&snapshotArena);
        wsReqHolder = google::protobuf::Arena::Create<WsReq>(&pbSemiPermAllocator);

        JPH_ASSERT (nullptr != downsyncSnapshotHolder->GetArena()); // [WARNING] Otherwise too inefficient in memory usage, e.g. when calling "unsafe_arena_set_allocated_xxx" would "delete" existing field first
        JPH_ASSERT(nullptr != wsReqHolder->GetArena()); // [WARNING] Otherwise too inefficient in memory usage, e.g. when calling "unsafe_arena_set_allocated_xxx" would "delete" existing field first

        allocPhySys();
        jobSys = new JobSystemThreadPool(cMaxPhysicsJobs, cMaxPhysicsBarriers, thread::hardware_concurrency() - 1);
    }

    virtual ~BackendBattle() {
        // Calls base destructor (implicitly)
        if (nullptr != downsyncSnapshotHolder) {
            downsyncSnapshotHolder = nullptr;
        }
        if (nullptr != wsReqHolder) {
            wsReqHolder = nullptr;
        }
#ifndef NDEBUG
        Debug::Log("~BackendBattle/C++", DColor::Green);
#endif
    }
public:
    int elongatedBattleDurationFrames;
    bool elongatedBattleDurationFramesShortenedOnce;
    int dynamicsRdfId;
    int lastForceResyncedRdfId;
    int nstDelayFrames;

public:
    bool OnUpsyncSnapshotReqReceived(char* inBytes, int inBytesCnt, bool fromUdp, bool fromTcp, char* outBytesPreallocatedStart, long* outBytesCntLimit, int* outForceConfirmedStEvictedCnt, int* outOldLcacIfdId, int* outNewLcacIfdId, int* outOldDynamicsRdfId, int* outNewDynamicsRdfId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId);

    bool OnUpsyncSnapshotReceived(const uint32_t peerJoinIndex, const UpsyncSnapshot& upsyncSnapshot, bool fromUdp, bool fromTcp, char* outBytesPreallocatedStart, long* outBytesCntLimit, int* outForceConfirmedStEvictedCnt, int* outOldLcacIfdId, int* outNewLcacIfdId, int* outOldDynamicsRdfId, int* outNewDynamicsRdfId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId);

    bool WriteSingleStepFrameLog(int currRdfId, RenderFrame* nextRdf, int delayedIfdId, InputFrameDownsync* delayedIfd);
    int Step(int fromRdfId, int toRdfId, DownsyncSnapshot* virtualIfds = nullptr);
    int MoveForwardLcacIfdIdAndStep(bool withRefRdf, int* outOldLcacIfdId, int* outNewLcacIfdId, int* outOldDynamicsRdfId, int* outNewDynamicsRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);

    virtual bool ResetStartRdf(char* inBytes, int inBytesCnt);
    virtual bool ResetStartRdf(WsReq* initializerMapData);

    int GetDynamicsRdfId();

    virtual void Clear() override;

    void produceDownsyncSnapshotForTest(const uint64_t unconfirmedMask, const int stIfdId, const int edIfdId, const bool withRefRdf, DownsyncSnapshot** outResult) {
        produceDownsyncSnapshot(unconfirmedMask, stIfdId, edIfdId, withRefRdf, outResult);
    }
    void releaseDownsyncSnapshotArenaOwnershipForTest(DownsyncSnapshot* downsyncSnapshot) {
        releaseDownsyncSnapshotArenaOwnership(downsyncSnapshot);
    }
    const DownsyncSnapshot* getDownsyncSnapshotHolderForTest() const {
        return downsyncSnapshotHolder;
    }
    DownsyncSnapshot* mutableDownsyncSnapshotHolderForTest() {
        return downsyncSnapshotHolder;
    }
    uint64_t getSnapshotArenaSpaceAllocatedForTest() const {
        return snapshotArena.SpaceAllocated();
    }

    static inline StepResult* ArenaAllocStepResult(google::protobuf::Arena* theAllocator) {
        auto* stepResult = google::protobuf::Arena::Create<StepResult>(theAllocator);
        // Preallocate aiming rays: the authoritative side computes them too ("BaseBattle::calcAimingRay").
        while (stepResult->aiming_rays_size() < globalPrimitiveConsts->default_prealloc_bullet_capacity()) {
            stepResult->add_aiming_rays();
        }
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
    void produceDownsyncSnapshot(uint64_t unconfirmedMask, int stIfdId, int edIfdId, bool withRefRdf, DownsyncSnapshot** outResult);
    void releaseDownsyncSnapshotArenaOwnership(DownsyncSnapshot* downsyncSnapshot);
    google::protobuf::Arena snapshotArena;
    DownsyncSnapshot* downsyncSnapshotHolder = nullptr;
    WsReq* wsReqHolder = nullptr;

    virtual bool allocPhySys() override {
        if (nullptr != phySys) return false;
        phySys = new PhysicsSystem();
        phySys->Init(cMaxBodies, cNumBodyMutexes, cMaxBodyPairs, cMaxContactConstraints, bpLayerInterface, ovbLayerFilter, ovoLayerFilter);
        phySys->SetBodyActivationListener(&bodyActivationListener);
        phySys->SetGravity(Vec3(0, globalPrimitiveConsts->gravity_y(), 0));
        phySys->SetContactListener(this);

        PhysicsSettings clonedPhySettings = phySys->GetPhysicsSettings();
        clonedPhySettings.mUseManifoldReduction = true;
        clonedPhySettings.mMinVelocityForRestitution = globalPrimitiveConsts->default_min_speed_for_restitution();

        /*
        clonedPhySettings.mConstraintWarmStart = true; 
        clonedPhySettings.mUseBodyPairContactCache = true;
        */

        clonedPhySettings.mConstraintWarmStart = false; 
        clonedPhySettings.mUseBodyPairContactCache = false;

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

/*
BackendBattle is the authoritative-server battle; C# "backend/jtbattlesrv/Battle/Room.cs" owns its
cross-thread ordering:
- "OnBattleCmdReceived" runs on concurrent WS/UDP threads and takes "inputBufferLock" around
  "BACKEND_OnUpsyncSnapshotReqReceived"; "battleMainLoop" takes "inputBufferLock" around
  "BACKEND_MoveForwardLcacIfdIdAndStep".
- "joinerLock" covers the join/dismiss lifecycle, but "BACKEND_ResetStartRdf" and "APP_ClearBattle" run
  after it is released, so their ordering relies on room state/lifecycle rather than "joinerLock".
- Peer inactivity is maintained by C# through "APP_TrySetPeerInactive"/"APP_TryClearPeerInactive"/
  "APP_ClearAllPeerInactive"; "FrontendBattle" transitions are main-thread only.

There is no native transaction: "peerInactiveStates" and "inactiveJoinMask" are separate atomics, so keep
one writer at a time; a second concurrent writer can leave them transiently disagreeing.
*/

#endif
