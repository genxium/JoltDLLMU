// Copyright (c) Amer Koleci and Contributors.
// Licensed under the MIT License (MIT). See LICENSE in the repository root for more information.

#ifndef JOLT_C_H_
#define JOLT_C_H_ 1

/*
Keep this boundary on serialized bytes, scalars and opaque handles. Passing protobuf objects or
arenas across it is unsafe with the static protobuf/Abseil/CRT build: generated CopyFrom and
destructor code in joltc.dll uses the DLL heap, while caller-side arena Reset frees through
the caller CRT heap (__acrt_first_block == header in Debug).
*/

#ifdef __cplusplus
#	define _JPH_EXTERN extern "C"
#else
#   define _JPH_EXTERN extern
#endif

#ifdef JPH_SHARED_LIBRARY
	#ifdef JPH_BUILD_SHARED_LIBRARY
		// While building the shared library, we must export these symbols
		#if defined(_WIN32) && !defined(JPH_COMPILER_MINGW)
			#define JOLTC_API_EXPORT __declspec(dllexport)
		#else
			#define JOLTC_API_EXPORT __attribute__ ((visibility ("default")))
		#endif
	#else
		// When linking against Jolt, we must import these symbols
		#if defined(_WIN32) && !defined(JPH_COMPILER_MINGW)
			#define JOLTC_API_EXPORT __declspec(dllimport)
		#else
			#define JOLTC_API_EXPORT __attribute__ ((visibility ("default")))
		#endif
	#endif
#else
	// If the define is not set, we use static linking and symbols don't need to be imported or exported
	#define JOLTC_API_EXPORT
#endif

#define JPH_CAPI _JPH_EXTERN JOLTC_API_EXPORT 

JPH_CAPI bool PrimitiveConsts_Init(char* inBytes, int inBytesCnt);
JPH_CAPI bool ConfigConsts_Init(char* inBytes, int inBytesCnt);

JPH_CAPI bool JPH_Init(int nBytesForTempAllocator);
JPH_CAPI bool JPH_Shutdown(void);

/*
Kindly note that in Jolt, the default gravity direction is negative-y.
*/
JPH_CAPI void APP_ClearBattle(void* inBattle);
JPH_CAPI bool APP_DestroyBattle(void* inBattle);
JPH_CAPI bool APP_GetRdf(void* inBattle, int inRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);
JPH_CAPI bool APP_GetIfd(void* inBattle, int inIfdId, char* outBytesPreallocatedStart, long* outBytesCntLimit);
JPH_CAPI bool APP_GetRdfBufferBounds(void* inBattle, int* outStRdfId, int* outEdRdfId);
JPH_CAPI bool APP_SetFrameLogEnabled(void* inBattle, bool val);
JPH_CAPI bool APP_GetTrapConfigFromTiled(void* inBattle, uint32_t trapId, char* outBytesPreallocatedStart, long* outBytesCntLimit);
JPH_CAPI int APP_AddTrapToRdf(void* inBattle, int inRdfId, uint32_t tpt, float posX, float posY, float posZ, float velX, float velY, float boxHalfSizeX, float boxHalfSizeY, int hpOverride, int bulletTeamIdOverride);
JPH_CAPI bool APP_SetTriggerSubCycleIndex(void* inBattle, int inRdfId, uint32_t triggerId, int newSubCycleIndex);
JPH_CAPI bool APP_GetFrameLog(void* inBattle, int inRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);
JPH_CAPI bool APP_GetStepResult(void* inBattle, int inRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);
JPH_CAPI uint64_t APP_GetPeerInactiveMask(void* inBattle); // union of the per-peer inactive bits
JPH_CAPI uint64_t APP_GetPeerInactiveState(void* inBattle, uint32_t joinIndex); // bit32=inactive, low32=opaque reason; UINT64_MAX if invalid
JPH_CAPI uint64_t APP_TrySetPeerInactive(void* inBattle, uint32_t joinIndex, uint32_t reason); // stores reason + sets bit; returns old packed state
JPH_CAPI uint64_t APP_TryClearPeerInactive(void* inBattle, uint32_t joinIndex, uint32_t expectedReasonMask); // clears only if old reason is nonzero and covered by mask; returns old packed state
JPH_CAPI void APP_ClearAllPeerInactive(void* inBattle);

