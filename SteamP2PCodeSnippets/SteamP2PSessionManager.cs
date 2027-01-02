using Google.Protobuf;
using Google.Protobuf.Collections;
using JoltCSharp;
using jtshared;
using Steamworks;
using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;
using UnityEngine;

public class SteamP2PSessionManager {

    /////////////////////////////////////////////////////////////////////////////////////////
    public const int UPSYNC_SNAPSHOT_IO_CHANNEL = 0;
    public const int DOWNSYNC_SNAPSHOT_IO_CHANNEL = 1;
    public const int DOWNSYNC_SNAPSHOT_BUFFER_BYTES = (1 << 18);
    protected const int DOWNSYNC_SNAPSHOT_BUFFER_PREALLOCATE_COUNT = 4;
    public const int UPSYNC_SNAPSHOT_BUFFER_BYTES = (1 << 14);
    protected const int UPSYNC_SNAPSHOT_BUFFER_PREALLOCATE_COUNT = 8;
    protected const int RECOVERY_PROBE_INTERVAL_MILLIS = 2000;

    public enum JoinTargetLobbyResult {
        InvalidTarget = 0,
        AlreadyInTarget = 1,
        JoinRequested = 2,
    }

    public CSteamID GetCurrentLobbyId() {
        return m_currentLobbyId;
    }

    public int GetLobbyCapacity() {
        return lobbyCapacity;
    }

    public bool GetIsCurrentLobbyOwner() {
        return m_isCurrentLobbyOwner;
    }

    public CSteamID GetCurrentLobbyOwnerId() {
        return m_currentLobbyOwnerId;
    }

    public uint GetJoinIndexInLobby(ulong ulSteamID) {
        if (null == lockedLobbyMemberUlSteamIdToJoinIndex) {
            return PbPrimitivesOverride.Instance.getUnderlying().MagicJoinIndexInvalid;
        }
        if (!lockedLobbyMemberUlSteamIdToJoinIndex.ContainsKey(ulSteamID)) {
            return PbPrimitivesOverride.Instance.getUnderlying().MagicJoinIndexInvalid;
        }
        return lockedLobbyMemberUlSteamIdToJoinIndex[ulSteamID];
    }

    public void CreateLobby(in ELobbyType lobbyType, in int maxParticipantCount, in string motivation) {
        Debug.Log($"Creating lobby with lobbyType={lobbyType}, maxParticipantCount={maxParticipantCount} due to motivation={motivation}...");
        createLobbyPending = true;
        SteamMatchmaking.CreateLobby(lobbyType, maxParticipantCount);
    }

    public void FindAvailableLobbies() {
        Debug.Log($"Searching for active lobbies for filter `{GDK_GAME_NAME_AND_VER}`=`{Application.productName}_{Application.version}`...");
        // Filter results so clients only see matches with matching metadata game strings
        SteamMatchmaking.AddRequestLobbyListStringFilter(GDK_GAME_NAME_AND_VER, $"{Application.productName}_{Application.version}", ELobbyComparison.k_ELobbyComparisonEqual);

        // Request the filtered list from Steam
        SteamAPICall_t steamCall = SteamMatchmaking.RequestLobbyList();
        m_LobbyMatchList.Set(steamCall);
    }

    public JoinTargetLobbyResult JoinTargetLobby(CSteamID targetLobbyId, in string motivation) {
        if (CSteamID.Nil == targetLobbyId) {
            Debug.LogWarning($"JoinTargetLobby ignored: targetLobbyId=Nil, motivation={motivation}.");
            return JoinTargetLobbyResult.InvalidTarget;
        }

        int lobbyMembersCnt = SteamMatchmaking.GetNumLobbyMembers(targetLobbyId);
        bool isAlreadyInTargetLobby = false;
        // Check the target lobby's members, not m_currentLobbyId: joining another room while already in one must proceed.
        for (int i = 0; i < lobbyMembersCnt; i++) {
            CSteamID memberSteamID = SteamMatchmaking.GetLobbyMemberByIndex(targetLobbyId, i);
            if (CSteamID.Nil == memberSteamID) {
                break;
            }
            if (memberSteamID == SteamUser.GetSteamID()) {
                isAlreadyInTargetLobby = true;
                break;
            }
        }

        if (isAlreadyInTargetLobby) {
            Debug.Log($"Self is already in targetLobbyId={targetLobbyId} with existingNumLobbyMembers={lobbyMembersCnt}, motivation={motivation}...");
            return JoinTargetLobbyResult.AlreadyInTarget;
        }

        Debug.Log($"Joining targetLobbyId={targetLobbyId} with motivation={motivation}...");
        lastJoinTargetLobbyId = targetLobbyId;
        SteamMatchmaking.JoinLobby(targetLobbyId);
        return JoinTargetLobbyResult.JoinRequested;
    }

    public void LeaveCurrentLobbyReentrantSafe() {
        lastJoinTargetLobbyId = CSteamID.Nil;
        createLobbyPending = false;
        if (CSteamID.Nil == m_currentLobbyId) {
            ResetPeerInactiveSnapshot();
            return;
        }

        SteamMatchmaking.LeaveLobby(m_currentLobbyId);
        Debug.Log($"Left targetLobbyId={m_currentLobbyId}");
        ResetP2PSession(map, "Proactively leaving lobby");
    }

    public static SteamP2PSessionManager Instance {
        get {
            if (null != _instance) {
                return _instance;
            }
            lock (_padLock) {
                if (null == _instance) {
                    _instance = new SteamP2PSessionManager();
                }
            }
            return _instance;
        }
    }

    private WsReq peerHolePuncher = new WsReq {
        Act = UpsyncAct.UaHolepunchPeerUdpAddr,
    };

    public void PunchPeers() {
        // [REMINDER] Helps avoid "effectively long blocking `SteamNetworkingMessages.ReceiveMessagesOnChannel`" described below due to "P2PICE". 
        EnqueSenderBuffer(peerHolePuncher.ToByteArray());
    }

    /**
    [REMINDER] The underlying "Steam GameNetworkingSockets C++ implementation" is multithreaded, but the "wrapper APIs" is still BAD to be used in Unity main thread.
                
    - The underlying C++ implementation (https://github.com/ValveSoftware/GameNetworkingSockets/blob/v1.6.1/src/steamnetworkingsockets/clientlib/steamnetworkingsockets_socketthread.cpp#L4314 -> https://github.com/ValveSoftware/GameNetworkingSockets/blob/v1.6.1/src/steamnetworkingsockets/clientlib/steamnetworkingsockets_socketthread.cpp#L3439) loops in a background pthread named "service thread"; 
                
    - "SteamNetworkingMessages.ReceiveMessagesOnChannel" is non-blocking, yet 
        -- it MIGHT IMPLICITLY ALLOCATE MEMORY AT each "messagePointers[i]" with certain placement-new tricks
        -- it occasionally takes a few hundred milliseconds, which would cause an exhausted time budget for several skipped "Update()" calls if put in "Unity main thread"

    - "SteamNetworkingMessages.SendMessageToUser" is also non-blocking in the same sense.

    Here's a piece of captured debug log in practice.
    ```
    SteamNetworkingSockets lock held for 1128.9ms

    ServiceThread
    CProcessP2PSignalFromSteamBackend
    InternalReceivedP2PSignal
    BeginFetchNetworkConfig
    P2P DestroyICENow
    BRecvCryptoHandshake
    BFinishCryptoHandshake
    CSteamNetworkConnectionP2P::CheckInitICE
    P2PICE::Init
    CConnectionTransportP2PICE::Init
    ```

    Moreover as I use "Steamworks.Constants.k_nSteamNetworkingSend_Reliable" for most cases, it's quite possible that "SteamNetworkingMessages.ReceiveMessagesOnChannel" and "SteamNetworkingMessages.SendMessageToUser" might have a race-condition for flow-control if they're called from different threads.
    */
    protected readonly struct BufferedSnapshot {
        public readonly byte[] Bytes;
        public readonly int BytesCnt;
        public readonly uint FromJoinIndex;
        public BufferedSnapshot(byte[] bytes, in int bytesCnt, in uint fromJoinIndex) {
            Bytes = bytes;
            BytesCnt = bytesCnt;
            FromJoinIndex = fromJoinIndex;
        }
    }

    // Downsync snapshots outlive the producer call in the sender and the main-thread poll queue, so a single
    // producer buffer cannot be reused directly. Slots are fixed-capacity arrays; callers carry the logical
    // length separately, and an empty free list falls back to allocation rather than blocking or dropping data.
    protected sealed class SnapshotBufferPool {
        readonly ConcurrentQueue<byte[]> freeBuffers = new ConcurrentQueue<byte[]>();
        readonly int capacity;

        public SnapshotBufferPool(in int capacity, in int preallocateCount) {
            this.capacity = capacity;
            for (int i = 0; i < preallocateCount; i++) {
                freeBuffers.Enqueue(new byte[capacity]);
            }
        }

        public byte[] Rent(in int requiredBytes) {
            if (0 >= requiredBytes) {
                return Array.Empty<byte>();
            }
            if (requiredBytes > capacity) {
                return new byte[requiredBytes];
            }
            if (freeBuffers.TryDequeue(out byte[] buffer)) {
                return buffer;
            }
            return new byte[capacity];
        }

        public void Return(byte[] buffer) {
            // Oversized fallback arrays and small lobby-chat copies are not slots of this pool.
            if (null != buffer && capacity == buffer.Length) {
                freeBuffers.Enqueue(buffer);
            }
        }
    }

    protected SnapshotBufferPool downsyncSnapshotBufferPool;
    public byte[] RentDownsyncSnapshotBuffer(in int requiredBytes) {
        if (null == downsyncSnapshotBufferPool) {
            return new byte[requiredBytes];
        }
        return downsyncSnapshotBufferPool.Rent(requiredBytes);
    }
    public void ReturnDownsyncSnapshotBuffer(byte[] buffer) {
        if (null != downsyncSnapshotBufferPool) {
            downsyncSnapshotBufferPool.Return(buffer);
        }
    }
    protected SnapshotBufferPool upsyncSnapshotBufferPool;
    public byte[] RentUpsyncSnapshotBuffer(in int requiredBytes) {
        if (null == upsyncSnapshotBufferPool) {
            return new byte[requiredBytes];
        }
        return upsyncSnapshotBufferPool.Rent(requiredBytes);
    }
    public void ReturnUpsyncSnapshotBuffer(byte[] buffer) {
        if (null != upsyncSnapshotBufferPool) {
            upsyncSnapshotBufferPool.Return(buffer);
        }
    }

    protected ConcurrentQueue<BufferedSnapshot> localDownsyncSnapshotBytesBuffer;
    public bool DequeLocalDownsyncSnapshotBytesBuffer(out byte[] recvBytes, out int bytesCnt, out uint fromJoinIndex) {
        if (localDownsyncSnapshotBytesBuffer.TryDequeue(out BufferedSnapshot snapshot)) {
            recvBytes = snapshot.Bytes;
            bytesCnt = snapshot.BytesCnt;
            fromJoinIndex = snapshot.FromJoinIndex;
            return true;
        }
        recvBytes = null;
        bytesCnt = 0;
        fromJoinIndex = 0u;
        return false;
    }
    public void ClearLocalDownsyncSnapshotBytesBuffer() {
        if (null == localDownsyncSnapshotBytesBuffer) {
            return;
        }
        while (localDownsyncSnapshotBytesBuffer.TryDequeue(out BufferedSnapshot snapshot)) {
            ReturnDownsyncSnapshotBuffer(snapshot.Bytes);
        }
    }
    public void ClearLocalUpsyncSnapshotBytesBuffer() {
        if (null == localUpsyncSnapshotBytesBuffer) {
            return;
        }
        while (localUpsyncSnapshotBytesBuffer.TryDequeue(out BufferedSnapshot snapshot)) {
            ReturnUpsyncSnapshotBuffer(snapshot.Bytes);
        }
    }
    // Called at battle teardown so a late owner self-loopback or sender enqueue cannot survive into the next
    // match on a reused MapController. Both snapshot queues and outbound send buffers are drained and returned.
    public void ClearLocalBufferedSnapshots() {
        ClearLocalDownsyncSnapshotBytesBuffer();
        if (null != ownerSignalSenderBuffer) {
            while (ownerSignalSenderBuffer.TryTake(out BufferedSnapshot pending)) {
                ReturnDownsyncSnapshotBuffer(pending.Bytes);
            }
        }
        if (null != senderBuffer) {
            while (senderBuffer.TryTake(out BufferedSnapshot pending)) {
                ReturnUpsyncSnapshotBuffer(pending.Bytes);
            }
        }
        ClearLocalUpsyncSnapshotBytesBuffer();
    }

    protected ConcurrentQueue<BufferedSnapshot> localUpsyncSnapshotBytesBuffer;
    public bool DequeLocalUpsyncSnapshotBytesBuffer(out byte[] recvBytes, out int bytesCnt, out uint fromJoinIndex) {
        if (localUpsyncSnapshotBytesBuffer.TryDequeue(out BufferedSnapshot snapshot)) {
            recvBytes = snapshot.Bytes;
            bytesCnt = snapshot.BytesCnt;
            fromJoinIndex = snapshot.FromJoinIndex;
            return true;
        }
        recvBytes = null;
        bytesCnt = 0;
        fromJoinIndex = 0u;
        return false;
    }

