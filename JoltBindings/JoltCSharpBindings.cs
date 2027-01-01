using System;
using System.Runtime.InteropServices;
using jtshared;

namespace JoltCSharp {
    // C#-side definition table for the opaque uint32_t reasons stored natively; the native layer only
    // stores/sets/clears the number and derives the inactive bit from it.
    public static class PeerInactiveReason {
        public const uint TransportDisconnected = 1u;
        public const uint ResyncSettled = 2u;
        public const uint Any = 0xFFFFFFFFu;
    }

    public static class PeerInactiveState {
        public const ulong Invalid = ulong.MaxValue;
        public const ulong ReasonMask = 0xFFFFFFFFUL;
        public const ulong InactiveBit = 1UL << 32;

        public static bool WasInactive(ulong packedState) {
            return 0UL != (packedState & InactiveBit);
        }

        public static uint GetReason(ulong packedState) {
            return (uint)(packedState & ReasonMask);
        }
    }

    public unsafe class Bindings {
        private const string JOLT_LIB = "joltc";
        /* All defined in 'joltc.h'*/

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool PrimitiveConsts_Init(char* inBytes, int inBytesCnt);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool ConfigConsts_Init(char* inBytes, int inBytesCnt);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool JPH_Init(int nBytesForTempAllocator); // Creates default allocators

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool JPH_Shutdown(); // Destroys default allocators