JPH_CAPI uint64_t APP_GetUDT(uint64_t ud);
JPH_CAPI uint32_t APP_GetUDPayload(uint64_t ud);
JPH_CAPI uint64_t APP_CalcStaticColliderUserData(const uint32_t staticColliderId);
JPH_CAPI uint64_t APP_CalcPlayerUserData(uint32_t joinIndex);
JPH_CAPI uint64_t APP_CalcNpcUserData(uint32_t npcId);
JPH_CAPI uint64_t APP_CalcBulletUserData(uint32_t bulletId);
JPH_CAPI uint64_t APP_CalcTriggerUserData(uint32_t triggerId);
JPH_CAPI uint64_t APP_CalcTrapUserData(uint32_t trapId);
JPH_CAPI uint64_t APP_CalcPickableUserData(uint32_t pickableId);
JPH_CAPI uint64_t APP_EncodeInput(const int dx, const int dy, const uint64_t btnALevel, const uint64_t btnBLevel, const uint64_t btnCLevel, const uint64_t btnDLevel, const uint64_t btnELevel, const uint64_t btnFLevel, const uint64_t btnLLevel, const uint64_t btnRLevel);
JPH_CAPI int APP_EncodePatternForCancelTransit(int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking);
JPH_CAPI int APP_EncodePatternForInitSkill(int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking, bool currInBlockStun, bool currAtked, bool currParalyzed);
JPH_CAPI int APP_ConvertToDelayedInputFrameId(int renderFrameId);
JPH_CAPI int APP_ConvertToFirstUsedRenderFrameId(int inputFrameId);
JPH_CAPI int APP_ConvertToLastUsedRenderFrameId(int inputFrameId);

/*
[WARNING] 

These "BACKEND_Xxx" functions DON'T apply any lock by themselves. 

The equivalent to [DLLMU-v2.3.4 "inputBufferLock"](https://github.com/genxium/DelayNoMoreUnity/blob/v2.3.4/backend/Battle/Room.cs#L144) will be handled in C# because I/O will be handled there. 

Note that in addition to guarding write-operations to "inputBuffer/ifdBuffer", "inputBufferLock" MUST also guard "sending of DownsyncSnapshot" (or more efficiently, just also guard "FIFO-enqueuing of DownsyncSnapshot for async polling and sending") to preserve the same "order of message sending" as the "order of message generation", i.e. order of "DownsyncSnapshot.st_ifd_id" received on frontend via TCP must be non-descending, see https://github.com/genxium/DelayNoMoreUnity/blob/v2.3.4/backend/Battle/Room.cs#L1371 for more information.
*/
JPH_CAPI void* BACKEND_CreateBattle(int rdfBufferSize);
JPH_CAPI bool BACKEND_ResetStartRdf(void* inBattle, char* inBytes, int inBytesCnt);
JPH_CAPI bool BACKEND_OnUpsyncSnapshotReqReceived(void* inBattle, char* inBytes, int inBytesCnt, bool fromUdp, bool fromTcp, char* outBytesPreallocatedStart, long* outBytesCntLimit, int* outStEvictedCnt, int* outOldLcacIfdId, int* outNewLcacIfdId, int* outOldDynamicsRdfId, int* outNewDynamicsRdfId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId); // [WARNING] Possibly writes "DownsyncSnapshot" into "outBytesPreallocatedStart" 
JPH_CAPI int BACKEND_Step(void* inBattle, int fromRdfId, int toRdfId);
JPH_CAPI int BACKEND_MoveForwardLcacIfdIdAndStep(void* inBattle, bool withRefRdf, int* outOldLcacIfdId, int* outNewLcacIfdId, int* outOldDynamicsRdfId, int* outNewDynamicsRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);
JPH_CAPI int BACKEND_GetDynamicsRdfId(void* inBattle);