    // Candidates are armed only when a SessionFailure suspicion times out into TransportDisconnected. The
    // set is main-thread only (sweeper/poll/callbacks) and does not replace native state; it only decides
    // which TransportDisconnected peers get a low-rate AutoRestart probe.
    protected readonly HashSet<uint> sessionFailureRecoveryCandidateJoinIndices = new HashSet<uint>();
    // Read-only mirror for the background send task: one generation per candidate slot. Candidate writes
    // (arm/disarm/clear) stay on the main thread; the send task only Volatile.Reads this array to discard a
    // queued probe whose candidacy is gone.
    protected const int MAX_RECOVERY_CANDIDATE_SLOTS = 64; // matches native MAX_PEER_INACTIVE_REASON_SLOTS
    protected readonly int[] sessionFailureRecoveryCandidateGenerations = new int[MAX_RECOVERY_CANDIDATE_SLOTS + 1];
    // Per-battle nonce, reset in ClearSessionFailureRecoveryCandidates. It stamps queued probes so the send task
    // can drop one whose candidate was disarmed; receipt is gated by the receiver's own candidate set and the send
    // path checks IsTransportDisconnected, so a value reused across battles is harmless.
    protected int sessionFailureRecoveryCandidateGenerationCounter = 0;
    protected long lastRecoveryProbeEnqueuedAtMillis = 0;
    protected int recoveryProbeEnqueuedCount = 0;
    protected int recoveryProbeSentCount = 0;
    protected int recoveryProbeReceivedCount = 0;
    // The send task and main-thread receive poll own separate holders; sharing a WsReq across threads
    // would race.
    protected WsReq recoveryProbeSendHolder = new WsReq();
    protected WsReq recoveryProbeReceiveHolder = new WsReq();

    // Immutable copy of native peer-inactive state for background send/DEBUG jobs. The boundary is
    // deliberate: cleanup joins p2pSessionTask for only 3 s, then destroys the battle, so background
    // native reads would be a use-after-free. Deferring APP_DestroyBattle instead would also require a
    // Jolt lifecycle epoch/refcount and per-session task isolation. Keep these jobs on the snapshot.
    protected sealed class PeerInactiveSnapshot {
        public static readonly PeerInactiveSnapshot Empty = new PeerInactiveSnapshot(Array.Empty<uint>(), 0);
        readonly uint[] reasons;
        public readonly int UnavailableCount;
        internal PeerInactiveSnapshot(uint[] reasons, in int unavailableCount) {
            this.reasons = reasons;
            UnavailableCount = unavailableCount;
        }
        public uint GetReason(in uint joinIndex) {
            return (joinIndex >= 1 && joinIndex < (uint)reasons.Length) ? reasons[joinIndex] : 0u;
        }
        public bool IsTransportDisconnected(in uint joinIndex) {
            return PeerInactiveReason.TransportDisconnected == GetReason(joinIndex);
        }
        public bool IsSettled(in uint joinIndex) {
            return PeerInactiveReason.ResyncSettled == GetReason(joinIndex);
        }
    }
    protected PeerInactiveSnapshot peerInactiveSnapshot = PeerInactiveSnapshot.Empty;
    protected PeerInactiveSnapshot CapturePeerInactiveSnapshot() {
        return Volatile.Read(ref peerInactiveSnapshot);
    }
    public void ResetPeerInactiveSnapshot() {
        Volatile.Write(ref peerInactiveSnapshot, PeerInactiveSnapshot.Empty);
    }
    protected void RefreshPeerInactiveSnapshot() {
        if (null == map) {
            ResetPeerInactiveSnapshot();
            return;
        }
        int scanSlots = MAX_RECOVERY_CANDIDATE_SLOTS;
        if (null != lockedMemberIdentities) {
            scanSlots = Math.Min(scanSlots, lockedMemberIdentities.Length);
        }
        uint[] reasons = new uint[scanSlots + 1];
        int unavailableCount = 0;
        for (uint joinIndex = 1; joinIndex <= (uint)scanSlots; ++joinIndex) {
            uint reason = map.GetPeerInactiveReason(joinIndex);
            reasons[joinIndex] = reason;
            if (0u != reason) {
                ++unavailableCount;
            }
        }
        Volatile.Write(ref peerInactiveSnapshot, new PeerInactiveSnapshot(reasons, unavailableCount));
    }

    protected void ArmSessionFailureRecoveryCandidate(in uint joinIndex) {
        if (joinIndex < 1 || joinIndex > (uint)MAX_RECOVERY_CANDIDATE_SLOTS) {
            return;
        }
        if (sessionFailureRecoveryCandidateJoinIndices.Add(joinIndex)) {
            int newGeneration = ++sessionFailureRecoveryCandidateGenerationCounter;
            if (0 == newGeneration) {
                newGeneration = ++sessionFailureRecoveryCandidateGenerationCounter;
            }
            Volatile.Write(ref sessionFailureRecoveryCandidateGenerations[joinIndex], newGeneration);
        }
    }

    protected bool DisarmSessionFailureRecoveryCandidate(in uint joinIndex) {
        if (!sessionFailureRecoveryCandidateJoinIndices.Contains(joinIndex)) {
            return false;
        }
        if (joinIndex >= 1 && joinIndex <= (uint)MAX_RECOVERY_CANDIDATE_SLOTS) {
            Volatile.Write(ref sessionFailureRecoveryCandidateGenerations[joinIndex], 0);
        }
        sessionFailureRecoveryCandidateJoinIndices.Remove(joinIndex);
        return true;
    }

    protected void ClearSessionFailureRecoveryCandidates() {
        foreach (uint joinIndex in sessionFailureRecoveryCandidateJoinIndices) {
            if (joinIndex >= 1 && joinIndex <= (uint)MAX_RECOVERY_CANDIDATE_SLOTS) {
                Volatile.Write(ref sessionFailureRecoveryCandidateGenerations[joinIndex], 0);
            }
        }
        sessionFailureRecoveryCandidateJoinIndices.Clear();
        // Reset the nonce each battle so it is bounded by the arm count within one battle and cannot overflow. A
        // stale queued probe from a previous battle (which teardown normally drains) would at worst cause a harmless
        // extra probe, because receipt is gated by the receiver's own candidate set.
        sessionFailureRecoveryCandidateGenerationCounter = 0;
    }

    // Clear stale peer-availability state after a rejoin that bypassed the onLobbyEntered success path: a late
    // LobbyEnter_t success retired by the deadline, or an AlreadyInTarget resume. Mirrors the inline cleanup in
    // onLobbyEntered (C# suspicion + recovery candidates + native inactive mask + snapshot).
    public void ClearPeerAvailabilityAfterRejoin(in string motivation) {
        suspectedDisconnectingSinceTick.Clear();
        ClearSessionFailureRecoveryCandidates();
        if (null != map) {
            map.ClearAllPeerInactive(motivation);
        } else {
            ResetPeerInactiveSnapshot();
        }
    }

    // Low-rate recovery attempt for peers whose SessionFailure suspicion timed out into TransportDisconnected.
    // Main thread only: decide candidates/interval and enqueue serialized probes into the upsync send
    // queue; the existing "send" task matches each probe's generation against its candidate mirror and
    // sends on channel 0.
    public void MaybeEnqueRecoveryProbes() {
        if (0 == sessionFailureRecoveryCandidateJoinIndices.Count || null == lockedMemberIdentities || null == lockedLobbyMemberBindings) {
            return;
        }
        long nowTick = NowMonotonicMillis();
        if (nowTick - lastRecoveryProbeEnqueuedAtMillis < RECOVERY_PROBE_INTERVAL_MILLIS) {
            return;
        }
        var candidates = new List<uint>(sessionFailureRecoveryCandidateJoinIndices);
        bool enqueuedAny = false;
        foreach (uint joinIndex in candidates) {
            if (!IsPeerTransportDisconnected(joinIndex)) {
                DisarmSessionFailureRecoveryCandidate(joinIndex);
                continue;
            }
            if (joinIndex < 1 || joinIndex > lockedMemberIdentities.Length || joinIndex > (uint)MAX_RECOVERY_CANDIDATE_SLOTS) {
                DisarmSessionFailureRecoveryCandidate(joinIndex);
                continue;
            }
            int probeGeneration = Volatile.Read(ref sessionFailureRecoveryCandidateGenerations[joinIndex]);
            if (0 == probeGeneration) {
                DisarmSessionFailureRecoveryCandidate(joinIndex);
                continue;
            }
            if (SteamUser.GetSteamID() == lockedMemberIdentities[joinIndex - 1].GetSteamID()) {
                continue;
            }
            EnqueRecoveryProbe(probeGeneration);
            ++recoveryProbeEnqueuedCount;
            enqueuedAny = true;
            Debug.Log($"[PROBE] enqueued recovery probe for peerJoinIndex={joinIndex}, generation={probeGeneration} (enqueuedCnt={recoveryProbeEnqueuedCount}, candidates={sessionFailureRecoveryCandidateJoinIndices.Count})");
        }
        if (enqueuedAny) {
            lastRecoveryProbeEnqueuedAtMillis = nowTick;
        }
    }

    // Recovery probes serialize a WsReq as [0x18, UA_RECOVERY_PROBE, 0x08, varint(seq_no)]. Protobuf
    // field order is unconstrained, so writing Act first gives send/receive a fixed two-byte prefix
    // that distinguishes probes from normal upsync payloads without parsing every WsReq. seq_no carries
    // the sender-local candidate generation: send compares it with its candidate mirror, while the
    // receiver only logs it.
    protected const byte RECOVERY_PROBE_ACT_FIELD_TAG = 0x18; // field 3 (act), varint wire type
    protected const byte RECOVERY_PROBE_SEQ_NO_FIELD_TAG = 0x08; // field 1 (seq_no), varint wire type

    protected static bool IsRecoveryProbePayload(byte[] payload, in int bytesCnt) {
        return null != payload
            && bytesCnt >= 2
            && RECOVERY_PROBE_ACT_FIELD_TAG == payload[0]
            && (byte)UpsyncAct.UaRecoveryProbe == payload[1];
    }

    protected static int RecoveryProbeVarintSize(in uint value) {
        int size = 1;
        for (uint remaining = value >> 7; remaining > 0u; remaining >>= 7) {
            ++size;
        }
        return size;
    }

    protected static byte[] BuildRecoveryProbePayload(in uint sequenceNo) {
        int payloadLength = 3 + RecoveryProbeVarintSize(sequenceNo);
        byte[] payload = new byte[payloadLength];
        payload[0] = RECOVERY_PROBE_ACT_FIELD_TAG;
        payload[1] = (byte)UpsyncAct.UaRecoveryProbe;
        payload[2] = RECOVERY_PROBE_SEQ_NO_FIELD_TAG;
        int writeIndex = 3;
        uint value = sequenceNo;
        while (value >= 0x80u) {
            payload[writeIndex++] = (byte)(value | 0x80u);
            value >>= 7;
        }
        payload[writeIndex] = (byte)value;
        return payload;
    }

    protected static bool TryParseRecoveryProbeSeqNo(byte[] payload, in int bytesCnt, ref WsReq holder, out uint sequenceNo) {
        sequenceNo = 0u;
        if (!IsRecoveryProbePayload(payload, bytesCnt)) {
            return false;
        }
        try {
            holder.SeqNo = 0u;
            holder.Act = UpsyncAct.UaNone;
            holder.MergeFrom(payload, 0, bytesCnt);
        } catch (InvalidProtocolBufferException) {
            holder = new WsReq();
            return false;
        }
        // The prefix fixes Act and the SeqNo tag; extra bytes are not a canonical probe, so reset the
        // holder instead of carrying unknown fields into later parses.
        if (UpsyncAct.UaRecoveryProbe != holder.Act
            || 0u == holder.SeqNo
            || bytesCnt != (3 + RecoveryProbeVarintSize(holder.SeqNo))) {
            holder = new WsReq();
            return false;
        }
        sequenceNo = holder.SeqNo;
        return true;
    }

    protected BlockingCollection<BufferedSnapshot> senderBuffer;
    public void EnqueSenderBuffer(in byte[] bytes) {
        EnqueSenderBuffer(bytes, bytes.Length);
    }

    public void EnqueSenderBuffer(in byte[] bytes, in int bytesCnt) {
        senderBuffer.Add(new BufferedSnapshot(bytes, bytesCnt, 0u));
    }

    public void EnqueRecoveryProbe(in int probeGeneration) {
        byte[] probePayload = BuildRecoveryProbePayload((uint)probeGeneration);
        senderBuffer.Add(new BufferedSnapshot(probePayload, probePayload.Length, 0u));
    }

    protected BlockingCollection<BufferedSnapshot> ownerSignalSenderBuffer;

    public void EnqueOwnerSignalSenderBuffer(in byte[] bytes, in int bytesCnt) {
        ownerSignalSenderBuffer.Add(new BufferedSnapshot(bytes, bytesCnt, 0u));
    }

    protected int sendBufferReadTimeoutMillis = 512;
    protected uint localSeqNo = 0;

    public void ResetP2PSession(in SteamOnlineMapController theMap, in string motivation) {
        map = theMap;
        localSeqNo = 0;

        closeSessionsWithLockedLobbyMembers($"ResetP2PSession/{motivation}"); // [REMINDER] Such that there's no backlogged messages upon network switch
        clearPassiveCallbacks();
        m_currentLobbyId = CSteamID.Nil;
        lastJoinTargetLobbyId = CSteamID.Nil;
        createLobbyPending = false;
        m_currentLobbyOwnerId = CSteamID.Nil;
        m_isCurrentLobbyOwner = false;
        m_lobbyMemberBindings = null;
        lockedLobbyMemberBindings = null;
        lockedMemberIdentities = null;
        lockedLobbyMemberUlSteamIdToJoinIndex = null;

        ClearLocalBufferedSnapshots();
        suspectedDisconnectingSinceTick.Clear();
        ClearSessionFailureRecoveryCandidates();
        // A mid-battle rejoin does not run "ResetStartRdf"; clear the native bits and reasons together so the
        // peer is not left inactive while the C# availability state says it is available.
        if (null != map) {
            map.ClearAllPeerInactive($"ResetP2PSession/{motivation}");
        } else {
            ResetPeerInactiveSnapshot();
        }

        setPassiveCallbacks();

        Debug.Log($"{motivation}: Called `ResetP2PSession` at thread ud={Thread.CurrentThread.ManagedThreadId}.");
    }