        /*
        Derived per-character config, answered by the engine. Only scalars cross the boundary: the character configs live
        in the engine's own tables, so these work without a battle instance and without sending a protobuf over.
        */
        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern void APP_CalcChdDerivedConfig(uint inSpeciesId, int inChState, ulong inGroundUd, ulong inSkillTreeState, out float outCapsuleRadius, out float outCapsuleHalfHeight, out uint outAirJumpQuotaCap, out uint outAirDashQuotaCap);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern void APP_ResolveInventorySlotShape(uint inSpeciesId, ulong inSkillTreeState, int inForSuperAtkGauge, out int outFound, out int outStockType, out uint outQuota, out int outFramesToRecover, out int outGaugeRequired, byte[] outBadgeNameUtf8, int inBadgeNameCapacity, out int outBadgeNameLen);
        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern void APP_ClearBattle(UIntPtr inBattle);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool APP_DestroyBattle(UIntPtr inBattle);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool APP_GetRdf(UIntPtr inBattle, int inRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool APP_GetIfd(UIntPtr inBattle, int inIfdId, char* outBytesPreallocatedStart, long* outBytesCntLimit);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool APP_GetRdfBufferBounds(UIntPtr inBattle, int* outStRdfId, int* outEdRdfId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool APP_GetFrameLog(UIntPtr inBattle, int inRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool APP_SetFrameLogEnabled(UIntPtr inBattle, [MarshalAs(UnmanagedType.U1)] bool val);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool APP_GetTrapConfigFromTiled(UIntPtr inBattle, uint trapId, char* outBytesPreallocatedStart, long* outBytesCntLimit);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern int APP_AddTrapToRdf(UIntPtr inBattle, int inRdfId, uint tpt, float posX, float posY, float posZ, float velX, float velY, float boxHalfSizeX, float boxHalfSizeY, int hpOverride, int bulletTeamIdOverride);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool APP_SetTriggerSubCycleIndex(UIntPtr inBattle, int inRdfId, uint triggerId, int newSubCycleIndex);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool APP_GetStepResult(UIntPtr inBattle, int inRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_GetPeerInactiveMask(UIntPtr inBattle);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_GetPeerInactiveState(UIntPtr inBattle, uint joinIndex);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_TrySetPeerInactive(UIntPtr inBattle, uint joinIndex, uint reason);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_TryClearPeerInactive(UIntPtr inBattle, uint joinIndex, uint expectedReasonMask);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern void APP_ClearAllPeerInactive(UIntPtr inBattle);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_GetUDT(ulong ud);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern uint APP_GetUDPayload(ulong ud);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_CalcStaticColliderUserData(uint staticColliderId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_CalcPlayerUserData(uint joinIndex);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_CalcNpcUserData(uint npcId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_CalcBulletUserData(uint bulletId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_CalcTriggerUserData(uint triggerId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_CalcTrapUserData(uint trapId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_CalcPickableUserData(uint pickableId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern ulong APP_EncodeInput(int dx, int dy, ulong btnALevel, ulong btnBLevel, ulong btnCLevel, ulong btnDLevel, ulong btnELevel, ulong btnFLevel, ulong btnLLevel, ulong btnRLevel);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern int APP_EncodePatternForCancelTransit(int patternId, [MarshalAs(UnmanagedType.U1)] bool currEffInAir, [MarshalAs(UnmanagedType.U1)] bool currCrouching, [MarshalAs(UnmanagedType.U1)] bool currOnWall, [MarshalAs(UnmanagedType.U1)] bool currDashing, [MarshalAs(UnmanagedType.U1)] bool currWalking);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern int APP_EncodePatternForInitSkill(int patternId, [MarshalAs(UnmanagedType.U1)] bool currEffInAir, [MarshalAs(UnmanagedType.U1)] bool currCrouching, [MarshalAs(UnmanagedType.U1)] bool currOnWall, [MarshalAs(UnmanagedType.U1)] bool currDashing, [MarshalAs(UnmanagedType.U1)] bool currWalking, [MarshalAs(UnmanagedType.U1)] bool currInBlockStun, [MarshalAs(UnmanagedType.U1)] bool currAtked, [MarshalAs(UnmanagedType.U1)] bool currParalyzed);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern int APP_ConvertToDelayedInputFrameId(int renderFrameId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern int APP_ConvertToFirstUsedRenderFrameId(int inputFrameId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern int APP_ConvertToLastUsedRenderFrameId(int inputFrameId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern void APP_CalcChdShape(int inputFrameId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        // True for every online frontend (Steam Arena, OnlineMapController, any future online mode); false only for
        // OfflineMapController.
        public static extern UIntPtr FRONTEND_CreateBattle(int rdfBufferSize, [MarshalAs(UnmanagedType.U1)] bool isOnlineBattleMode);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool FRONTEND_ResetStartRdf(UIntPtr inBattle, char* inBytes, int inBytesCnt, uint inSelfJoinIndex, [MarshalAs(UnmanagedType.LPStr)] string inSelfPlayerId, int inSelfCmdAuthKey);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool FRONTEND_UpsertSelfCmd(UIntPtr inBattle, ulong inSingleInput, int* outChaserRdfId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool FRONTEND_UpsertSelfCmd_With_Ifd_Output(UIntPtr inBattle, ulong inSingleInput, int* outChaserRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool FRONTEND_Step(UIntPtr inBattle);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool FRONTEND_ChaseRolledBackRdfs(UIntPtr inBattle, int* outChaserRdfId, [MarshalAs(UnmanagedType.U1)] bool toTimerRdfId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool FRONTEND_GetRdfAndIfdIds(UIntPtr inBattle, int* outTimerRdfId, int* outChaserRdfId, int* outChaserRdfIdLowerBound, int* outLcacIfdId, int* outUdpLcacIfdId, int* outTimerRdfIdGenIfdId, int* outTimerRdfIdToUseIfdId); 

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool FRONTEND_ProduceUpsyncSnapshotRequest(UIntPtr inBattle, int seqNo, int proposedBatchIfdIdSt, int proposedBatchIfdIdEd, int* outLcacIfdId, char* outBytesPreallocatedStart, long* outBytesCntLimit);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool FRONTEND_OnUpsyncSnapshotReqReceived(UIntPtr inBattle, char* inBytes, int inBytesCnt, int* outChaserRdfId, int* outUdpLcacIfdId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool FRONTEND_OnDownsyncSnapshotReceived(UIntPtr inBattle, char* inBytes, int inBytesCnt, int* outPostTimerRdfEvictedCnt, int* outPostTimerRdfDelayedIfdEvictedCnt, int* outChaserRdfId, int* outLcacIfdId, int* outUdpLcacIfdId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool FRONTEND_ProduceDownsyncSnapshot(UIntPtr inBattle, char* outBytesPreallocatedStart, long* outBytesCntLimit, int* outRefRdfId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool FRONTEND_DirectSnatch(UIntPtr inBattle);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern UIntPtr BACKEND_CreateBattle(int rdfBufferSize);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool BACKEND_ResetStartRdf(UIntPtr inBattle, char* inBytes, int inBytesCnt);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool BACKEND_OnUpsyncSnapshotReqReceived(UIntPtr inBattle, char* inBytes, int inBytesCnt, [MarshalAs(UnmanagedType.U1)] bool fromUdp, [MarshalAs(UnmanagedType.U1)] bool fromTcp, char* outBytesPreallocatedStart, long* outBytesCntLimit, int* outStEvictedCnt, int* outOldLcacIfdId, int* outNewLcacIfdId, int* outOldDynamicsRdfId, int* outNewDynamicsRdfId, int* outMaxPlayerInputFrontId, int* outMinPlayerInputFrontId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.U1)]
        public static extern bool BACKEND_ProduceDownsyncSnapshot(UIntPtr inBattle, ulong unconfirmedMask, int stIfdId, int edIfdId, [MarshalAs(UnmanagedType.U1)] bool withRefRdf, char* outBytesPreallocatedStart, long* outBytesCntLimit);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern int BACKEND_Step(UIntPtr inBattle, int fromRdfId, int toRdfId);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern int BACKEND_MoveForwardLcacIfdIdAndStep(UIntPtr inBattle, [MarshalAs(UnmanagedType.U1)] bool withRefRdf, int* oldLcacIfdId, int* newLcacIfdId, int* oldDynamicsRdfId, int* newDynamicsRdfId, char* outBytesPreallocatedStart, long* outBytesCntLimit);

        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        public static extern int BACKEND_GetDynamicsRdfId(UIntPtr inBattle);

        //------------------------------------------------------------------------------------------------
        [DllImport(JOLT_LIB, CallingConvention = CallingConvention.Cdecl)]
        public static extern void RegisterDebugCallback(debugCallback cb);
        public delegate void debugCallback(IntPtr request, int color, int size);

        /*
        // To be put on Unity side
        enum DColor { red, yellow, orange, green, blue, black, white };

        [MonoPInvokeCallback(typeof(debugCallback))]
        static void OnDebugCallback(IntPtr request, int color, int size) {
            // Ptr to string
            string rawMsg = Marshal.PtrToStringAnsi(request, size);

            // Add Specified DColor
            var coloredMsg = $"<color={((DColor)color).ToString()}>{rawMsg}</color>";
            Debug.Log(coloredMsg);
        }
        */

        public static Bullet NewPreallocatedBullet(uint bulletId, int originatedRenderFrameId, ulong offenderUd, int teamId, BulletState blState, int framesInBlState) {
            return new Bullet {
                BlState = blState,
                FramesInBlState = framesInBlState,
                Id = bulletId,
                OriginatedRenderFrameId = originatedRenderFrameId,
                OffenderUd = offenderUd,
                TeamId = teamId,
                X = 0,
                Y = 0,
                QX = 0,
                QY = 0,
                QZ = 0,
                QW = 1,
                VelX = 0,
                VelY = 0
            };
        }

        public static Pickable NewPreallocatedPickable(uint pickableId, PrimitiveConsts primitives) {
            // [WARNING] Must stay in sync with "BaseBattle::ClearPickable": a preallocated slot is recognized as
            // "empty" purely by its terminating id, so every field that the engine reads before a real spawn
            // overwrites the slot has to be initialized here.
            return new Pickable {
                Id = pickableId,
                PickupType = primitives.Pkts.None,
                PkState = PickableState.Pidle,
                FramesInPkState = 0,
                X = 0,
                Y = 0,
                Z = 0,
                VelX = 0,
                VelY = 0,
                VelZ = 0,
                RemainingLifetimeRdfCount = 0,
                RemainingRecurQuota = 0,
                PickerUd = 0,
            };
        }

        public static PlayerCharacterDownsync NewPreallocatedPlayerCharacterDownsync(int buffCapacity, int debuffCapacity, int inventoryCapacity, int bulletImmuneRecordCapacity, PrimitiveConsts primitives) {
            var single = new PlayerCharacterDownsync();
            single.JoinIndex = primitives.MagicJoinIndexInvalid;
            single.Chd = NewPreallocatedCharacterDownsync(buffCapacity, debuffCapacity, inventoryCapacity, bulletImmuneRecordCapacity, primitives);
            return single;
        }

        public static NpcCharacterDownsync NewPreallocatedNpcCharacterDownsync(int buffCapacity, int debuffCapacity, int inventoryCapacity, int bulletImmuneRecordCapacity, PrimitiveConsts primitives) {
            var single = new NpcCharacterDownsync();
            single.Id = primitives.TerminatingCharacterId;
            single.Chd = NewPreallocatedCharacterDownsync(buffCapacity, debuffCapacity, inventoryCapacity, bulletImmuneRecordCapacity, primitives);
            return single;
        }

        public static CharacterDownsync NewPreallocatedCharacterDownsync(int buffCapacity, int debuffCapacity, int inventoryCapacity, int bulletImmuneRecordCapacity, PrimitiveConsts primitives) {
            var single = new CharacterDownsync();
            single.QX = 0;
            single.QY = 0;
            single.QZ = 0;
            single.QW = 1;
            single.AimingQX = 0;
            single.AimingQY = 0;
            single.AimingQZ = 0;
            single.AimingQW = 1;
            single.LastDamagedByUd = 0;
            single.LastDamagedByBulletTeamId = primitives.TerminatingBulletTeamId;
            for (int i = 0; i < buffCapacity; i++) {
                var singleBuff = new Buff();
                singleBuff.SpeciesId = primitives.TerminatingBuffSpeciesId;
                singleBuff.OriginatedRenderFrameId = primitives.TerminatingRenderFrameId;
                singleBuff.OrigChSpeciesId = PbPrimitives.SPECIES_NONE_CH;
                single.BuffList.Add(singleBuff);
            }
            for (int i = 0; i < debuffCapacity; i++) {
                var singleDebuff = new Debuff();
                singleDebuff.SpeciesId = primitives.TerminatingDebuffSpeciesId;
                single.DebuffList.Add(singleDebuff);
            }

            for (int i = 0; i < inventoryCapacity; i++) {
                var singleSlot = new InventorySlot();
                singleSlot.StockType = InventorySlotStockType.NoneIv;
                single.InventorySlots.Add(singleSlot);
            }

            for (int i = 0; i < bulletImmuneRecordCapacity; i++) {
                var singleRecord = new BulletImmuneRecord {
                    BulletId = primitives.TerminatingBulletId,
                    RemainingLifetimeRdfCount = 0,
                };
                single.BulletImmuneRecords.Add(singleRecord);
            }

            return single;
        }

        public static RenderFrame NewPreallocatedRdf(int roomCapacity, int preallocNpcCount, int preallocBulletCount, PrimitiveConsts primitives) {
            var ret = new RenderFrame();
            ret.Id = primitives.TerminatingRenderFrameId;
            ret.BulletIdCounter = 0;

            for (int i = 0; i < roomCapacity; i++) {
                var single = NewPreallocatedPlayerCharacterDownsync(primitives.DefaultPerCharacterBuffCapacity, primitives.DefaultPerCharacterDebuffCapacity, primitives.DefaultPerCharacterInventoryCapacity, primitives.DefaultPerCharacterImmuneBulletRecordCapacity, primitives);
                ret.Players.Add(single);
            }

            for (int i = 0; i < preallocNpcCount; i++) {
                var single = NewPreallocatedNpcCharacterDownsync(primitives.DefaultPerCharacterBuffCapacity, primitives.DefaultPerCharacterDebuffCapacity, 1, primitives.DefaultPerCharacterImmuneBulletRecordCapacity, primitives);
                ret.Npcs.Add(single);
            }

            for (int i = 0; i < preallocBulletCount; i++) {
                var single = NewPreallocatedBullet(primitives.TerminatingBulletId, 0, 0, 0, BulletState.StartUp, 0);
                ret.Bullets.Add(single);
            }

            /*
            [WARNING] "Pickables" MUST be preallocated exactly like "Players"/"Npcs"/"Bullets". Without these slots
            "BaseBattle::addNewPickableToNextFrame" falls back to protobuf "add_pickables()" and GROWS the repeated
            field; two NPCs dying in the same rdf make the parallel post-physics jobs grow it CONCURRENTLY, which
            corrupts the field ("Check failed: index < current_size_", observed as an editor crash). With the slots
            preallocated, every spawn writes a distinct slot selected by the atomic counter and never grows,
            i.e. the same safe pattern as "addNewNpcToNextFrame"/"addNewCharacterBulletToNextFrame".
            */
            for (int i = 0; i < primitives.DefaultPreallocPickableCapacity; i++) {
                var single = NewPreallocatedPickable(primitives.TerminatingPickableId, primitives);
                ret.Pickables.Add(single);
            }

            /*
            [WARNING] Mirror "BaseBattle::ArenaAllocRdf": the ring frames preallocate "dynamic_traps" and "triggers" too
            (level data, each map-placed entry overwrites its slot instead of appending), so the start rdf carries the
            same slot layout and "CopyRdf"'s count-based copy never has to grow or clamp them.
            */
            for (int i = 0; i < primitives.DefaultPreallocTrapCapacity; i++) {
                var single = new Trap { Id = primitives.TerminatingTrapId };
                for (int k = 0; k < primitives.DefaultPerCharacterImmuneBulletRecordCapacity; k++) {
                    single.BulletImmuneRecords.Add(new BulletImmuneRecord {
                        BulletId = primitives.TerminatingBulletId,
                        RemainingLifetimeRdfCount = 0,
                    });
                }
                ret.DynamicTraps.Add(single);
            }

            for (int i = 0; i < primitives.DefaultPreallocTriggerCapacity; i++) {
                ret.Triggers.Add(new Trigger { Id = primitives.TerminatingTriggerId });
            }

            return ret;
        }

        public static void PreemptInventorySlotBeforeMerge(InventorySlot slot) {
            slot.StockType = InventorySlotStockType.NoneIv;
            slot.Quota = 2; 
            slot.FramesToRecover = 0; 
            slot.GaugeCharged = 0;
        } 

        public static void PreemptCharacterDownsyncBeforeMerge(CharacterDownsync chd, PrimitiveConsts primitives) {
            if (null != chd.BuffList) {
                chd.BuffList.Clear();
            }
            chd.BuffCount = 0;

            if (null != chd.DebuffList) {
                chd.DebuffList.Clear();
            }  
            chd.DebuffCount = 0;

            if (null != chd.InventorySlots) {
                chd.InventorySlots.Clear();
            }
            chd.IvsCount = 0;
            
            if (null != chd.BulletImmuneRecords) {
                chd.BulletImmuneRecords.Clear();
            }
            chd.BirCount = 0;

            if (null != chd.KinematicKnobs) {
                chd.KinematicKnobs.Clear();
            }
            chd.KkCount = 0;

            if (null != chd.Atk1Magazine) {
                PreemptInventorySlotBeforeMerge(chd.Atk1Magazine);
            } 
            if (null != chd.SuperAtkGauge) {
                PreemptInventorySlotBeforeMerge(chd.SuperAtkGauge);
            } 

            // [WARNING] For numeric fields, the default value is 0 (or 0F), and if we don't manually reset the numeric fields to their default values here, the C# "MergeFrom" method would NOT copy default values from the assigner.
            chd.X = 0; 
            chd.Y = 0; 
            chd.Z = 0; 
            
            chd.QX = 0; 
            chd.QY = 0; 
            chd.QZ = 0; 
            chd.QW = 0; 

            chd.AimingQX = 0; 
            chd.AimingQY = 0; 
            chd.AimingQZ = 0; 
            chd.AimingQW = 0; 

            chd.VelX = 0; 
            chd.VelY = 0; 
            chd.VelZ = 0; 

            chd.GroundVelX = 0; 
            chd.GroundVelY = 0; 
            chd.GroundVelZ = 0; 

            chd.GroundNormX = 0; 
            chd.GroundNormY = 0; 
            chd.GroundNormZ = 0; 
        
            chd.GroundUd = 0;
            chd.WallUd = 0;
            chd.CrouchForcerUd = 0;

            chd.WalkstoppingRdfCountdown = 0;
            chd.FallstoppingRdfCountdown = 0;
            chd.HitSelfStunFrames = 0;
    
            chd.Speed = 0;
            chd.SpeciesId = PbPrimitives.SPECIES_NONE_CH;

            chd.FramesToRecover = 0;

            chd.Hp = 0;
            chd.Mp = 0;

            chd.ChCollisionTeamId = 0;

            chd.ChState = CharacterState.InvalidChState;
            chd.FramesInChState = 0;   
            chd.WalkstoppingRdfCountdown = 0;   
            chd.FallstoppingRdfCountdown = 0;   
            chd.OmitGravity = false;

            chd.NewBirthRdfCountdown = 0;

            chd.FramesInvincible = 0;

            chd.BulletTeamId = 0;
            chd.RemainingAirJumpQuota = 0;
            chd.RemainingAirDashQuota = 0;

            chd.DamagedHintRdfCountdown = 0;
            chd.DamagedElementalAttrs = 0;

            chd.RemainingDef1Quota = 0;
            chd.Def1BrokenRdfCountdown = 0;
            chd.LowerPartRdfCnt = 0;
            chd.SkillTreeState = 0;
            chd.AttrPowerupState = 0;

            chd.ComboHitCnt = 0;
            chd.ComboFramesRemained = 0;

            chd.LastDamagedByUd = 0;
            chd.LastDamagedByBulletTeamId = 0;
    
            chd.ActiveSkillId = 0;
            chd.ActiveSkillHit = 0;

            chd.BtnAHoldingRdfCnt = 0;
            chd.BtnBHoldingRdfCnt = 0;
            chd.BtnCHoldingRdfCnt = 0;
            chd.BtnDHoldingRdfCnt = 0;
            chd.BtnEHoldingRdfCnt = 0;
            chd.BtnFHoldingRdfCnt = 0;
            chd.BtnLHoldingRdfCnt = 0;
            chd.BtnRHoldingRdfCnt = 0;
            chd.ParryPrepRdfCntDown = 0;
            chd.MpRegenRdfCountdown = 0;
            chd.FlyingRdfCountdown = 0;
            chd.LockingOnUd = 0;
        }

        public static void PreemptPlayerCharacterDownsyncBeforeMerge(PlayerCharacterDownsync playerCharacterDownsync, PrimitiveConsts primitives) {
            PreemptCharacterDownsyncBeforeMerge(playerCharacterDownsync.Chd, primitives);
            playerCharacterDownsync.RevivalX = 0;
            playerCharacterDownsync.RevivalY = 0;
            playerCharacterDownsync.RevivalQX = 0;
            playerCharacterDownsync.RevivalQY = 0;
            playerCharacterDownsync.RevivalQZ = 0;
            playerCharacterDownsync.RevivalQW = 0;
        }

        public static void PreemptInputFrameDownsyncBeforeMerge(InputFrameDownsync ifd, PrimitiveConsts primitives) {
            ifd.ConfirmedList = 0;
            ifd.UdpConfirmedList = 0;
            ifd.InputCount = 0;
            ifd.InputList.Clear();
        }

        public static void PreemptRenderFrameBeforeMerge(RenderFrame rdf, PrimitiveConsts primitives) {
            rdf.Id = primitives.TerminatingRenderFrameId;
            rdf.Players.Clear();
            rdf.Npcs.Clear();
            rdf.Bullets.Clear();
            rdf.DynamicTraps.Clear();
            rdf.Triggers.Clear();
            rdf.Pickables.Clear();

            rdf.BulletCount = 0;
            rdf.BulletIdCounter = primitives.TerminatingBulletId;

            rdf.NpcCount = 0;
            rdf.NpcIdCounter = primitives.TerminatingCharacterId;

            rdf.DynamicTrapCount = 0;
            rdf.TrapIdCounter = primitives.TerminatingTrapId;

            rdf.PickableCount = 0;
            rdf.PickableIdCounter = primitives.TerminatingPickableId;

            rdf.TriggerCount = 0;
            rdf.CountdownNanos = 0;
        }

        public static void PreemptUpsyncSnapshotBeforeMerge(UpsyncSnapshot upsyncSnapshot, PrimitiveConsts primitives) {
            upsyncSnapshot.StIfdId = primitives.TerminatingInputFrameId;
            upsyncSnapshot.CmdList.Clear();
        }

        public static void PreemptDownsyncSnapshotBeforeMerge(DownsyncSnapshot downsyncSnapshot, PrimitiveConsts primitives) {
            downsyncSnapshot.RefRdfId = primitives.TerminatingRenderFrameId;
            downsyncSnapshot.UnconfirmedMask = 0u;
            downsyncSnapshot.StIfdId = primitives.TerminatingInputFrameId;
            if (null != downsyncSnapshot.RefRdf) {
                PreemptRenderFrameBeforeMerge(downsyncSnapshot.RefRdf, primitives);
            }
            /*
            [REMINDER] Drop the field instead of merely preempting its contents: the holder is reused, so keeping the
            message would leave "RefStepResult != null" true after a later snapshot that carries no ref_step_result.
            The following "MergeFrom" recreates and fills it from the incoming snapshot.
            */
            downsyncSnapshot.RefStepResult = null;
            if (null != downsyncSnapshot.IfdBatch) {
                downsyncSnapshot.IfdBatch.Clear();
            }
            if (null != downsyncSnapshot.PeerUdpAddrList) {
                downsyncSnapshot.PeerUdpAddrList.Clear();
            }
            if (null != downsyncSnapshot.PeerSteamBindingList) {
                downsyncSnapshot.PeerSteamBindingList.Clear();
            }
            if (null != downsyncSnapshot.AssignedUdpTunnel) {
                downsyncSnapshot.AssignedUdpTunnel = null;
            }
            if (null != downsyncSnapshot.PrepareInfo) {
                downsyncSnapshot.PrepareInfo = null;
            }
        }

        public static void PreemptWsReqBeforeMerge(WsReq req, PrimitiveConsts primitives) {
            if (null != req.UpsyncSnapshot) {
                PreemptUpsyncSnapshotBeforeMerge(req.UpsyncSnapshot, primitives);
            }
            if (null != req.SelfParsedRdf) {
                PreemptRenderFrameBeforeMerge(req.SelfParsedRdf, primitives);
            }
            if (null != req.SerializedBarriers) {
                req.SerializedBarriers.Clear();
            }
        }

        public static void PreemptFrameLog(FrameLog log, PrimitiveConsts primitives) {
            if (null != log.Rdf) {
                PreemptRenderFrameBeforeMerge(log.Rdf, primitives);
            }
            if (null != log.UsedIfdInputList) {
                log.UsedIfdInputList.Clear();
            }

            log.UsedIfdConfirmedList = 0;
            log.UsedIfdUdpConfirmedList = 0; 
            log.TimerRdfId = 0;
            log.LcacIfdId = 0;
            log.ChaserRdfId = 0;
            log.ChaserRdfIdLowerBound = 0;
            log.ChaserStRdfId = 0;
            log.ChaserEdRdfId = 0;
            log.ChaserRdfIdLowerBoundSnatched = false;
        }

        public static void PreemptStepResult(StepResult stepResult, PrimitiveConsts primitives) {
            stepResult.AimingRayCount = 0;
            if (null != stepResult.AimingRays) {
                stepResult.AimingRays.Clear();
            }
            stepResult.FulfilledTriggersCnt = 0;
            if (null != stepResult.FulfilledTriggers) {
                stepResult.FulfilledTriggers.Clear();
            }
            stepResult.PreparedTriggerUdsCnt = 0;
            if (null != stepResult.PreparedTriggerUds) {
                stepResult.PreparedTriggerUds.Clear();
            }
        }

        public static (Skill?, BulletConfig?) FindBulletConfig(uint skillId, int skillHit, PrimitiveConsts primitives, PbSkills skills) {
            if (primitives.NoSkill == skillId) return (null, null);
            if (primitives.NoSkillHit == skillHit) return (null, null);
            if (!skills.getUnderlying().ContainsKey(skillId)) return (null, null);
            var outSkill = skills.getUnderlying()[skillId];
            if (null == outSkill.Hits || skillHit > outSkill.Hits.Count) {
                return (null, null);
            }
            var outBulletConfig = outSkill.Hits[skillHit - 1];
            return (outSkill, outBulletConfig);
        }

        public static bool IsBulletJustActive(Bullet bullet, BulletConfig bc, int currRdfId) {
            if (BulletState.Active != bullet.BlState) {
                return false;
            }
            // [WARNING] Practically a bullet might propagate for a few render frames before hitting its visually "VertMovingTrapLocalIdUponActive"!
            int visualBufferRdfCnt = 3;
            return visualBufferRdfCnt >= bullet.FramesInBlState;
        }

        public static bool IsPickableAlive(Pickable pickable, int currRdfId) {
            return 0 < pickable.RemainingLifetimeRdfCount;
        }

        public static bool IsBulletAlive(Bullet bullet, BulletConfig bc, int currRdfId) {
            if (BulletState.Vanishing == bullet.BlState) {
                return bullet.FramesInBlState < bc.VanishingAnimRdfCnt;
            }
            if (BulletState.Hit == bullet.BlState) {
                return bullet.FramesInBlState < bc.HitAnimRdfCnt;
            }
            return (currRdfId < bullet.OriginatedRenderFrameId + bc.StartupFrames + bc.ActiveFrames + bc.CooldownFrames);
        }
    }
}