// "isOnlineBattleMode" must be true for every online frontend (Steam Arena, OnlineMapController, any future
// online mode); false is only for OfflineMapController.
JPH_CAPI void* FRONTEND_CreateBattle(int rdfBufferSize, bool isOnlineBattleMode);
JPH_CAPI bool FRONTEND_ResetStartRdf(void* inBattle, char* inBytes, int inBytesCnt, const uint32_t inSelfJoinIndex, const char * const inSelfPlayerId, const int inSelfCmdAuthKey);
JPH_CAPI bool FRONTEND_UpsertSelfCmd(void* inBattle, uint64_t inSingleInput, int* outChaserRdfId);
JPH_CAPI bool FRONTEND_UpsertSelfCmd_With_Ifd_Output(void* inBattle, uint64_t inSingleInput, int* outChaserRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);
JPH_CAPI bool FRONTEND_ProduceUpsyncSnapshotRequest(void* inBattle, int seqNo, int proposedBatchIfdIdSt, int proposedBatchIfdIdEd, int* outLastIfdId, char* outBytesPreallocatedStart, long* outBytesCntLimit);
JPH_CAPI bool FRONTEND_OnUpsyncSnapshotReqReceived(void* inBattle, char* inBytes, int inBytesCnt, int* outChaserRdfId, int* outUdpLcacIfdId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId);
JPH_CAPI bool FRONTEND_OnDownsyncSnapshotReceived(void* inBattle, char* inBytes, int inBytesCnt, int* outPostTimerRdfEvictedCnt, int* outPostTimerRdfDelayedIfdEvictedCnt, int* outChaserRdfId, int* outLcacIfdId, int* outUdpLcacIfdId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId);
JPH_CAPI bool FRONTEND_ProduceDownsyncSnapshot(void* inBattle, char* outBytesPreallocatedStart, long* outBytesCntLimit, int* outRefRdfId);
JPH_CAPI bool FRONTEND_Step(void* inBattle);
JPH_CAPI bool FRONTEND_ChaseRolledBackRdfs(void* inBattle, int* outNewChaserRdfId, bool toTimerRdfId = false);
JPH_CAPI bool FRONTEND_GetRdfAndIfdIds(void* inBattle, int* outTimerRdfId, int* outChaserRdfId, int* outChaserRdfIdLowerBound, int* outLcacIfdId, int* outUdpLcacIfdId, int* outTimerRdfIdGenIfdId, int* outTimerRdfIdToUseIfdId);
JPH_CAPI bool FRONTEND_DirectSnatch(void* inBattle);

/*
Derived per-character config, answered by the engine so callers never re-implement the rules. Nothing is passed in
except scalars: the character configs live in the engine's own tables ("ConfigConsts_Init"), so no protobuf crosses the
boundary and no battle instance is required -- these work before "FRONTEND_CreateBattle" too.

"groundUd" only matters for the "Atked1" shape branch, which distinguishes in-air from grounded.
*/
JPH_CAPI void APP_CalcChdDerivedConfig(uint32_t inSpeciesId, int32_t inChState, uint64_t inGroundUd, uint64_t inSkillTreeState, float* outCapsuleRadius, float* outCapsuleHalfHeight, uint32_t* outAirJumpQuotaCap, uint32_t* outAirDashQuotaCap);

/*
The resolved inventory-slot shape for the character's current claim ("forSuperAtkGauge" picks the super gauge cell).
"*outFound" is 0 when the character has no config for that cell. The badge name is copied as UTF-8 into the caller's
buffer, at most "inBadgeNameCapacity - 1" bytes, and the buffer is always NUL-terminated; "*outBadgeNameLen" reports the
FULL length in bytes, so a value greater than or equal to the capacity means the name was truncated.
*/
JPH_CAPI void APP_ResolveInventorySlotShape(uint32_t inSpeciesId, uint64_t inSkillTreeState, int32_t inForSuperAtkGauge, int32_t* outFound, int32_t* outStockType, uint32_t* outQuota, int32_t* outFramesToRecover, int32_t* outGaugeRequired, char* outBadgeNameUtf8, int32_t inBadgeNameCapacity, int32_t* outBadgeNameLen);

#endif /* JOLT_C_H_ */