    public async Task OpenSession(CancellationToken sessionCancellationToken, CancellationTokenSource sessionCancellationTokenSource) {
        try {
            ++localSeqNo;
            Debug.Log($"OpenSession#1: thread ud={Thread.CurrentThread.ManagedThreadId}...");
            await Task.WhenAll(
                Task.Run(async () => send(sessionCancellationToken, sessionCancellationTokenSource))
                , Task.Run(async () => ownerSignalSend(sessionCancellationToken, sessionCancellationTokenSource))
                , Task.Run(async () => downsyncSnapshotRecv(sessionCancellationToken, sessionCancellationTokenSource))
                , Task.Run(async () => upsyncSnapshotRecv(sessionCancellationToken, sessionCancellationTokenSource))
            );
            Debug.Log($"All p2pSession tasks are ended @localSeqNo={localSeqNo}.");
        } catch (Exception ex) {
            Debug.LogError($"Error opening p2pSession @localSeqNo={localSeqNo}: {ex}");
        }
    }

    /////////////////////////////////////////////////////////////////////////////////////////
    protected SteamOnlineMapController map;
    protected CallResult<LobbyMatchList_t> m_LobbyMatchList;

    protected Callback<LobbyCreated_t> m_LobbyCreated;
    protected Callback<LobbyEnter_t> m_LobbyEntered;

    protected Callback<LobbyDataUpdate_t> m_LobbyDataUpdated;
    protected Callback<LobbyKicked_t> m_LobbyKicked;

    protected Callback<LobbyChatUpdate_t> m_LobbyChatUpdated;
    protected Callback<LobbyChatMsg_t> m_LobbyChatMsg;

    protected Callback<SteamNetworkingMessagesSessionRequest_t> m_SessionRequestCallback;
    protected Callback<SteamNetworkingMessagesSessionFailed_t> m_SessionFailedCallback;
    protected Callback<SteamNetConnectionStatusChangedCallback_t> m_connectionStatusChangedCallback;

    protected CSteamID m_currentLobbyId = CSteamID.Nil;
    protected CSteamID lastJoinTargetLobbyId = CSteamID.Nil; // the pending "JoinLobby" target, cleared when "LobbyEnter_t" consumes it (success or failure) or the attempt is abandoned (leave/reset), so a stale callback can be told apart from the current attempt
    protected bool createLobbyPending = false; // a "CreateLobby" is in flight: its self-enter "LobbyEnter_t" may arrive before "onLobbyCreated"
    protected CSteamID m_currentLobbyOwnerId = CSteamID.Nil;
    protected bool m_isCurrentLobbyOwner = false;
    protected string GDK_HOST_PLAYER_NAME = "HPN";
    protected string GDK_GAME_NAME_AND_VER = "GNV";
    protected string GDK_CH_SPECIES = "CHS";
    protected int lobbyCapacity = 2;
    protected SteamBinding[] m_lobbyMemberBindings;
    protected SteamBinding[] lockedLobbyMemberBindings;
    protected SteamNetworkingIdentity[] lockedMemberIdentities;
    protected Dictionary<ulong, uint> lockedLobbyMemberUlSteamIdToJoinIndex;
    public enum PeerDisconnectCause : byte {
        LobbyChatUpdate = 1,
        SessionFailure = 2,
        ResyncNoAck = 3,
    }

    // Availability state (inactive bit + opaque reason) lives natively; these helpers just decode the
    // JoltCSharp.PeerInactiveReason table in JoltCSharpBindings.cs. No C# availability dictionaries or lock.
    protected uint GetPeerInactiveReason(in uint joinIndex) {
        return null != map ? map.GetPeerInactiveReason(joinIndex) : 0u;
    }
    protected bool IsPeerTransportDisconnected(in uint joinIndex) {
        return PeerInactiveReason.TransportDisconnected == GetPeerInactiveReason(joinIndex);
    }
    public int GetDisconnectedPeerJoinIndicesCount() {
        return null != map ? map.CountPeersWithInactiveReason(PeerInactiveReason.TransportDisconnected) : 0;
    }
    public bool IsPeerDisconnected(in uint joinIndex) {
        return IsPeerTransportDisconnected(joinIndex);
    }

    public int GetSettledPeerJoinIndicesCount() {
        return null != map ? map.CountPeersWithInactiveReason(PeerInactiveReason.ResyncSettled) : 0;
    }
    public int GetUnavailablePeerJoinIndicesCount() {
        return null != map ? map.GetInactivePeerCount() : 0;
    }
    public bool IsPeerSettled(in uint joinIndex) {
        return PeerInactiveReason.ResyncSettled == GetPeerInactiveReason(joinIndex);
    }

    protected readonly struct SuspectedDisconnectInfo {
        public readonly long SinceTick;
        public readonly PeerDisconnectCause Cause;
        public SuspectedDisconnectInfo(in long sinceTick, in PeerDisconnectCause cause) {
            SinceTick = sinceTick;
            Cause = cause;
        }
    }

    // A session failure is not a peer leave. The native "TransportDisconnected" reason also silences sends, which
    // would silence the "AutoRestartBrokenSession" retry that is supposed to re-run ICE. A failed session therefore
    // lands here first: still transmitted to, with no native inactive bit, until it either answers or times out in
    // "SteamOnlineMapController"; the cause decides whether that timeout marks the peer ResyncSettled for free-run or
    // TransportDisconnected. All mutation is main-thread now (sweeper, lobby callbacks, main-thread snapshot poll);
    // kept concurrent because the DEBUG RESYNC-TRACE in downsyncSnapshotRecv reads it from the receive task.
    protected ConcurrentDictionary<uint, SuspectedDisconnectInfo> suspectedDisconnectingSinceTick = new ConcurrentDictionary<uint, SuspectedDisconnectInfo>();

    // Monotonic millisecond clock for the suspicion window. "Environment.TickCount64" does not exist in Unity's
    // netstandard profile, and "System.Diagnostics" is spelled out because importing it would make "Debug" ambiguous.
    public static long NowMonotonicMillis() {
        return (long)(System.Diagnostics.Stopwatch.GetTimestamp() * 1000.0 / System.Diagnostics.Stopwatch.Frequency);
    }

    public bool MarkPeerSuspectedDisconnecting(in uint peerJoinIndex, in PeerDisconnectCause cause, in string motivation) {
        long nowTick = NowMonotonicMillis();
        if (suspectedDisconnectingSinceTick.TryAdd(peerJoinIndex, new SuspectedDisconnectInfo(nowTick, cause))) {
            Debug.Log($"[SUSPECT] peerJoinIndex={peerJoinIndex} suspectedDisconnecting since={nowTick}ms, cause={cause}: {motivation}");
            return true;
        }
        // ResyncNoAck takes precedence when both signals fire: the dead-man switch runs every braked
        // FixedUpdate, so a later SessionFailure must not demote the cause to the transport-disconnected
        // + probe timeout path. This is delay-settlement, not a one-way trap: regular upsync
        // (RemoveDisconnectedRecord) and regular downsync (ClearInBattleUnavailableOnInboundTraffic)
        // both clear ResyncNoAck suspicion/ResyncSettled, while a recovery probe is candidate-gated and
        // clears neither. The cause stays ResyncNoAck only until recovery or timeout settles it.
        if (PeerDisconnectCause.ResyncNoAck == cause
            && suspectedDisconnectingSinceTick.TryGetValue(peerJoinIndex, out SuspectedDisconnectInfo existing)
            && PeerDisconnectCause.ResyncNoAck != existing.Cause) {
            var upgraded = new SuspectedDisconnectInfo(existing.SinceTick, cause);
            if (suspectedDisconnectingSinceTick.TryUpdate(peerJoinIndex, upgraded, existing)) {
                Debug.Log($"[SUSPECT] peerJoinIndex={peerJoinIndex} suspicion cause upgraded from {existing.Cause} to {cause}: {motivation}");
            }
        }
        return false;
    }

    public bool ClearSuspectedDisconnecting(in uint peerJoinIndex, in string motivation) {
        if (suspectedDisconnectingSinceTick.TryRemove(peerJoinIndex, out SuspectedDisconnectInfo info)) {
            long elapsedMillis = NowMonotonicMillis() - info.SinceTick;
            Debug.Log($"[SUSPECT] peerJoinIndex={peerJoinIndex} suspectedDisconnecting cleared after {elapsedMillis}ms (since={info.SinceTick}ms, cause={info.Cause}): {motivation}");
            return true;
        }
        return false;
    }

    // Atomic "take": the sweeper claims an entry before acting on it, so a "ClearSuspectedDisconnecting" from the
    // main-thread snapshot poll/callbacks either wins the race outright or is left with nothing to clear -- it can
    // never be overwritten by a forfeit that was decided from a stale snapshot.
    public bool TryClaimSuspectedDisconnecting(in uint peerJoinIndex, out long sinceTick, out PeerDisconnectCause cause) {
        if (suspectedDisconnectingSinceTick.TryRemove(peerJoinIndex, out SuspectedDisconnectInfo info)) {
            sinceTick = info.SinceTick;
            cause = info.Cause;
            return true;
        }
        sinceTick = 0;
        cause = PeerDisconnectCause.SessionFailure;
        return false;
    }

    public void RestoreSuspectedDisconnecting(in uint peerJoinIndex, in long sinceTick, in PeerDisconnectCause cause) {
        suspectedDisconnectingSinceTick.TryAdd(peerJoinIndex, new SuspectedDisconnectInfo(sinceTick, cause));
    }

    public uint[] GetSuspectedDisconnectingPeerJoinIndices() {
        if (suspectedDisconnectingSinceTick.IsEmpty) {
            return Array.Empty<uint>();
        }
        var keys = new uint[suspectedDisconnectingSinceTick.Count];
        int i = 0;
        foreach (var kv in suspectedDisconnectingSinceTick) {
            keys[i++] = kv.Key;
        }
        return keys;
    }

    // An inbound packet can clear the native state between the transition and the close. Re-probe first so a
    // recovered peer keeps its live session. A recovery landing after this probe can still close the session,
    // but the resulting "active + closed" state is transient: sends are enabled and AutoRestart rebuilds it.
    protected bool ClosePeerSessionIfStillInactive(in uint peerJoinIndex, in string motivation, out CSteamID closedSteamId) {
        closedSteamId = CSteamID.Nil;
        if (0u == GetPeerInactiveReason(peerJoinIndex)) {
            Debug.Log($"Skipped closing SteamNetworkingMessages session for peerJoinIndex={peerJoinIndex}: peer became active before close: {motivation}");
            return false;
        }
        if (null == lockedMemberIdentities || peerJoinIndex < 1 || peerJoinIndex > lockedMemberIdentities.Length) {
            return false;
        }
        var single = lockedMemberIdentities[peerJoinIndex - 1];
        SteamNetworkingMessages.CloseSessionWithUser(ref single);
        closedSteamId = single.GetSteamID();
        return true;
    }

    public bool AddDisconnectedRecord(in uint peerJoinIndex, in PeerDisconnectCause cause, in string motivation) {
        if (null == map) {
            return false;
        }
        if (PeerDisconnectCause.SessionFailure != cause) {
            DisarmSessionFailureRecoveryCandidate(peerJoinIndex);
        }
        ulong oldState = map.TrySetPeerInactive(peerJoinIndex, PeerInactiveReason.TransportDisconnected);
        if (PeerInactiveState.Invalid == oldState) {
            return false;
        }
        bool oldInactive = PeerInactiveState.WasInactive(oldState);
        uint oldReason = PeerInactiveState.GetReason(oldState);
        if (PeerInactiveReason.TransportDisconnected == oldReason) {
            return false; // Already transport-disconnected.
        }
        RefreshPeerInactiveSnapshot();
        bool replacedSettled = (PeerInactiveReason.ResyncSettled == oldReason);
        if (PeerDisconnectCause.SessionFailure == cause) {
            ArmSessionFailureRecoveryCandidate(peerJoinIndex);
            Debug.LogWarning($"[PROBE] armed recovery probe for peerJoinIndex={peerJoinIndex} (cause={cause}): {motivation}");
        }
        ClearSuspectedDisconnecting(peerJoinIndex, $"AddDisconnectedRecord/{motivation}");
        // Also reached from the "suspectedDisconnecting" timeout, where the member arrays can already be released.
        bool closedSession = ClosePeerSessionIfStillInactive(peerJoinIndex, $"AddDisconnectedRecord/{motivation}", out CSteamID closedSteamId);
        if (replacedSettled) {
            Debug.LogWarning($"[SETTLE] peerJoinIndex={peerJoinIndex} replaced resync-settled state with transport-disconnected so sends are gated; {motivation}");
        }
        if (closedSession) {
            Debug.Log($"Closed SteamNetworkingMessages session with {closedSteamId}, peerJoinIndex={peerJoinIndex}: AddDisconnectedRecord/{motivation} (cause={cause}, wasInactive={oldInactive}, oldReason={oldReason})");
        }
        return true;
    }

    public bool MarkPeerSettled(in uint peerJoinIndex, in PeerDisconnectCause cause, in string motivation) {
        if (null == map) {
            return false;
        }
        DisarmSessionFailureRecoveryCandidate(peerJoinIndex);
        ulong oldState = map.TrySetPeerInactive(peerJoinIndex, PeerInactiveReason.ResyncSettled);
        if (PeerInactiveState.Invalid == oldState) {
            return false;
        }
        bool oldInactive = PeerInactiveState.WasInactive(oldState);
        uint oldReason = PeerInactiveState.GetReason(oldState);
        if (PeerInactiveReason.ResyncSettled == oldReason) {
            return false; // Already resync-settled.
        }
        RefreshPeerInactiveSnapshot();
        bool removedDisconnected = (PeerInactiveReason.TransportDisconnected == oldReason);
        ClearSuspectedDisconnecting(peerJoinIndex, $"MarkPeerSettled/{motivation}");
        // Also reached from the "suspectedDisconnecting" timeout, where the member arrays can already be released.
        bool closedSession = ClosePeerSessionIfStillInactive(peerJoinIndex, $"MarkPeerSettled/{motivation}", out CSteamID closedSteamId);
        if (removedDisconnected) {
            Debug.LogWarning($"[SETTLE] peerJoinIndex={peerJoinIndex} replaced transport-disconnected state with resync-settled so sends stay enabled while settled");
        }
        if (closedSession) {
            Debug.Log($"Closed stale SteamNetworkingMessages session with {closedSteamId}, peerJoinIndex={peerJoinIndex}: MarkPeerSettled/{motivation}");
        }
        Debug.LogWarning($"[SETTLE] peerJoinIndex={peerJoinIndex} cause={cause}: closed stale session, sends/AutoRestart stay enabled, inactive mask applied and peer counted as unavailable (wasInactive={oldInactive}, oldReason={oldReason}); {motivation}");
#if DEBUG
        int settledCount = GetSettledPeerJoinIndicesCount();
        int disconnectedCount = GetDisconnectedPeerJoinIndicesCount();
        int suspectedCount = suspectedDisconnectingSinceTick.Count;
        long battleState = map.GetBattleState();
        Debug.Log($"[RESYNC-TRACE] MarkPeerSettled peerJoinIndex={peerJoinIndex} cause={cause}: settled={settledCount}, disconnected={disconnectedCount}, suspected={suspectedCount}, battleState={battleState}");
#endif
        return true;
    }

    // Downsync is owner-gated, so a message arriving here only clears the in-battle unavailable state; a genuine
    // lobby-leave reason (TransportDisconnected) stays until its own evidence rules clear it.
    public bool ClearInBattleUnavailableOnInboundTraffic(in uint peerJoinIndex, in string motivation) {
        bool hadSuspicion = ClearSuspectedDisconnecting(peerJoinIndex, motivation);
        bool hadSettled = false;
        bool oldInactive = false;
        uint oldReason = 0u;
        if (null != map) {
            ulong oldState = map.TryClearPeerInactive(peerJoinIndex, PeerInactiveReason.ResyncSettled);
            if (PeerInactiveState.Invalid != oldState) {
                oldInactive = PeerInactiveState.WasInactive(oldState);
                oldReason = PeerInactiveState.GetReason(oldState);
                hadSettled = (PeerInactiveReason.ResyncSettled == oldReason);
            }
        }
        if (hadSettled) {
            RefreshPeerInactiveSnapshot();
        }
        if (!hadSettled && !hadSuspicion) {
            return false;
        }
        Debug.Log($"Peer joinIndex={peerJoinIndex} in-battle unavailable state cleared (settled={hadSettled}, wasInactive={oldInactive}, reason={oldReason}, suspected={hadSuspicion}): {motivation}");
        return true;
    }

    public bool RemoveDisconnectedRecord(in uint joinIndex, in string motivation) {
        // Any inbound traffic proves the link is back, so a suspicion left by an earlier session failure ends
        // here too. Called from the main-thread snapshot poll and session/lobby callbacks.
        bool hadSuspicion = ClearSuspectedDisconnecting(joinIndex, motivation);
        DisarmSessionFailureRecoveryCandidate(joinIndex);
        if (null == map) {
            return false;
        }
        ulong oldState = map.TryClearPeerInactive(joinIndex, PeerInactiveReason.Any);
        if (PeerInactiveState.Invalid == oldState) {
            return false;
        }
        bool oldInactive = PeerInactiveState.WasInactive(oldState);
        uint oldReason = PeerInactiveState.GetReason(oldState);
        if (0u == oldReason) {
            return false;
        }
        RefreshPeerInactiveSnapshot();
        if (PeerInactiveReason.TransportDisconnected == oldReason) {
            Debug.Log($"Peer joinIndex={joinIndex} is removed from transport-disconnected state: {motivation} (wasInactive={oldInactive}, suspected={hadSuspicion})");
        } else {
            Debug.Log($"Peer joinIndex={joinIndex} settled in-battle state removed: {motivation} (wasInactive={oldInactive}, reason={oldReason}, suspected={hadSuspicion})");
        }
        return true;
    }

    // Probe receipt is recovery evidence only for a peer still in the SessionFailure candidate set. A probe
    // sent just before that peer left the lobby must not clear the TransportDisconnected set by lobby-left;
    // TransportDisconnected is shared by both causes, so the candidate set is the discriminator. Main thread only.
    // ResyncNoAck/ResyncSettled peers are not candidates, so probes never clear them; regular
    // upsync/downsync are their recovery paths.
    public bool HandleRecoveryProbeInbound(in uint joinIndex, in string motivation) {
        if (!DisarmSessionFailureRecoveryCandidate(joinIndex)) {
            Debug.Log($"Ignored stale recovery probe from peerJoinIndex={joinIndex} (not a SessionFailure candidate): {motivation}");
            return false;
        }
        bool hadSuspicion = ClearSuspectedDisconnecting(joinIndex, motivation);
        if (null == map) {
            return false;
        }
        ulong oldState = map.TryClearPeerInactive(joinIndex, PeerInactiveReason.TransportDisconnected);
        if (PeerInactiveState.Invalid == oldState) {
            return false;
        }
        bool oldInactive = PeerInactiveState.WasInactive(oldState);
        uint oldReason = PeerInactiveState.GetReason(oldState);
        if (PeerInactiveReason.TransportDisconnected != oldReason) {
            return false;
        }
        RefreshPeerInactiveSnapshot();
        Debug.Log($"Peer joinIndex={joinIndex} recovered from session-failure disconnect: {motivation} (wasInactive={oldInactive}, reason={oldReason}, suspected={hadSuspicion})");
        return true;
    }

    // Probes are routed by their fixed prefix before the normal inbound path can clear transport state.
    // True means the payload was a probe even when malformed or ignored, so it must never reach native.
    public bool TryHandleRecoveryProbeInbound(byte[] payload, in int bytesCnt, in uint fromJoinIndex, in string motivation) {
        if (!IsRecoveryProbePayload(payload, bytesCnt)) {
            return false;
        }
        if (0u == fromJoinIndex) {
            Debug.LogWarning("[PROBE] ignored recovery probe with invalid sender joinIndex");
            return true;
        }
        if (!TryParseRecoveryProbeSeqNo(payload, bytesCnt, ref recoveryProbeReceiveHolder, out uint probeSeqNo)) {
            Debug.LogWarning($"[PROBE] ignored malformed recovery probe from peerJoinIndex={fromJoinIndex}");
            return true;
        }
        ++recoveryProbeReceivedCount;
        Debug.Log($"[PROBE] received recovery probe from peerJoinIndex={fromJoinIndex}, generation={probeSeqNo} (receivedCnt={recoveryProbeReceivedCount})");
        HandleRecoveryProbeInbound(fromJoinIndex, $"{motivation}/recoveryProbe");
        return true;
    }

    // Receiving buffer for one raw lobby-chat message. Reference snapshots no longer travel over lobby chat
    // (the 4 KiB limit was the original failure); they use the P2P "ownerSignalSend" channel instead.
    protected const int MAX_DOWNSYNC_SNAPSHOT_BYTES = (1 << 14);
    protected byte[] chatRecvBuff = new byte[MAX_DOWNSYNC_SNAPSHOT_BYTES];
    public void SetLockedLobbyMemberBindingsWhenWaiting(RepeatedField<SteamBinding> lockedLobbyMemberBindingsFromOwner) {
        int cap = (lockedLobbyMemberBindingsFromOwner.Count < lobbyCapacity ? lockedLobbyMemberBindingsFromOwner.Count : lobbyCapacity);
        lockedLobbyMemberBindings = new SteamBinding[cap];
        lockedMemberIdentities = new SteamNetworkingIdentity[cap];
        lockedLobbyMemberUlSteamIdToJoinIndex = new Dictionary<ulong, uint>();
        for (int i = 0; i < cap; i++) {
            lockedLobbyMemberBindings[i] = lockedLobbyMemberBindingsFromOwner[i].Clone();
            lockedMemberIdentities[i] = new SteamNetworkingIdentity();
            lockedMemberIdentities[i].SetSteamID64(lockedLobbyMemberBindings[i].UlSteamId);
            lockedLobbyMemberUlSteamIdToJoinIndex[lockedLobbyMemberBindings[i].UlSteamId] = (uint)(i + 1);
        }
        if (null != map) {
            map.OnLobbyMembersUpdatedWhenWaiting(lockedLobbyMemberBindings, "SetLockedLobbyMemberBindingsWhenWaiting");
        }
    }

    protected int updateMemberBindings() {
        int effLobbyMemberCnt = 0;
        m_lobbyMemberBindings = new SteamBinding[lobbyCapacity];
        int lobbyMembersCnt = (CSteamID.Nil == m_currentLobbyId ? 0 : SteamMatchmaking.GetNumLobbyMembers(m_currentLobbyId));
        //Debug.Log($"There're {lobbyMembersCnt} members in lobby {m_currentLobbyId}");
        for (int i = 0; i < lobbyMembersCnt; i++) {
            CSteamID memberSteamID = SteamMatchmaking.GetLobbyMemberByIndex(m_currentLobbyId, i);
            if (CSteamID.Nil == memberSteamID) {
                break;
            }
            uint chSpeciesId = PbPrimitivesOverride.SPECIES_NONE_CH;
            string chSpeciesIdStr = SteamMatchmaking.GetLobbyMemberData(m_currentLobbyId, memberSteamID, GDK_CH_SPECIES);
            if (!uint.TryParse(chSpeciesIdStr, out chSpeciesId)) {
                Debug.LogError($"Error parsing chSpeciesIdStr={chSpeciesIdStr}");
            }
            m_lobbyMemberBindings[i] = new SteamBinding {
                UlSteamId = memberSteamID.m_SteamID,
                ChSpeciesId = chSpeciesId,
            };
            //Debug.Log($"JoinIndex={i+1} having chSpeciesId={chSpeciesId} in lobby {m_currentLobbyId}");
            ++effLobbyMemberCnt;
        }

        //Debug.Log($"Counted effLobbyMemberCnt={effLobbyMemberCnt} in lobby {m_currentLobbyId}");
        for (int j = effLobbyMemberCnt; j < lobbyCapacity; j++) {
            m_lobbyMemberBindings[j] = new SteamBinding {
                UlSteamId = CSteamID.Nil.m_SteamID,
                ChSpeciesId = PbPrimitivesOverride.SPECIES_NONE_CH,
            };
        }

        return effLobbyMemberCnt;
    }

    protected virtual void onLobbyMatchList(LobbyMatchList_t callback, bool bIOFailure) {
        if (bIOFailure) {
            Debug.LogError("Lobby match list query failed due to a critical network I/O error.");
            return;
        }
        Debug.Log($"Found {callback.m_nLobbiesMatching} lobbies.");

        if (0 < callback.m_nLobbiesMatching) {
            // Loop through the results and join the first valid match found
            for (int i = 0; i < callback.m_nLobbiesMatching; i++) {
                CSteamID lobbyId = SteamMatchmaking.GetLobbyByIndex(i);
                string hostName = SteamMatchmaking.GetLobbyData(lobbyId, GDK_HOST_PLAYER_NAME);
                Debug.Log($"Attempting to join lobby hosted by: {hostName}");
                JoinTargetLobby(lobbyId, "###Found available hosted lobby###");
                break; // Stop loop after choosing a lobby
            }
        } else {
            CreateLobby(ELobbyType.k_ELobbyTypePublic, lobbyCapacity, "###No available lobby###");
        }
    }

    // Adopt a lobby's ownership state: the owner may have migrated while this client was outside the lobby (e.g.
    // during a rejoin timeout), so re-query it instead of trusting the stale m_currentLobbyOwnerId.
    private void AdoptLobbyOwnership(in CSteamID lobbyId) {
        m_currentLobbyId = lobbyId;
        CSteamID lobbyOwner = SteamMatchmaking.GetLobbyOwner(lobbyId);
        m_currentLobbyOwnerId = lobbyOwner;
        m_isCurrentLobbyOwner = (m_currentLobbyOwnerId == SteamUser.GetSteamID());
    }

    protected void onLobbyEntered(LobbyEnter_t callback) {
        EChatRoomEnterResponse resp = (EChatRoomEnterResponse)((int)callback.m_EChatRoomEnterResponse);
        var battleState = map.GetBattleState();
        CSteamID targetLobbyId = new CSteamID(callback.m_ulSteamIDLobby);
        if (EChatRoomEnterResponse.k_EChatRoomEnterResponseSuccess == resp) {
            if (PbPrimitivesOverride.ROOM_STATE_FRONTEND_AWAITING_MANUAL_REJOIN == battleState) {
                // LobbyEnter_t carries no request id: only a success for the retired rejoin target (or the current
                // lobby) may refresh ownership; an unrelated pending request (older join, pending creation) must not
                // switch m_currentLobbyId/ownership away from the battle lobby.
                bool matchesRetiredRejoin = (CSteamID.Nil != lastJoinTargetLobbyId && lastJoinTargetLobbyId == targetLobbyId)
                    || m_currentLobbyId == targetLobbyId;
                if (!matchesRetiredRejoin) {
                    Debug.LogWarning($"###Ignoring stale LobbyEnter_t success for targetLobbyId={targetLobbyId} at battleState={battleState} (unrelated lobby), currentLobbyId={m_currentLobbyId}, lastJoinTargetLobbyId={lastJoinTargetLobbyId}###");
                    return;
                }
                // The rejoin attempt already timed out (or failed) and the player is being prompted. A late success
                // for the retired target must not half-adopt the lobby: OnLobbyEntered has no AWAITING_MANUAL_REJOIN
                // branch, so the P2P session task would never be restarted. Refresh ownership + clear stale peer
                // availability (the client is back in the lobby) so the later manual Rejoin resumes cleanly.
                lastJoinTargetLobbyId = CSteamID.Nil;
                AdoptLobbyOwnership(targetLobbyId);
                ClearPeerAvailabilityAfterRejoin($"onLobbyEntered/late-success/battleState={battleState}");
                Debug.LogWarning($"###Ignoring late LobbyEnter_t success for targetLobbyId={targetLobbyId} at battleState={battleState} (rejoin already retired)###");
                return;
            }
            bool isPendingJoinSuccess = (CSteamID.Nil != lastJoinTargetLobbyId) && (lastJoinTargetLobbyId == targetLobbyId);
            bool isPendingCreateEnter = (CSteamID.Nil == lastJoinTargetLobbyId) && createLobbyPending && (m_currentLobbyId != targetLobbyId);
            bool isCurrentLobbyEnter = (CSteamID.Nil == lastJoinTargetLobbyId) && (m_currentLobbyId == targetLobbyId);
            if (!isPendingJoinSuccess && !isPendingCreateEnter && !isCurrentLobbyEnter) {
                // "LobbyEnter_t" carries no request id: a late success for a lobby we no longer target must not switch the
                // session to it. A self-created lobby is the exception, only when no join is pending: its id is unknown
                // until "onLobbyCreated", so a pending create may accept its enter before that.
                Debug.LogWarning($"###Ignoring stale LobbyEnter_t success for targetLobbyId={targetLobbyId} at battleState={battleState}, latest requested={lastJoinTargetLobbyId}, currentLobbyId={m_currentLobbyId}###");
                return;
            }
            lastJoinTargetLobbyId = CSteamID.Nil;
            if (isPendingCreateEnter) {
                createLobbyPending = false;
            }

            // Hand off to your underlying P2P Network Transport layer here
            // The host's SteamID can be discovered by querying the lobby owner
            AdoptLobbyOwnership(targetLobbyId);
            int lobbyMembersCnt = SteamMatchmaking.GetNumLobbyMembers(targetLobbyId);

            if (m_isCurrentLobbyOwner) {
                Debug.Log($"[I am OWNER] Entered as Owner of lobby: {m_currentLobbyId}, now battleState={battleState}, lobbyMembersCnt={lobbyMembersCnt}");
            } else {
                Debug.Log($"Entered as a Participant of lobby: {m_currentLobbyId} owned by {m_currentLobbyOwnerId}, now battleState={battleState}, lobbyMembersCnt={lobbyMembersCnt}");
            }

            SteamMatchmaking.SetLobbyMemberData(m_currentLobbyId, GDK_CH_SPECIES, JoltWsSessionManager.Instance.GetSpeciesId().ToString());
            suspectedDisconnectingSinceTick.Clear();
            ClearSessionFailureRecoveryCandidates();
            if (null != map) {
                map.ClearAllPeerInactive($"onLobbyEntered/battleState={battleState}");
            } else {
                ResetPeerInactiveSnapshot();
            }
            map.OnLobbyEntered();
        } else if (lastJoinTargetLobbyId != targetLobbyId) {
            // "LobbyEnter_t" carries no request id: a late failure for a join we no longer target must not end the
            // room/battle the client is legitimately in now.
            Debug.LogWarning($"###Ignoring stale LobbyEnter_t for targetLobbyId={targetLobbyId} at battleState={battleState} due to {resp}, latest requested={lastJoinTargetLobbyId}###");
        } else if (PbPrimitivesOverride.ROOM_STATE_FRONTEND_REJOINING == battleState) {
            // A rejoin targets one specific, already-existing battle lobby: a fallback lobby here would look like a
            // successful rejoin while containing none of that battle.
            Debug.LogWarning($"###Failed to re-enter targetLobbyId={targetLobbyId} at battleState={battleState} due to {resp}, NOT creating a fallback lobby###");
            lastJoinTargetLobbyId = CSteamID.Nil;
            map.OnRejoinFailed();
        } else if (PbPrimitivesOverride.ROOM_STATE_FRONTEND_AWAITING_MANUAL_REJOIN == battleState) {
            // Late failure for a rejoin that already timed out: abandon and ignore instead of raising
            // OnLobbyEnterUnavailable on top of the existing manual-rejoin prompt.
            lastJoinTargetLobbyId = CSteamID.Nil;
            Debug.LogWarning($"###Ignoring late LobbyEnter_t failure for targetLobbyId={targetLobbyId} at battleState={battleState} due to {resp} (rejoin already retired)###");
        } else if (PbPrimitivesOverride.ROOM_STATE_IDLE >= battleState) {
            // The only case that fabricates a lobby: a stale room id picked while this client is in no room and no
            // battle, where there is nothing else to fall back to.
            lastJoinTargetLobbyId = CSteamID.Nil;
            CreateLobby(ELobbyType.k_ELobbyTypePublic, lobbyCapacity, $"###Failed to enter targetLobbyId={targetLobbyId} at battleState={battleState} due to {resp}###");
        } else if (PbPrimitivesOverride.ROOM_STATE_IN_BATTLE == battleState && targetLobbyId == m_currentLobbyId) {
            // An auto-rejoin targets the lobby this client is still in. "FRONTEND_DirectSnatch" can restore
            // IN_BATTLE from the old P2P session before the failed "LobbyEnter_t" arrives; that recovery is the
            // current truth, so the obsolete failure must not prompt a fatal exit. Keep this after the
            // FRONTEND_REJOINING branch so a genuine rejoin failure still reaches OnRejoinFailed.
            lastJoinTargetLobbyId = CSteamID.Nil;
            Debug.LogWarning($"###Ignoring obsolete failed LobbyEnter_t for current lobby targetLobbyId={targetLobbyId} at battleState={battleState} due to {resp}###");
        } else {
            lastJoinTargetLobbyId = CSteamID.Nil;
            map.OnLobbyEnterUnavailable(targetLobbyId, battleState, resp);
        }
    }

    protected bool shouldRejectAsOwner(in uint fromJoinIndex, in CSteamID fromMemberSteamID, in long battleState, in string callStackHint) {
        if (m_isCurrentLobbyOwner
            &&
            (
            PbPrimitivesOverride.ROOM_STATE_PREPARE == battleState
            ||
            PbPrimitivesOverride.ROOM_STATE_IN_BATTLE == battleState
            )
        ) {
            if (PbPrimitivesOverride.Instance.getUnderlying().MagicJoinIndexInvalid == fromJoinIndex) {
                Debug.LogWarning($"[I am OWNER] {callStackHint} incoming {fromMemberSteamID} is not a valid rejoin member in lobby {m_currentLobbyId} at battleState={battleState}, will ignore");
                return true;
            }
        }

        return false;
    }

    protected virtual void onLobbyDataUpdated(LobbyDataUpdate_t callback) {
        CSteamID incomingLobbyId = new CSteamID(callback.m_ulSteamIDLobby);
        if (incomingLobbyId != m_currentLobbyId) {
            // Invalid incoming message.
            Debug.LogWarning($"Received invalid LobbyDataUpdate_t from incomingLobbyId={incomingLobbyId}");
            return;
        }

        ulong fromUllSteamID = callback.m_ulSteamIDMember;
        CSteamID fromMemberSteamID = new CSteamID(fromUllSteamID);
        uint fromPeerJoinIndex = GetJoinIndexInLobby(fromUllSteamID);
        var battleState = map.GetBattleState();

        bool notFromLobby = (callback.m_ulSteamIDLobby != fromUllSteamID);

        if (PbPrimitivesOverride.ROOM_STATE_WAITING >= battleState) {
            int lobbyMembersCnt = SteamMatchmaking.GetNumLobbyMembers(incomingLobbyId);
            bool shouldStartMatch = false;
            if (m_isCurrentLobbyOwner && lobbyMembersCnt >= lobbyCapacity && notFromLobby) {
                Debug.Log($"[I am OWNER] Will detect whether match should start in LobbyDataUpdate_t from incomingLobbyId={incomingLobbyId}, fromMemberSteamID={fromMemberSteamID}, now lobbyMembersCnt={lobbyMembersCnt}, battleState={battleState}");

                int effLobbyMemberCnt = updateMemberBindings();
                if (null != map) {
                    map.OnLobbyMembersUpdatedWhenWaiting(m_lobbyMemberBindings, $"onLobbyDataUpdated@Case1");
                }
                if (effLobbyMemberCnt == lobbyMembersCnt) {
                    // [WARNING] DON'T check "shouldStartMatch" in "onLobbyChatUpdated", because we need players to set their chosen "chSpeciesId"s before locking and starting the match.
                    shouldStartMatch = true;
                }

                if (!shouldStartMatch) {
                    Debug.LogWarning($"[I am OWNER] In LobbyDataUpdate_t from incomingLobbyId={incomingLobbyId}, now lobbyMembersCnt={lobbyMembersCnt} but effLobbyMemberCnt={effLobbyMemberCnt}");
                } else {
                    lockedLobbyMemberBindings = new SteamBinding[lobbyCapacity];
                    lockedMemberIdentities = new SteamNetworkingIdentity[lobbyCapacity];
                    lockedLobbyMemberUlSteamIdToJoinIndex = new Dictionary<ulong, uint>();
                    Debug.Log($"[I am OWNER] About to start match in incomingLobbyId={incomingLobbyId} with");
                    for (int i = 0; i < lobbyCapacity; i++) {
                        lockedLobbyMemberBindings[i] = m_lobbyMemberBindings[i].Clone();
                        lockedMemberIdentities[i] = new SteamNetworkingIdentity();
                        lockedMemberIdentities[i].SetSteamID64(lockedLobbyMemberBindings[i].UlSteamId);
                        lockedLobbyMemberUlSteamIdToJoinIndex[lockedLobbyMemberBindings[i].UlSteamId] = (uint)i + 1u;
                        Debug.Log($"\t`lockedLobbyMemberBindings` peerJoinIndex={i + 1}, chSpeciesId={lockedLobbyMemberBindings[i].ChSpeciesId}");
                    }
                    Debug.Log($"[I am OWNER] Updated `lockedLobbyMemberBindings`, will start the match in LobbyDataUpdate_t from incomingLobbyId={incomingLobbyId}, now lobbyMembersCnt={lobbyMembersCnt}");
                }
            }

            if (shouldStartMatch) {
                // [REMINDER] From now on, "lockedLobbyMemberBindings" is locked from "lobby owner" perspective and broadcasted to every other peer, i.e. other peers SHOULDN'T fetch "lockedLobbyMemberBindings" by themselves after reception of "DaBattlePrepare" to avoid misalignment with "lobby owner".
                DownsyncSnapshot prepareSignal = new DownsyncSnapshot {
                    Act = DownsyncAct.DaBattlePrepare,
                    PrepareInfo = new BattlePrepareInfo {
                        StageName = "JoltOnlinePlayground", // [TODO] Don't hardcode
                        FrameLogEnabled = true,
                    }
                };
                prepareSignal.PeerSteamBindingList.AddRange(lockedLobbyMemberBindings);
                byte[] prepareSignalBytes = prepareSignal.ToByteArray();

                bool prepareSignalSent = SteamMatchmaking.SendLobbyChatMsg(m_currentLobbyId, prepareSignalBytes, prepareSignalBytes.Length);
                Debug.Log($"[I am OWNER] LobbyDataUpdate_t sent via LobbyChat prepareSignalBytes.Length={prepareSignalBytes.Length}, prepareSignal.PeerSteamBindingList.Count={prepareSignal.PeerSteamBindingList.Count}, sent={prepareSignalSent} to current lobby from incomingLobbyId={incomingLobbyId}");
            } else {
                if (notFromLobby) {
                    string memberPersonaName = SteamFriends.GetFriendPersonaName(fromMemberSteamID);
                    //Debug.Log($"Received member-type LobbyDataUpdate_t from incomingLobbyId={incomingLobbyId} of fromMemberSteamID={fromMemberSteamID}, memberPersonaName={memberPersonaName}, now lobbyMembersCnt={lobbyMembersCnt}");
                    int effLobbyMemberCnt = updateMemberBindings();
                    if (null != map) {
                        map.OnLobbyMembersUpdatedWhenWaiting(m_lobbyMemberBindings, $"onLobbyDataUpdated@Case2");
                    }
                } else {
                    //Debug.Log($"Received lobby-type LobbyDataUpdate_t from incomingLobbyId={incomingLobbyId}, now lobbyMembersCnt={lobbyMembersCnt}");
                }
            }
        } else {
            if (notFromLobby) {
                if (!shouldRejectAsOwner(fromPeerJoinIndex, fromMemberSteamID, battleState, "onLobbyDataUpdated")) {
                    //Debug.Log($"Received member-type LobbyDataUpdate_t from incomingLobbyId={incomingLobbyId} of fromMemberSteamID={fromMemberSteamID}, isCurrentLobbyOwner={m_isCurrentLobbyOwner}, at battleState={battleState}");
                    if (
                        RemoveDisconnectedRecord(fromPeerJoinIndex, $"onLobbyDataUpdated/battleState={battleState}") // [REMINDER] To stop the Lobby owner's frontend from treating this just-rejoined peer as inactive/skippable (zero-prefabbed inputs in its DaRegular batch), so it picks the peer's real inputs up again
                    ) {
                        map.OnLobbyMemberRejoined(fromPeerJoinIndex);
                    }
                }
            } else {
                //Debug.Log($"Received lobby-type LobbyDataUpdate_t from incomingLobbyId={incomingLobbyId}, at battleState={battleState}");
            }
        }
    }

    protected void onLobbyKicked(LobbyKicked_t callback) {
        CSteamID incomingLobbyId = new CSteamID(callback.m_ulSteamIDLobby);
        if (incomingLobbyId != m_currentLobbyId) {
            // Invalid incoming message.
            Debug.LogWarning($"Received invalid LobbyKicked_t from incomingLobbyId={incomingLobbyId}");
            return;
        }
        CSteamID adminSteamID = new CSteamID(callback.m_ulSteamIDAdmin);

        Debug.Log($"You're kicked out of lobby {m_currentLobbyId} by adminSteamID={adminSteamID}");
        if (null != map) {
            map.OnSelfKickedOutOfLobby();
        }
    }

    protected void onLobbyChatUpdated(LobbyChatUpdate_t callback) {
        CSteamID incomingLobbyId = new CSteamID(callback.m_ulSteamIDLobby);
        if (incomingLobbyId != m_currentLobbyId) {
            // Invalid incoming message.
            Debug.LogWarning($"Received invalid LobbyChatUpdate_t from incomingLobbyId={incomingLobbyId}");
            return;
        }

        ulong fromUllSteamID = callback.m_ulSteamIDUserChanged;
        CSteamID fromMemberSteamID = new CSteamID(fromUllSteamID);
        uint fromPeerJoinIndex = GetJoinIndexInLobby(fromUllSteamID);
        var battleState = map.GetBattleState();
        if (shouldRejectAsOwner(fromPeerJoinIndex, fromMemberSteamID, battleState, "onLobbyChatUpdated")) {
            return;
        }

        int lobbyMembersCnt = SteamMatchmaking.GetNumLobbyMembers(incomingLobbyId);
        CSteamID makingChangeUserSteamID = new CSteamID(callback.m_ulSteamIDMakingChange);
        EChatMemberStateChange memberStateChange = (EChatMemberStateChange)((int)callback.m_rgfChatMemberStateChange);

        //Debug.Log($"Received LobbyChatUpdate_t from incomingLobbyId={incomingLobbyId} of changedUserSteamID={fromMemberSteamID}, makingChangeUserSteamID={makingChangeUserSteamID}, memberStateChange={memberStateChange}, now lobbyMembersCnt={lobbyMembersCnt}, battleState={battleState}");

        if (EChatMemberStateChange.k_EChatMemberStateChangeLeft == memberStateChange ||
            EChatMemberStateChange.k_EChatMemberStateChangeDisconnected == memberStateChange) {
            // Fetch the new lobby owner
            var effLobbyOwnerSteamID = SteamMatchmaking.GetLobbyOwner(m_currentLobbyId);
            if (m_currentLobbyOwnerId != effLobbyOwnerSteamID) {
                if (CSteamID.Nil == effLobbyOwnerSteamID) {
                    // Meaning "SteamMatchmaking.GetLobbyOwner(...)" failed, possibly due to self network disconnected, don't reset lobby information immediately in case a re-connect action is coming.
                } else {
                    m_currentLobbyOwnerId = effLobbyOwnerSteamID;
                    if (effLobbyOwnerSteamID == SteamUser.GetSteamID()) {
                        m_isCurrentLobbyOwner = true;
                        Debug.Log($"[I am OWNER] Host left. New lobby owner: {effLobbyOwnerSteamID} of lobbyId={m_currentLobbyId}, battleState={battleState}, I'm the new owner now!");
                    } else {
                        Debug.Log($"Host left. New lobby owner: {effLobbyOwnerSteamID} of lobbyId={m_currentLobbyId}, battleState={battleState}");
                    }
                }
            }

            if (fromPeerJoinIndex == map.GetSelfJoinIndex()) {
                map.OnLobbySelfLeft($"onLobbyChatUpdated/{memberStateChange}");
            } else {
                string motivation = $"onLobbyChatUpdated/{memberStateChange}";
                if (AddDisconnectedRecord(fromPeerJoinIndex, PeerDisconnectCause.LobbyChatUpdate, motivation)) {
                    map.OnLobbyPeerLeft(fromPeerJoinIndex, motivation);
                }
            }
        } else if (EChatMemberStateChange.k_EChatMemberStateChangeEntered == memberStateChange) {
            // Intentionally left blank, relevant logic is in "onLobbyEntered".
        }
    }

    protected void onLobbyChatMsg(LobbyChatMsg_t callback) {
        CSteamID incomingLobbyId = new CSteamID(callback.m_ulSteamIDLobby);
        if (incomingLobbyId != m_currentLobbyId) {
            // Invalid incoming message.
            Debug.LogWarning($"Received invalid LobbyChatMsg_t from incomingLobbyId={incomingLobbyId}");
            return;
        }

        ulong fromUllSteamID = callback.m_ulSteamIDUser;
        CSteamID fromMemberSteamID = new CSteamID(fromUllSteamID);
        if (m_currentLobbyOwnerId != fromMemberSteamID) {
            //Debug.Log($"Rejected LobbyChatMsg_t in incomingLobbyId={incomingLobbyId} of fromMemberSteamID={fromMemberSteamID}, chatID={callback.m_iChatID}");
            return;
        }
        uint fromPeerJoinIndex = GetJoinIndexInLobby(fromUllSteamID);
        if (PbPrimitivesOverride.Instance.getUnderlying().MagicJoinIndexInvalid != fromPeerJoinIndex) {
            ClearInBattleUnavailableOnInboundTraffic(fromPeerJoinIndex, "onLobbyChatMsg");
        }
        EChatEntryType chatEntryType;
        int nBytes = SteamMatchmaking.GetLobbyChatEntry(incomingLobbyId, (int)callback.m_iChatID, out CSteamID pSteamIDUser, chatRecvBuff, chatRecvBuff.Length, out chatEntryType);
        if (nBytes <= 0) {
            Debug.LogWarning($"Ignoring empty or invalid LobbyChatMsg_t in incomingLobbyId={incomingLobbyId} of fromMemberSteamID={fromMemberSteamID}, chatID={callback.m_iChatID}, nBytes={nBytes}");
            return;
        }
        byte[] copiedDownsyncSnapshot = new byte[nBytes];
        Buffer.BlockCopy(chatRecvBuff, 0, copiedDownsyncSnapshot, 0, copiedDownsyncSnapshot.Length);

        //Debug.Log($"Received LobbyChatMsg_t in incomingLobbyId={incomingLobbyId} of fromMemberSteamID={fromMemberSteamID}, chatID={callback.m_iChatID}, nBytes={nBytes}, chatEntryType={chatEntryType}");
        localDownsyncSnapshotBytesBuffer.Enqueue(new BufferedSnapshot(copiedDownsyncSnapshot, nBytes, 0u));
    }

    protected void closeSessionsWithLockedLobbyMembers(in string motivation) {
        if (null == lockedMemberIdentities) {
            return;
        }
        for (int i = 0; i < lockedMemberIdentities.Length; i++) {
            var single = lockedMemberIdentities[i];
            if (single.GetSteamID() == SteamUser.GetSteamID()) {
                continue;
            }
            if (single.GetSteamID() == CSteamID.Nil) {
                continue;
            }
            SteamNetworkingMessages.CloseSessionWithUser(ref single);
            Debug.Log($"Closed SteamNetworkingMessages session with {single.GetSteamID()}: {motivation}");
        }
    }

    protected void onSessionRequest(SteamNetworkingMessagesSessionRequest_t callback) {
        SteamNetworkingIdentity remoteUser = callback.m_identityRemote;
        ulong peerUlSteamID = remoteUser.GetSteamID64();
        bool shouldAccept = false;
        var battleState = map.GetBattleState();
        if (
            PbPrimitivesOverride.ROOM_STATE_PREPARE == battleState
            ||
            PbPrimitivesOverride.ROOM_STATE_IN_BATTLE == battleState
            ) {
            foreach (var single in lockedLobbyMemberBindings) {
                if (single.UlSteamId == peerUlSteamID) {
                    shouldAccept = true;
                    break;
                }
            }
        } else {
            // [REMINDER] DON'T use "lockedLobbyMemberBindings" in this case, because a "Lobby non-owner" might not have collected locked information by now
            updateMemberBindings();
            foreach (var single in m_lobbyMemberBindings) {
                if (single.UlSteamId == peerUlSteamID) {
                    shouldAccept = true;
                    break;
                }
            }
        }

        if (shouldAccept && SteamNetworkingMessages.AcceptSessionWithUser(ref remoteUser)) {
            // Accepted the session. This accepts ALL incoming packet types from this user.         
            uint peerJoinIndex = GetJoinIndexInLobby(peerUlSteamID);
            RemoveDisconnectedRecord(peerJoinIndex, $"onSessionRequest/peerUlSteamID={peerUlSteamID}&battleState={battleState}");
        } else {
            Debug.Log($"Rejected network session with: {peerUlSteamID} at battleState={battleState}");
        }
    }

    protected void onSessionFailed(SteamNetworkingMessagesSessionFailed_t callback) {
        var connInfo = callback.m_info;
        var disconnectedFromPeerUlSteamID = connInfo.m_identityRemote.GetSteamID64();
        if (null != lockedLobbyMemberUlSteamIdToJoinIndex && lockedLobbyMemberUlSteamIdToJoinIndex.ContainsKey(disconnectedFromPeerUlSteamID) && null != map) {
            uint disconnectedFromPeerJoinIndex = lockedLobbyMemberUlSteamIdToJoinIndex[disconnectedFromPeerUlSteamID];
            //Debug.Log($"Session failed with: remoteUser={disconnectedFromPeerUlSteamID}, disconnectedFromPeerJoinIndex={disconnectedFromPeerJoinIndex}, POPRemote={connInfo.m_idPOPRemote}, POPRelay={connInfo.m_idPOPRelay}, reason={connInfo.m_eEndReason}");
            map.OnSessionWithPeerFailed(disconnectedFromPeerUlSteamID, disconnectedFromPeerJoinIndex);
        } else {
            Debug.Log($"Session failed with: remoteUser={connInfo.m_identityRemote.GetSteamID()}, POPRemote={connInfo.m_idPOPRemote}, POPRelay={connInfo.m_idPOPRelay}, reason={connInfo.m_eEndReason}");
        }
    }

    protected void onConnectionStatusChanged(SteamNetConnectionStatusChangedCallback_t callback) {
        var conn = callback.m_hConn;
        var connInfo = callback.m_info;
        var oldEState = callback.m_eOldState;
        var newEState = connInfo.m_eState;
        var fromPeerUlSteamID = connInfo.m_identityRemote.GetSteamID64();
        if (null != lockedLobbyMemberUlSteamIdToJoinIndex && lockedLobbyMemberUlSteamIdToJoinIndex.ContainsKey(fromPeerUlSteamID) && null != map) {
            uint peerJoinIndex = lockedLobbyMemberUlSteamIdToJoinIndex[fromPeerUlSteamID];
            var battleState = map.GetBattleState();

            //Debug.Log($"onConnectionStatusChanged: fromPeerUlSteamID={fromPeerUlSteamID}, peerJoinIndex={peerJoinIndex}, battleState={battleState}, oldEState={oldEState}, newEState={newEState}, POPRemote={connInfo.m_idPOPRemote}, POPRelay={connInfo.m_idPOPRelay}, reason={connInfo.m_eEndReason}");
        } else {
            //Debug.Log($"onConnectionStatusChanged: remoteUser={fromPeerUlSteamID}, oldEState={oldEState}, newEState={newEState}, POPRemote={connInfo.m_idPOPRemote}, POPRelay={connInfo.m_idPOPRelay}, reason={connInfo.m_eEndReason}");
        }
    }

    protected static SteamP2PSessionManager _instance;
    protected static readonly object _padLock = new object();

    protected SteamP2PSessionManager() {
        if (!SteamManager.Initialized) {
            Debug.LogError("Steamworks not initialized.");
            return;
        }

        senderBuffer = new BlockingCollection<BufferedSnapshot>();
        ownerSignalSenderBuffer = new BlockingCollection<BufferedSnapshot>();
        localDownsyncSnapshotBytesBuffer = new ConcurrentQueue<BufferedSnapshot>();
        localUpsyncSnapshotBytesBuffer = new ConcurrentQueue<BufferedSnapshot>();
        downsyncSnapshotBufferPool = new SnapshotBufferPool(DOWNSYNC_SNAPSHOT_BUFFER_BYTES, DOWNSYNC_SNAPSHOT_BUFFER_PREALLOCATE_COUNT);
        upsyncSnapshotBufferPool = new SnapshotBufferPool(UPSYNC_SNAPSHOT_BUFFER_BYTES, UPSYNC_SNAPSHOT_BUFFER_PREALLOCATE_COUNT);

        m_LobbyMatchList = CallResult<LobbyMatchList_t>.Create(onLobbyMatchList);

#if DEBUG
        SteamNetworkingUtils.SetDebugOutputFunction(ESteamNetworkingSocketsDebugOutputType.k_ESteamNetworkingSocketsDebugOutputType_Verbose, OnSteamNetworkingDebug);
#endif
    }

    public static void OnSteamNetworkingDebug(ESteamNetworkingSocketsDebugOutputType nType, System.Text.StringBuilder pszMsg) {
        Debug.Log($"[SteamNet {nType}] {pszMsg}");
    }

    protected void onLobbyCreated(LobbyCreated_t callback) {
        createLobbyPending = false;
        if (callback.m_eResult == EResult.k_EResultOK) {
            m_currentLobbyId = new CSteamID(callback.m_ulSteamIDLobby);
            m_currentLobbyOwnerId = SteamUser.GetSteamID();
            m_isCurrentLobbyOwner = true;

            Debug.Log($"Lobby created successfully! ID: {m_currentLobbyId} with owner steam id={m_currentLobbyOwnerId}");

            // Set metadata variables so other clients can search/identify your Lobby
            SteamMatchmaking.SetLobbyData(m_currentLobbyId, GDK_HOST_PLAYER_NAME, SteamFriends.GetPersonaName());
            SteamMatchmaking.SetLobbyData(m_currentLobbyId, GDK_GAME_NAME_AND_VER, $"{Application.productName}_{Application.version}");
            if (null != map) {
                map.OnLobbyCreated();
            }
        } else {
            Debug.LogError($"Steam rejected lobby creation request. Error code: {callback.m_eResult}");
            if (null != map) {
                map.OnLobbyCreateFailed();
            }
        }
    }

    protected void clearMessagePointers(in bool skipDownsync, in bool skipUpsync) {
        for (int i = 0; i < MAX_MSG_COUNT_PER_POLL; i++) {
            if (!skipDownsync) {
                if (IntPtr.Zero != downsyncSnapshotMessagePointers[i]) {
                    SteamNetworkingMessage_t.Release(downsyncSnapshotMessagePointers[i]);
                    downsyncSnapshotMessagePointers[i] = IntPtr.Zero;
                }
            }

            if (!skipUpsync) {
                if (IntPtr.Zero != upsyncSnapshotMessagePointers[i]) {
                    SteamNetworkingMessage_t.Release(upsyncSnapshotMessagePointers[i]);
                    upsyncSnapshotMessagePointers[i] = IntPtr.Zero;
                }
            }
        }
    }

    protected void clearPassiveCallbacks() {
        if (null != m_LobbyCreated) {
            m_LobbyCreated.Unregister();
            m_LobbyCreated.Dispose();
            m_LobbyCreated = null;
        }
        if (null != m_LobbyEntered) {
            m_LobbyEntered.Unregister();
            m_LobbyEntered.Dispose();
            m_LobbyEntered = null;
        }
        if (null != m_LobbyDataUpdated) {
            m_LobbyDataUpdated.Unregister();
            m_LobbyDataUpdated.Dispose();
            m_LobbyDataUpdated = null;
        }
        if (null != m_LobbyKicked) {
            m_LobbyKicked.Unregister();
            m_LobbyKicked.Dispose();
            m_LobbyKicked = null;
        }
        if (null != m_LobbyChatUpdated) {
            m_LobbyChatUpdated.Unregister();
            m_LobbyChatUpdated.Dispose();
            m_LobbyChatUpdated = null;
        }
        if (null != m_LobbyChatMsg) {
            m_LobbyChatMsg.Unregister();
            m_LobbyChatMsg.Dispose();
            m_LobbyChatMsg = null;
        }
        if (null != m_SessionRequestCallback) {
            m_SessionRequestCallback.Unregister();
            m_SessionRequestCallback.Dispose();
            m_SessionRequestCallback = null;
        }
        if (null != m_SessionFailedCallback) {
            m_SessionFailedCallback.Unregister();
            m_SessionFailedCallback.Dispose();
            m_SessionFailedCallback = null;
        }
        if (null != m_connectionStatusChangedCallback) {
            m_connectionStatusChangedCallback.Unregister();
            m_connectionStatusChangedCallback.Dispose();
            m_connectionStatusChangedCallback = null;
        }
    }

    protected void setPassiveCallbacks() {
        m_LobbyCreated = Callback<LobbyCreated_t>.Create(onLobbyCreated);
        m_LobbyEntered = Callback<LobbyEnter_t>.Create(onLobbyEntered);

        m_LobbyDataUpdated = Callback<LobbyDataUpdate_t>.Create(onLobbyDataUpdated); // [REMINDER] "Callback<T>.Create" implicitly registers it within "SteamWorks.NET" singleton(s).
        m_LobbyKicked = Callback<LobbyKicked_t>.Create(onLobbyKicked);
        m_LobbyChatUpdated = Callback<LobbyChatUpdate_t>.Create(onLobbyChatUpdated);
        m_LobbyChatMsg = Callback<LobbyChatMsg_t>.Create(onLobbyChatMsg);

        m_SessionRequestCallback = Callback<SteamNetworkingMessagesSessionRequest_t>.Create(onSessionRequest);
        m_SessionFailedCallback = Callback<SteamNetworkingMessagesSessionFailed_t>.Create(onSessionFailed);

        m_connectionStatusChangedCallback = Callback<SteamNetConnectionStatusChangedCallback_t>.Create(onConnectionStatusChanged);
    }

    protected const int MAX_MSG_COUNT_PER_POLL = 8;
    protected static IntPtr[] downsyncSnapshotMessagePointers = new IntPtr[MAX_MSG_COUNT_PER_POLL]; // [WARNING] Using "static" intentionally such that "SteamNetworkingMessages.ReceiveMessagesOnChannel(0, downsyncSnapshotMessagePointers, MAX_MSG_COUNT_PER_POLL)" would NOT crash due to "downsyncSnapshotMessagePointers" being deallocated by another thread (e.g. when application quits).

    protected void downsyncSnapshotRecv(CancellationToken sessionCancellationToken, CancellationTokenSource sessionCancellationTokenSource) {
        Debug.Log($"Starts p2pSession 'downsyncSnapshotRecv' loop, now localDownsyncSnapshotBytesBuffer.Count={localDownsyncSnapshotBytesBuffer.Count}, thread ud={Thread.CurrentThread.ManagedThreadId}.");
        try {
            while (!sessionCancellationToken.IsCancellationRequested) {
                int messageCount = 0;
                do {
                    // [REMINDER] Mostly native-method wrappers, no need to use try-catch-finally or try-finally
                    messageCount = SteamNetworkingMessages.ReceiveMessagesOnChannel(SteamP2PSessionManager.DOWNSYNC_SNAPSHOT_IO_CHANNEL, downsyncSnapshotMessagePointers, MAX_MSG_COUNT_PER_POLL);

                    if (0 < messageCount) {
                        for (int i = 0; i < messageCount; i++) {
                            byte[] copiedDownsyncSnapshot = null;
                            try {
                                SteamNetworkingMessage_t netMessage = Marshal.PtrToStructure<SteamNetworkingMessage_t>(downsyncSnapshotMessagePointers[i]);
                                CSteamID fromSteamID = netMessage.m_identityPeer.GetSteamID();
                                if (fromSteamID == GetCurrentLobbyOwnerId()) {
                                    ulong fromUllSteamID = netMessage.m_identityPeer.GetSteamID64();
                                    uint fromJoinIndex = GetJoinIndexInLobby(fromUllSteamID);
                                    if (PbPrimitivesOverride.Instance.getUnderlying().MagicJoinIndexInvalid != fromJoinIndex) {
#if DEBUG
                                        PeerInactiveSnapshot inactiveSnapshot = CapturePeerInactiveSnapshot();
                                        if (inactiveSnapshot.IsSettled(fromJoinIndex) || inactiveSnapshot.IsTransportDisconnected(fromJoinIndex) || suspectedDisconnectingSinceTick.ContainsKey(fromJoinIndex)) {
                                            Debug.Log($"[RESYNC-TRACE] downsync from owner joinIndex={fromJoinIndex} while settled={inactiveSnapshot.IsSettled(fromJoinIndex)}, disconnected={inactiveSnapshot.IsTransportDisconnected(fromJoinIndex)}, suspected={suspectedDisconnectingSinceTick.ContainsKey(fromJoinIndex)}, bytes={netMessage.m_cbSize}");
                                        }
#endif
                                    }
                                    int messageByteCount = (int)netMessage.m_cbSize;
                                    copiedDownsyncSnapshot = RentDownsyncSnapshotBuffer(messageByteCount);
                                    if (0 < messageByteCount) {
                                        Marshal.Copy(netMessage.m_pData, copiedDownsyncSnapshot, 0, messageByteCount);
                                    }
                                    uint inboundJoinIndex = (PbPrimitivesOverride.Instance.getUnderlying().MagicJoinIndexInvalid != fromJoinIndex) ? fromJoinIndex : 0u;
                                    localDownsyncSnapshotBytesBuffer.Enqueue(new BufferedSnapshot(copiedDownsyncSnapshot, messageByteCount, inboundJoinIndex));
                                    copiedDownsyncSnapshot = null; // ownership moved to the main-thread poll queue
                                    //Debug.Log($"localDownsyncSnapshotBytesBuffer.Enqueue called, now localDownsyncSnapshotBytesBuffer.Count={localDownsyncSnapshotBytesBuffer.Count}");
                                } // else check why it's coming here
                            } finally {
                                if (null != copiedDownsyncSnapshot) {
                                    ReturnDownsyncSnapshotBuffer(copiedDownsyncSnapshot);
                                }
                                SteamNetworkingMessage_t.Release(downsyncSnapshotMessagePointers[i]);
                                downsyncSnapshotMessagePointers[i] = IntPtr.Zero;
                            }
                        }
                    }
                } while (messageCount >= MAX_MSG_COUNT_PER_POLL);
            }
        } catch (ObjectDisposedException ex1) {

        } catch (Exception ex) {
            Debug.LogWarning($"p2pSession is stopping for 'downsyncSnapshotRecv' upon exception @localSeqNo={localSeqNo}; ex={ex}");
            if (!sessionCancellationToken.IsCancellationRequested) {
                sessionCancellationTokenSource.Cancel(); // To cancel the "Send" loop
            }
        } finally {
            clearMessagePointers(false, true);
            ClearLocalDownsyncSnapshotBytesBuffer();
            Debug.Log($"Ends p2pSession 'downsyncSnapshotRecv' loop @localSeqNo={localSeqNo}");
        }
    }

    protected static IntPtr[] upsyncSnapshotMessagePointers = new IntPtr[MAX_MSG_COUNT_PER_POLL];
    protected void upsyncSnapshotRecv(CancellationToken sessionCancellationToken, CancellationTokenSource sessionCancellationTokenSource) {
        Debug.Log($"Starts p2pSession 'upsyncSnapshotRecv' loop, now localUpsyncSnapshotBytesBuffer.Count={localUpsyncSnapshotBytesBuffer.Count}, thread ud={Thread.CurrentThread.ManagedThreadId}.");
        try {
            while (!sessionCancellationToken.IsCancellationRequested) {
                int messageCount = 0;
                do {
                    // [REMINDER] Mostly native-method wrappers, no need to use try-catch-finally or try-finally
                    messageCount = SteamNetworkingMessages.ReceiveMessagesOnChannel(SteamP2PSessionManager.UPSYNC_SNAPSHOT_IO_CHANNEL, upsyncSnapshotMessagePointers, MAX_MSG_COUNT_PER_POLL);

                    if (0 < messageCount) {
                        for (int i = 0; i < messageCount; i++) {
                            byte[] copiedUpsyncSnapshot = null;
                            try {
                                SteamNetworkingMessage_t netMessage = Marshal.PtrToStructure<SteamNetworkingMessage_t>(upsyncSnapshotMessagePointers[i]);
                                ulong fromUllSteamID = netMessage.m_identityPeer.GetSteamID64();
                                uint fromJoinIndex = GetJoinIndexInLobby(fromUllSteamID);
                                if (PbPrimitivesOverride.Instance.getUnderlying().MagicJoinIndexInvalid != fromJoinIndex) {
                                    int messageByteCount = (int)netMessage.m_cbSize;
                                    copiedUpsyncSnapshot = RentUpsyncSnapshotBuffer(messageByteCount);
                                    if (0 < messageByteCount) {
                                        Marshal.Copy(netMessage.m_pData, copiedUpsyncSnapshot, 0, messageByteCount);
                                    }
                                    localUpsyncSnapshotBytesBuffer.Enqueue(new BufferedSnapshot(copiedUpsyncSnapshot, messageByteCount, fromJoinIndex));
                                    copiedUpsyncSnapshot = null; // ownership moved to the main-thread poll queue
                                    //Debug.Log($"localUpsyncSnapshotBytesBuffer.Enqueue called, now localUpsyncSnapshotBytesBuffer.Count={localUpsyncSnapshotBytesBuffer.Count}");
                                }
                            } finally {
                                if (null != copiedUpsyncSnapshot) {
                                    ReturnUpsyncSnapshotBuffer(copiedUpsyncSnapshot);
                                }
                                SteamNetworkingMessage_t.Release(upsyncSnapshotMessagePointers[i]);
                                upsyncSnapshotMessagePointers[i] = IntPtr.Zero;
                            }
                        }
                    }

                } while (messageCount >= MAX_MSG_COUNT_PER_POLL);
            }
        } catch (ObjectDisposedException ex1) {

        } catch (Exception ex) {
            Debug.LogWarning($"p2pSession is stopping for 'upsyncSnapshotRecv' upon exception @localSeqNo={localSeqNo}; ex={ex}");
            if (!sessionCancellationToken.IsCancellationRequested) {
                sessionCancellationTokenSource.Cancel(); // A dead receive loop must end the other loops so the task can be restarted on rejoin.
            }
        } finally {
            clearMessagePointers(true, false);
            ClearLocalUpsyncSnapshotBytesBuffer();
            Debug.Log($"Ends p2pSession 'upsyncSnapshotRecv' loop @localSeqNo={localSeqNo}");
        }
    }

#if DEBUG
    protected long lastDebugSettledSendTraceTick = 0;
    protected void DebugTraceSendToBlockedPeer(in uint joinIndex, in int bytes, in string channel) {
        PeerInactiveSnapshot inactiveSnapshot = CapturePeerInactiveSnapshot();
        bool settled = inactiveSnapshot.IsSettled(joinIndex);
        bool disconnected = inactiveSnapshot.IsTransportDisconnected(joinIndex);
        if (!settled && !disconnected) {
            return;
        }
        long nowTick = NowMonotonicMillis();
        if (nowTick - lastDebugSettledSendTraceTick < 1000) {
            return;
        }
        lastDebugSettledSendTraceTick = nowTick;
        Debug.Log($"[RESYNC-TRACE] {channel} send to settled/disconnected peerJoinIndex={joinIndex} (settled={settled}, disconnected={disconnected}), bytes={bytes}");
    }
#endif

    protected void ownerSignalSend(CancellationToken sessionCancellationToken, CancellationTokenSource sessionCancellationTokenSource) {
        // [REMINDER] Only "lobby owner" in realtime manner will be using this task (i.e. respecting migration of "lobby owner").
        Debug.Log($"Starts p2pSession 'ownerSignalSend' loop, now ownerSignalSenderBuffer.Count={ownerSignalSenderBuffer.Count}, thread ud={Thread.CurrentThread.ManagedThreadId}.");
        try {
            while (!sessionCancellationToken.IsCancellationRequested) {
                if (ownerSignalSenderBuffer.TryTake(out BufferedSnapshot outbound, sendBufferReadTimeoutMillis, sessionCancellationToken)) {
                    byte[] toSendBuffer = outbound.Bytes;
                    int toSendBytesCnt = outbound.BytesCnt;
                    bool selfLoopbackEnqueued = false;
                    try {
                        PeerInactiveSnapshot inactiveSnapshot = CapturePeerInactiveSnapshot();
                        bool anyUnavailable = inactiveSnapshot.UnavailableCount > 0;
                        unsafe {
                            fixed (byte* pArray = toSendBuffer) {
                                //Debug.Log($"In 'ownerSignalSend' loop, sending to {lockedLobbyMemberBindings.Length} recipients including self.");
                                for (int i = lockedLobbyMemberBindings.Length - 1; i >= 0; i--) {
                                    SteamNetworkingIdentity memberSteamId = lockedMemberIdentities[i];
                                    if (SteamUser.GetSteamID() == memberSteamId.GetSteamID()) {
                                        // [WARNING] DON'T apply "SteamNetworkingMessages.SendMessageToUser" to self, in practice I got the following exception and crashed (i.e. "src\steamnetworkingsockets\clientlib\steamnetworkingsockets_p2p_ice.cpp (823) : Assertion Failed: We gathered candidate type 0x400, but 0x202 is allowed").
                                        localDownsyncSnapshotBytesBuffer.Enqueue(new BufferedSnapshot(toSendBuffer, toSendBytesCnt, 0u));
                                        selfLoopbackEnqueued = true;
                                    } else {
                                        uint joinIndex = (uint)i + 1;
#if DEBUG
                                        DebugTraceSendToBlockedPeer(joinIndex, toSendBytesCnt, "DOWNSYNC");
#endif
                                        if (anyUnavailable && inactiveSnapshot.IsTransportDisconnected(joinIndex)) {
                                            continue;
                                        }
                                        //Debug.Log($"Sending DOWNSYNC_SNAPSHOT_IO_CHANNEL message from steamId={SteamUser.GetSteamID()}, to memberSteamId={memberSteamId.GetSteamID()}...");
                                        SteamNetworkingMessages.SendMessageToUser(
                                            ref memberSteamId,
                                            (IntPtr)pArray,
                                            (uint)toSendBytesCnt,
                                            (Steamworks.Constants.k_nSteamNetworkingSend_Reliable | Steamworks.Constants.k_nSteamNetworkingSend_AutoRestartBrokenSession),
                                            DOWNSYNC_SNAPSHOT_IO_CHANNEL
                                        ); //  [WARNING] This is synchronous, hence we need wrap "ownerSignalSend" as "Task.Run(() => ownerSignalSend(...))"

                                        //Debug.Log($"Sent DOWNSYNC_SNAPSHOT_IO_CHANNEL message from steamId={SteamUser.GetSteamID()}, to memberSteamId={memberSteamId.GetSteamID()}");
                                    }
                                }
                            }
                        }
                    } finally {
                        // The self-loopback queue now owns the slot; returning it here would hand it out while pending.
                        if (!selfLoopbackEnqueued) {
                            ReturnDownsyncSnapshotBuffer(toSendBuffer);
                        }
                    }
                }
            }
        } catch (ObjectDisposedException ex1) {

        } catch (Exception ex) {
            Debug.LogWarning($"p2pSession is stopping for 'ownerSignalSend' upon exception @localSeqNo={localSeqNo}; ex={ex}");
            if (!sessionCancellationToken.IsCancellationRequested) {
                sessionCancellationTokenSource.Cancel(); // A dead send loop must end the other loops so the task can be restarted on rejoin.
            }
        } finally {
            while (ownerSignalSenderBuffer.TryTake(out BufferedSnapshot pending)) {
                ReturnDownsyncSnapshotBuffer(pending.Bytes);
            }
            Debug.Log($"Ends p2pSession 'ownerSignalSend' loop @localSeqNo={localSeqNo}");
        }
    }

    protected void send(CancellationToken sessionCancellationToken, CancellationTokenSource sessionCancellationTokenSource) {
        Debug.Log($"Starts p2pSession 'send' loop, now senderBuffer.Count={senderBuffer.Count}, thread ud={Thread.CurrentThread.ManagedThreadId}.");
        try {
            while (!sessionCancellationToken.IsCancellationRequested) {
                if (senderBuffer.TryTake(out BufferedSnapshot sendItem, sendBufferReadTimeoutMillis, sessionCancellationToken)) {
                    byte[] toSendBuffer = sendItem.Bytes;
                    int toSendBytesCnt = sendItem.BytesCnt;
                    bool isRecoveryProbe = IsRecoveryProbePayload(toSendBuffer, toSendBytesCnt);
                    uint recoveryProbeSeqNo = 0u;
                    if (isRecoveryProbe && !TryParseRecoveryProbeSeqNo(toSendBuffer, toSendBytesCnt, ref recoveryProbeSendHolder, out recoveryProbeSeqNo)) {
                        Debug.LogWarning($"[PROBE] dropped malformed queued recovery probe (bytesCnt={toSendBytesCnt})");
                        ReturnUpsyncSnapshotBuffer(toSendBuffer);
                        continue;
                    }
                    bool selfLoopbackEnqueued = false;
                    bool recoveryProbeSent = false;
                    try {
                        PeerInactiveSnapshot inactiveSnapshot = CapturePeerInactiveSnapshot();
                        bool anyUnavailable = !isRecoveryProbe && inactiveSnapshot.UnavailableCount > 0;
                        unsafe {
                            fixed (byte* pArray = toSendBuffer) {
                                for (int i = 0; i < lockedLobbyMemberBindings.Length; i++) {
                                    SteamNetworkingIdentity memberSteamId = lockedMemberIdentities[i];
                                    uint joinIndex = (uint)i + 1;
                                    bool isSelf = (memberSteamId.GetSteamID() == SteamUser.GetSteamID());
                                    if (isRecoveryProbe) {
                                        // Probes bypass the normal disconnected-peer gate and never self-loopback.
                                        if (isSelf || 0u == recoveryProbeSeqNo || joinIndex > (uint)MAX_RECOVERY_CANDIDATE_SLOTS) {
                                            continue;
                                        }
                                        if (!inactiveSnapshot.IsTransportDisconnected(joinIndex)) {
                                            continue;
                                        }
                                        // Read the candidate mirror last so a disarm during the checks above is observed.
                                        int currentGeneration = Volatile.Read(ref sessionFailureRecoveryCandidateGenerations[joinIndex]);
                                        if ((uint)currentGeneration != recoveryProbeSeqNo) {
                                            continue;
                                        }
                                        EResult sendResult = SteamNetworkingMessages.SendMessageToUser(
                                            ref memberSteamId,
                                            (IntPtr)pArray,
                                            (uint)toSendBytesCnt,
                                            (Steamworks.Constants.k_nSteamNetworkingSend_Reliable | Steamworks.Constants.k_nSteamNetworkingSend_AutoRestartBrokenSession | Steamworks.Constants.k_nSteamNetworkingSend_NoNagle),
                                            UPSYNC_SNAPSHOT_IO_CHANNEL);
                                        ++recoveryProbeSentCount;
                                        recoveryProbeSent = true;
                                        Debug.Log($"[PROBE] sent recovery probe to peerJoinIndex={joinIndex}, generation={recoveryProbeSeqNo} (sentCnt={recoveryProbeSentCount}, sendResult={sendResult})");
                                        continue;
                                    }
                                    if (isSelf) {
                                        localUpsyncSnapshotBytesBuffer.Enqueue(new BufferedSnapshot(toSendBuffer, toSendBytesCnt, 0u));
                                        selfLoopbackEnqueued = true;
                                    } else {
#if DEBUG
                                        DebugTraceSendToBlockedPeer(joinIndex, toSendBytesCnt, "UPSYNC");
#endif
                                        if (anyUnavailable && inactiveSnapshot.IsTransportDisconnected(joinIndex)) {
                                            continue;
                                        }
                                        SteamNetworkingMessages.SendMessageToUser(
                                            ref memberSteamId,
                                            (IntPtr)pArray,
                                            (uint)toSendBytesCnt,
                                        /*
                                           [REMINDER]

                                           We used "last-consecutively-all-confirmed-InputFrameDownsync-id (i.e. `FrontendBattle.lcacIfdId`, `FrontendBattle.udpLcacIfdId`)" for lag recognition, hence a "reliable-UDP (i.e. k_nSteamNetworkingSend_Reliable)" is most preferred for overall performance.

                                           When using "authoritative-server as both RenderFrame-authority and UDP-relay", it's easier to get good PvP performance because the TCP delay is so small (often < 128ms) and "raw-UDP" packet-loss-rate is so low such that the "raw-UDP" caveats of high packet-loss-rate or delay-surge are seldom exposed -- backthen I didn't have a convenient "reliable-UDP" option either, otherwise it'd have been a better choice over "raw-UDP" too. 

                                           Moreover, we're intentionally NOT using the "k_nSteamNetworkingSend_NoDelay" flag to improve success rate.
                                         */
                                        (Steamworks.Constants.k_nSteamNetworkingSend_Reliable | Steamworks.Constants.k_nSteamNetworkingSend_AutoRestartBrokenSession | Steamworks.Constants.k_nSteamNetworkingSend_NoNagle),
                                            UPSYNC_SNAPSHOT_IO_CHANNEL
                                        ); // [WARNING] This is synchronous, hence we need wrap "send" as "Task.Run(() => send(...))"
                                    }
                                }
                            }
                        }
                        if (isRecoveryProbe && !recoveryProbeSent) {
                            Debug.Log($"[PROBE] dropped queued recovery probe generation={recoveryProbeSeqNo} (no matching TransportDisconnected candidate)");
                        }
                    } finally {
                        // The self-loopback queue now owns the slot; returning it here would hand it out while pending.
                        if (!selfLoopbackEnqueued) {
                            ReturnUpsyncSnapshotBuffer(toSendBuffer);
                        }
                    }
                }
            }
        } catch (ObjectDisposedException ex1) {

        } catch (Exception ex) {
            Debug.LogWarning($"p2pSession is stopping for 'send' upon exception @localSeqNo={localSeqNo}; ex={ex}");
            if (!sessionCancellationToken.IsCancellationRequested) {
                sessionCancellationTokenSource.Cancel(); // A dead send loop must end the other loops so the task can be restarted on rejoin.
            }
        } finally {
            while (senderBuffer.TryTake(out BufferedSnapshot pending)) {
                ReturnUpsyncSnapshotBuffer(pending.Bytes);
            }
            Debug.Log($"Ends p2pSession 'send' loop @localSeqNo={localSeqNo}");
        }
    }

    ~SteamP2PSessionManager() {
        clearPassiveCallbacks();
        if (null != m_LobbyMatchList) {
            m_LobbyMatchList.Dispose();
            m_LobbyMatchList = null;
        }


        Debug.Log($"~SteamP2PSessionManager done");
    }
}
