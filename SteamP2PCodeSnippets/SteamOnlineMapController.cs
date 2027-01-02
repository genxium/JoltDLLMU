using Google.Protobuf;
using JoltCSharp;
using jtshared;
using Steamworks;
using System;
using System.Collections;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;
using UnityEngine;
using UnityEngine.AddressableAssets;
using UnityEngine.SceneManagement;
using static JoltCSharp.Bindings;

public class SteamOnlineMapController : AbstractJoltMapController {

    /// <summary>
    /// Rollback netcode: no hitstop. Freezing the camera (and pausing a hit character's anim) is a single-player
    /// feel device; under rollback it can fire again on a re-applied frame and stutter the presentation.
    /// </summary>
    protected override bool supportsHitStop {
        get { return false; }
    }
    public UISoundSource uiSoundSource;

    protected const int DEFAULT_AUTO_REJOIN_QUOTA = 1;
    protected int upsyncSeqNo = 0;
    protected int autoRejoinQuota = DEFAULT_AUTO_REJOIN_QUOTA;

    protected const float freezeIfdLagMilliseconds = 300.0f;
    protected const int freezeRdfLagThreshold = (int)(PbPrimitivesOverride.BATTLE_DYNAMICS_FPS * freezeIfdLagMilliseconds / 1000.0f);

    protected const float slowDownIfdLagMilliseconds = 130.0f;
    protected const int slowDownRdfLagThreshold = (int)(PbPrimitivesOverride.BATTLE_DYNAMICS_FPS * slowDownIfdLagMilliseconds / 1000.0f);

    protected int InputScaleFramesRuntime => PbPrimitivesOverride.Instance.getUnderlying().InputScaleFrames;
    protected int freezeIfdLagThreshold => (freezeRdfLagThreshold >> InputScaleFramesRuntime);
    protected int slowDownIfdLagThreshold => (slowDownRdfLagThreshold >> InputScaleFramesRuntime);

    protected int frozenRdfCount = 0;
    protected int frozenGracingRdfCnt = 0;
    protected const int frozenRdfCountLimit = (PbPrimitivesOverride.BATTLE_DYNAMICS_FPS) + (PbPrimitivesOverride.BATTLE_DYNAMICS_FPS >> 1);
    protected const int frozenRdfCountDaRegularBroadcastingThreshold = (frozenRdfCountLimit * 1 / 2);
    // Fixed release window for the legacy ifd-lag freeze. "frozenRdfCount" counts consecutive frozen rdf only (it is
    // zeroed on every step outside a frozen grace period), so after "frozenRdfCountLimit" frozen rdf a peer is let
    // through for this long, so two mutually-stalled peers cannot deadlock.
    protected const int frozenGracePeriodRdfCount = PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;

    /*
    This brake covers the case where the peer that stalled and burst ahead is no longer the lobby owner,
    so nothing else holds its clock back while the new host catches up.
    [RESYNC] "timer-gap brake" for a non-owner peer whose battle clock has run ahead of the host's.

    Scenario: a peer is the lobby owner, its process stalls (e.g. Wi-Fi switch) and then Unity's fixed-timestep
    catch-up loop steps a burst of rdf, so its "csharpTimerRdfId" (and thus the on-screen countdown) ends up e.g.
    180 rdf == 3s ahead of the host's. The lobby owner migrates to the other player, so the ahead peer is no longer
    the frame authority. From then on the existing "ifd lag" brakes are no help:

    - they are keyed on the confirmed-ifd lag ("slowDownIfdLagThreshold" = 3 ifd, "freezeIfdLagThreshold" = 9 ifd at
      the runtime scale), not on the timer difference -- and on the peer that used to be the Lobby owner (its own produced
      DaRegular was adopted by itself via the owner-signal loopback), that lag reads near zero even when its
      "csharpTimerRdfId" is seconds ahead;
    - the slow-down only halves its rate, and the freeze path releases it through "startFrozenGracePeriod"
      ("frozenRdfCountLimit" = 90 rdf frozen, then "frozenGracePeriodRdfCount" = 60 rdf let through), so a timer skew is
      held at best and widened at worst instead of being closed;
    - they are symmetric: a braked peer emits nothing, so the other peer stalls and brakes too, hence a mutual-freeze
      "avalanche" that preserves the offset instead of closing it.

    This brake instead engages only once the peer is 2s ahead ("RESYNC_ENGAGE_RDF" = 120 rdf, wide enough to ignore
    ordinary prediction jitter) and lets go only once it is back within "freezeRdfLagThreshold" = 18 rdf (300ms, the
    same tolerance the fast path uses); because the enter and exit thresholds differ, it cannot toggle every tick.
    It NEVER enters a frozen grace period while engaged, so the ahead peer really stays put for the ~3s the host
    needs to catch up. It only ever applies to a non-owner: the lobby owner is the frame authority and must keep
    making progress (its own authoritative DaRegular production/adoption already advances its confirmed front).
    */
    protected const int RESYNC_ENGAGE_RDF = 2 * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
    protected const int RESYNC_BRAKE_MAX_RDF = 20 * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS; // [WARNING] Safety valve, a brake on for this long gives up, so a stuck resync cannot freeze the match forever; a rejoin, or an ownership change after the give-up, re-arms it
    // 32 rdf (~533 ms): reliable UPSYNC already covers ordinary loss, while the 2 s dead-man window still gets several
    // replays.
    protected const int RESYNC_RETRANSMIT_INTERVAL_RDF = 32;
    protected const float RESYNC_RETRANSMIT_INTERVAL_SECONDS = (float)RESYNC_RETRANSMIT_INTERVAL_RDF / PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
    protected const int RESYNC_RETRANSMIT_MIN_FROZEN_RDF = 8; // Only repair holes after ~133ms of being stuck
    protected const int RESYNC_WAIT_LOG_INTERVAL_RDF = PbPrimitivesOverride.BATTLE_DYNAMICS_FPS; // ~1s between "[RESYNC-WAIT]" heartbeat lines
    // How long the braked peer tolerates an unacknowledged replay before it treats the host as "suspectedDisconnecting"
    // (still punching, not yet forfeited). Kept well below "SUSPECTED_DISCONNECTING_TIMEOUT_MILLIS" so the whole outage
    // budget stays near a few seconds: 2s + 5s.
    protected const float RESYNC_NO_ACK_TIMEOUT_MILLIS = 2000.0f;
    protected int resyncLastObservedUdpLcacIfdId = -2;
    protected float resyncLastUdpLcacAdvanceAtRealtime = 0.0f;
    // True once the clock-gap brake gave up waiting for the Lobby owner (host) to catch up within RESYNC_BRAKE_MAX_RDF.
    // Only a NON-owner peer brakes, so this latch is only meaningful for the non-owner: an owner never waits for itself,
    // and a peer that never actually left the lobby (AlreadyInTarget) keeps this latch rather than resetting it. Reset on
    // a real rejoin/ownership change so the brake can re-arm.
    protected bool resyncGaveUpWaitingForOwner = false;
    // 255 == not observed yet; otherwise 0/1 for the last seen "am I the lobby owner". Host migration changes this without
    // any lobby join/quit event, so it is the only place the clock-gap brake can learn that it should be re-armed.
    protected byte resyncLastObservedSelfIsOwner = 255;
    // How long a failed session stays "suspectedDisconnecting" (still transmitted to, not forfeited) before the peer is
    // recorded as disconnected -- long enough to ride out a Wi-Fi switch, short enough not to stall the match. The peer
    // is re-punched on the interval below while it is suspected.
    protected const float SUSPECTED_DISCONNECTING_TIMEOUT_MILLIS = 5000.0f;
    protected const long SUSPECTED_DISCONNECTING_REPUNCH_INTERVAL_MILLIS = 1000;
    protected long lastSuspectedDisconnectingPunchTick = 0;
    protected bool resyncTimerGapBrake = false;
    protected int resyncBrakeRdfCnt = 0;
    protected float resyncLastRetransmitAtRealtime = -1.0f;
    // Diagnostics only, for the "[RESYNC-WAIT]" heartbeat and the engage/release lines
    protected bool resyncLogEnabled = true;
    protected int resyncWaitLogRdfCnt = 0;
    protected int resyncRetransmitSentCnt = 0;
    protected int resyncRetransmitEmptyCnt = 0;
    protected int resyncRetransmitLastBytes = 0;
    protected int resyncRetransmitLastStIfdId = -1;
    protected int resyncRetransmitLastEdIfdId = -1;

    protected const int acIfdLagThreshold = (PbPrimitivesOverride.FRONTEND_WS_RECV_BYTE_LENGTH / 5);
    protected bool acLagShouldLockStep = false;

    public SteamNetworkDoctorInfo networkInfoPanel;
    protected bool ifdFrontShouldLockStep = false;
    protected bool ifdFrontShouldFreeze = false;
    protected bool localTimerEnded = false;
    protected bool frameLogDumped = false;
    protected bool timerEndedRdfDerivedFromAllConfirmedInputFrameDownsync = false;

    public const int DEFAULT_TIMEOUT_FOR_LAST_ALL_CONFIRMED_IFD = 10000; // in milliseconds;
    protected int timeoutMillisAwaitingLastAllConfirmedInputFrameDownsync = DEFAULT_TIMEOUT_FOR_LAST_ALL_CONFIRMED_IFD;

    public SteamPlayerWaitingPanel playerWaitingPanel;
    public SteamArenaCharacterSelectPanel characterSelectPanel;

    public ArenaModeSettings arenaModeSettings;

    public SteamRejoinPrompt rejoinPrompt;
    public AcknowledgePrompt acknowledgePrompt;

    protected DownsyncSnapshot downsyncSnapshotHolder = new DownsyncSnapshot();

    public ReadyGo readyGoPanel;
    public SettlementPanel settlementPanel;

    protected int lastSentIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;

    // A reference snapshot's ifd batch can span the whole 60 s input buffer; 16 KiB only fits a short gap.
    // Owner reference snapshots travel on "ownerSignalSend" (SteamNetworkingMessages permits up to 512 KiB), so
    // size the producer for the full batch instead of letting "FRONTEND_ProduceDownsyncSnapshot" reject it at the
    // old 16 KiB limit.
    protected const int OUTGOING_DOWNSYNC_SNAPSHOT_BUFFER_BYTES = SteamP2PSessionManager.DOWNSYNC_SNAPSHOT_BUFFER_BYTES;

    protected int lastSentRefRdfIdAsOwner = -1;
    // Scheduling is based on the last *attempt*, not on the last successful send. A producer failure must not make
    // the owner re-run production on every FixedUpdate.
    protected int lastRefBroadcastAttemptAtTimerRdfIdAsOwner = -1;
    protected int REF_RDF_ID_INTERVAL_RDF_CNT = 5 * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;

    protected SteamP2PSessionManager p2pSessionManager;

    protected virtual void bindP2PSessionManager() {
        p2pSessionManager = SteamP2PSessionManager.Instance;
    }

    public void OnLobbyCreated() {
        // A created lobby is a fresh room; a rejoin prompt/timer left over from the previous battle must not adopt it.
        DisposeRejoinTimer("OnLobbyCreated");
        hideRejoinPrompt();
        // Resetting a rejoin state to IDLE here cannot strand the fresh lobby: CreateLobby is only ever issued when
        // battleState is already IDLE (GO resets to IDLE before FindAvailableLobbies; the LobbyEnter-failure fallback
        // requires IDLE >= battleState). The created lobby's self-enter LobbyEnter_t (which may arrive before
        // LobbyCreated_t) then hits OnLobbyEntered at IDLE and adopts the room as WAITING, so this branch is purely
        // defensive against a stale rejoin state that survived from a previous battle. IsInRejoinState's
        // AWAITING_AUTO_REJOIN is the WS backend's state, never set here, so this can never abandon a WS rejoin.
        if (IsInRejoinState) {
            Debug.LogWarning($"OnLobbyCreated: cancelling pending rejoin state (was battleState={battleState}); adopting the new lobby as a fresh room.");
            battleState = PbPrimitivesOverride.ROOM_STATE_IDLE;
        }
    }

    public void OnLobbyCreateFailed() {
        characterSelectPanel.ToggleUIInteractability(true);
        characterSelectPanel.TogglePlayerInput(true);
    }

    // Rejoin deadline on the main thread. The previous System.Threading.Timer fired its callback on a ThreadPool
    // thread (touching Unity UI via rejoinPrompt.OnCancel) and carried no per-attempt identity, so a surviving timer
    // could abort a later rejoin attempt. A single deadline checked in Update avoids both; -1 means "not armed".
    private float rejoinDeadlineAtRealtime = -1.0f;
    public bool DisposeRejoinTimer(in string motivation) {
        if (-1.0f == rejoinDeadlineAtRealtime) {
            return false;
        }
        rejoinDeadlineAtRealtime = -1.0f;
        //Debug.Log($"{motivation}: DisposeRejoinTimer");
        return true;
    }

    // True while the client is mid-rejoin. The only states this Steam P2P controller actually enters are
    // FRONTEND_REJOINING and AWAITING_MANUAL_REJOIN; FRONTEND_AWAITING_AUTO_REJOIN is set only by the sibling
    // OnlineMapController (WS backend, OnlineMapController.onWsSessionClosed), never by this controller, so it is
    // dead here and included only for symmetry -- the DaRegular guard and OnLobbyCreated cannot interact with it.
    protected bool IsInRejoinState =>
        PbPrimitivesOverride.ROOM_STATE_FRONTEND_REJOINING == battleState
        || PbPrimitivesOverride.ROOM_STATE_FRONTEND_AWAITING_AUTO_REJOIN == battleState
        || PbPrimitivesOverride.ROOM_STATE_FRONTEND_AWAITING_MANUAL_REJOIN == battleState;

    private void hideRejoinPrompt() {
        if (null == rejoinPrompt) {
            return;
        }
        rejoinPrompt.ToggleUIInteractability(false);
        rejoinPrompt.TogglePlayerInput(false);
        rejoinPrompt.gameObject.SetActive(false);
    }

    protected bool startP2PSessionTaskIfNotYet() {
        if (null != p2pSessionTask) {
            if (!p2pSessionTask.IsCompleted) return false;
            Debug.LogWarning($"Restarting completed p2pSessionTask (status={p2pSessionTask.Status}); disposing the previous instance.");
            try {
                p2pSessionTask.Dispose();
            } catch (Exception ex) {
                Debug.LogWarning($"Failed to dispose completed p2pSessionTask: {ex}");
            }
            p2pSessionTask = null;
            if (null != p2pSessionCancellationTokenSource) {
                try {
                    p2pSessionCancellationTokenSource.Dispose();
                } catch (ObjectDisposedException) {
                }
                p2pSessionCancellationTokenSource = null;
            }
        }
        p2pSessionCancellationTokenSource = new CancellationTokenSource();
        p2pSessionCancellationToken = p2pSessionCancellationTokenSource.Token;
        p2pSessionTask = Task.Run(async () => {
            await p2pSessionManager.OpenSession(p2pSessionCancellationToken, p2pSessionCancellationTokenSource);
        });
        return true;
    }

    public void OnLobbyEntered() {
        if (PbPrimitivesOverride.ROOM_STATE_FRONTEND_REJOINING == battleState) {
            Debug.LogWarning($"OnLobbyEntered at csharpTimerRdfId={csharpTimerRdfId} with battleState=ROOM_STATE_FRONTEND_REJOINING, awaiting RefRdf in DownsyncSnapshot...");
            bool startedp2pSessionTask = startP2PSessionTaskIfNotYet();
            if (startedp2pSessionTask) {
                Debug.Log($"Started/restarted p2pSessionTask in OnLobbyEntered rejoin branch at battleState={battleState}, currentLobbyId={p2pSessionManager.GetCurrentLobbyId()}");
            }
            p2pSessionManager.PunchPeers();
            // Refresh the deadline: LobbyEnter just succeeded, so the RefRdf (DaRegular) gets a fresh 10s. It is armed
            // on JoinRequested (AttemptToRejoinBattle) and cleared on DirectSnatch recovery, OnRejoinFailed, and cancel.
            rejoinDeadlineAtRealtime = Time.realtimeSinceStartup + 10.0f;
        } else if (PbPrimitivesOverride.ROOM_STATE_WAITING >= battleState) {
            characterSelectPanel.ToggleUIInteractability(false);
            characterSelectPanel.gameObject.SetActive(false);

            playerWaitingPanel.ToggleUIInteractability(true);
            playerWaitingPanel.gameObject.SetActive(true);
            battleState = PbPrimitivesOverride.ROOM_STATE_WAITING;

            bool startedp2pSessionTask = startP2PSessionTaskIfNotYet();
            if (startedp2pSessionTask) {
                Debug.Log($"Started new p2pSessionTask in OnLobbyEntered at battleState={battleState}, currentLobbyId={p2pSessionManager.GetCurrentLobbyId()}");
            }
        }
    }

    public void OnLobbyEnterFailed() {
        characterSelectPanel.ToggleUIInteractability(true);
        characterSelectPanel.TogglePlayerInput(true);
    }

    public void OnLobbyMembersUpdatedWhenWaiting(in SteamBinding[] newMemberList, in string callStackHint) {
        Debug.Log($"{callStackHint} Lobby members updated when waiting, battleState={battleState}:\n");
        for (int i = 0; i < newMemberList.Length; i++) {
            var member = newMemberList[i];
            if (CSteamID.Nil.m_SteamID == member.UlSteamId || PbPrimitivesOverride.SPECIES_NONE_CH == member.ChSpeciesId) {
                break;
            }
            var selfSteamID = SteamUser.GetSteamID();
            var selfUlSteamID = selfSteamID.m_SteamID;
            if (member.UlSteamId == selfUlSteamID) {
                selfJoinIndexArrIdx = i;
                selfJoinIndexInt = selfJoinIndexArrIdx + 1;
                selfJoinIndex = (uint)selfJoinIndexInt;
                selfJoinIndexMask = (1UL << selfJoinIndexArrIdx);
                selfPlayerId = $"steam_{selfUlSteamID}";
                selfPlayerInfo = new PlayerMetaInfo {
                    PlayerId = selfPlayerId,
                    JoinIndex = selfJoinIndex,
                    BulletTeamId = downsyncSnapshotHolder.PeerBulletTeamId
                };
                Debug.Log($"selfJoinIndex={i + 1}: memberSteamID={member.UlSteamId}, chSpeciesId={member.ChSpeciesId}");
            } else {
                Debug.Log($"joinIndex={i + 1}: memberSteamID={member.UlSteamId}, chSpeciesId={member.ChSpeciesId}");
            }
        }

        if (null != playerWaitingPanel && playerWaitingPanel.gameObject.activeSelf) {
            playerWaitingPanel.OnParticipantChange(newMemberList);
        }
    }

    public void OnSelfKickedOutOfLobby() {
        if (null != playerWaitingPanel && playerWaitingPanel.gameObject.activeSelf) {
            playerWaitingPanel.OnCancel(null);
            OnWaitingInterrupted();
        }
    }

    public void OnLobbySelfLeft(in string motivation) {
        if (PbPrimitivesOverride.ROOM_STATE_IN_BATTLE == battleState) {
            if (localTimerEnded) {
                // Finalizing: the FixedUpdate settlement handler stops the battle after the <=10s confirmation timeout.
                // Do NOT rejoin here -- FRONTEND_REJOINING would make FixedUpdate early-return (it only steps IN_BATTLE),
                // so the settlement would never run and the client would strand if the rejoin cannot complete (the host
                // may have already stopped broadcasting after match end).
                Debug.Log($"OnLobbySelfLeft with selfJoinIndex={selfJoinIndex}, battleState={battleState}, autoRejoinQuota={autoRejoinQuota} finalizing battle, leaving IN_BATTLE to settle: {motivation}");
                return;
            }
            int timerRdfId = -1, chaserRdfIdLowerBound = -1, lcacIfdId = -1, udpLcacIfdId = -1, toGenIfdId = -1, localRequiredIfdId = -1;
            bool inFrozenGracePeriod = (frozenRdfCount >= frozenRdfCountLimit);
            ifdFrontShouldFreeze = false;
            unsafe {
                fixed (int* newChaserRdfIdPtr = &newChaserRdfId) {
                    bool ok1 = Bindings.FRONTEND_GetRdfAndIfdIds(battle, &timerRdfId, newChaserRdfIdPtr, &chaserRdfIdLowerBound, &lcacIfdId, &udpLcacIfdId, &toGenIfdId, &localRequiredIfdId);
                    if (!ok1) {
                        return;
                    }
                }
            }
            if (csharpTimerRdfId < chaserRdfIdLowerBound) {
                // [REMINDER] By the time "LobbyChatUpdate_t" reaches "onLobbyChatUpdated" -> "OnLobbySelfLeft", P2P packet transmission usually still works via "SteamNetworkingMessages SDK" -- in that case we shouldn't rejoin, or it causes lagging noise.
                Debug.Log($"OnLobbySelfLeft with selfJoinIndex={selfJoinIndex}, battleState={battleState}, autoRejoinQuota={autoRejoinQuota} but no need to rejoin either automatically or manually because (csharpTimerRdfId={csharpTimerRdfId} < chaserRdfIdLowerBound={chaserRdfIdLowerBound}), (toGenIfdId={toGenIfdId}, lcacIfdId={lcacIfdId}): {motivation}");
            } else {
                AttemptToRejoinBattleResult rejoinResult = AttemptToRejoinBattleResult.NotLive;
                if (0 < autoRejoinQuota) {
                    rejoinResult = AttemptToRejoinBattle();
                }
                if (AttemptToRejoinBattleResult.JoinRequested == rejoinResult) {
                    Debug.Log($"OnLobbySelfLeft with selfJoinIndex={selfJoinIndex}, battleState={battleState}, autoRejoinQuota={autoRejoinQuota} need auto rejoin because (csharpTimerRdfId={csharpTimerRdfId} >= chaserRdfIdLowerBound={chaserRdfIdLowerBound}), (toGenIfdId={toGenIfdId}, lcacIfdId={lcacIfdId}): {motivation}");
                    --autoRejoinQuota;
                } else if (AttemptToRejoinBattleResult.AlreadyInTarget == rejoinResult) {
                    Debug.Log($"OnLobbySelfLeft with selfJoinIndex={selfJoinIndex}, battleState={battleState}, autoRejoinQuota={autoRejoinQuota} already in target, battle resumed (csharpTimerRdfId={csharpTimerRdfId} >= chaserRdfIdLowerBound={chaserRdfIdLowerBound}), (toGenIfdId={toGenIfdId}, lcacIfdId={lcacIfdId}): {motivation}");
                } else {
                    Debug.Log($"OnLobbySelfLeft with selfJoinIndex={selfJoinIndex}, battleState={battleState}, autoRejoinQuota={autoRejoinQuota} need manual rejoin because (csharpTimerRdfId={csharpTimerRdfId} >= chaserRdfIdLowerBound={chaserRdfIdLowerBound}), (toGenIfdId={toGenIfdId}, lcacIfdId={lcacIfdId}): {motivation}");
                    battleState = PbPrimitivesOverride.ROOM_STATE_FRONTEND_AWAITING_MANUAL_REJOIN;
                }
            }
        }
    }

    public void OnLobbyPeerLeft(in uint joinIndex, in string motivation) {
        Debug.Log($"OnLobbyPeerLeft with peerJoinIndex={joinIndex}, csharpTimerRdfId={csharpTimerRdfId}, battleState={battleState}: {motivation}.");
    }

    public void OnSessionWithPeerFailed(in ulong peerUlSteamID, in uint peerJoinIndex) {
        Debug.Log($"OnSessionWithPeerFailed with peerUlSteamID={peerUlSteamID}, peerJoinIndex={peerJoinIndex}, battleState={battleState}, currentLobbyId={p2pSessionManager.GetCurrentLobbyId()}, thread ud={Thread.CurrentThread.ManagedThreadId}.");
        // A session failure is not a leave: closing immediately would silence "AutoRestartBrokenSession". The peer is
        // only recorded once "sweepSuspectedDisconnectingPeers" times out, via AddDisconnectedRecord.
        if (p2pSessionManager.MarkPeerSuspectedDisconnecting(peerJoinIndex, SteamP2PSessionManager.PeerDisconnectCause.SessionFailure, $"OnSessionWithPeerFailed/peerUlSteamID={peerUlSteamID}")) {
            p2pSessionManager.PunchPeers();
        }
    }

    // Dev-only manual hole punch, also callable from the editor/MCP so it doubles as a console command during playtests.
    public void PunchPeersForDebug(string motivation) {
        if (CSteamID.Nil == p2pSessionManager.GetCurrentLobbyId()) {
            Debug.LogWarning($"[PUNCH] ignored ({motivation}): no lobby, battleState={battleState}");
            return;
        }
        int suspectedCnt = p2pSessionManager.GetSuspectedDisconnectingPeerJoinIndices().Length;
        Debug.Log($"[PUNCH] manual hole punch ({motivation}), battleState={battleState}, csharpTimerRdfId={csharpTimerRdfId}, disconnectedPeerCnt={p2pSessionManager.GetDisconnectedPeerJoinIndicesCount()}, settledPeerCnt={p2pSessionManager.GetSettledPeerJoinIndicesCount()}, suspectedDisconnectingCnt={suspectedCnt}");
        p2pSessionManager.PunchPeers();
    }

    // Resolves a "suspectedDisconnecting" peer once the link has been silent for the whole window, and keeps re-punching
    // meanwhile so ICE gets another chance -- the in-battle analogue of the prepare phase's "PunchPeers". Main thread.
    protected void sweepSuspectedDisconnectingPeers() {
        var suspected = p2pSessionManager.GetSuspectedDisconnectingPeerJoinIndices();
        // A zero mask proves no peer is settled, so skip per-peer reason probes while every peer is available.
        if (0 == suspected.Length
            && (0 == p2pSessionManager.GetUnavailablePeerJoinIndicesCount()
                || 0 == p2pSessionManager.GetSettledPeerJoinIndicesCount())) {
            return;
        }
        long nowTick = SteamP2PSessionManager.NowMonotonicMillis();
        if (nowTick - lastSuspectedDisconnectingPunchTick >= SUSPECTED_DISCONNECTING_REPUNCH_INTERVAL_MILLIS) {
            lastSuspectedDisconnectingPunchTick = nowTick;
            p2pSessionManager.PunchPeers();
        }
        foreach (var peerJoinIndex in suspected) {
            // Claim before deciding: the main-thread snapshot poll or a lobby callback may clear the entry at any
            // moment, and a forfeit decided from a stale read would overwrite that recovery.
            if (!p2pSessionManager.TryClaimSuspectedDisconnecting(peerJoinIndex, out long sinceTick, out SteamP2PSessionManager.PeerDisconnectCause cause)) {
                continue;
            }
            long elapsedMillis = nowTick - sinceTick;
            if (elapsedMillis < SUSPECTED_DISCONNECTING_TIMEOUT_MILLIS) {
                p2pSessionManager.RestoreSuspectedDisconnecting(peerJoinIndex, sinceTick, cause);
                continue;
            }
            if (SteamP2PSessionManager.PeerDisconnectCause.ResyncNoAck == cause) {
                bool settled = p2pSessionManager.MarkPeerSettled(peerJoinIndex, cause, "suspectedDisconnecting timeout");
                Debug.LogWarning($"[SUSPECT] peerJoinIndex={peerJoinIndex} did not come back within {elapsedMillis}ms, settling with a stale-session close while keeping sends/AutoRestart enabled (settled={settled}, cause={cause}), battleState={battleState}, csharpTimerRdfId={csharpTimerRdfId}");
            } else {
                bool promoted = p2pSessionManager.AddDisconnectedRecord(peerJoinIndex, cause, "suspectedDisconnecting timeout");
                Debug.LogError($"[SUSPECT] peerJoinIndex={peerJoinIndex} did not come back within {elapsedMillis}ms, recording it as disconnected (promoted={promoted}, cause={cause}), battleState={battleState}, csharpTimerRdfId={csharpTimerRdfId}");
            }
        }
    }

    // Native owns peer inactivity state (opaque uint32_t reason per peer + derived inactive bit); C# owns the reason
    // table (PeerInactiveReason) and maps it to transport behavior. These wrappers only probe/transition that state.
    public uint GetPeerInactiveReason(in uint joinIndex) {
        if (UIntPtr.Zero == battle) {
            return 0u;
        }
        ulong state = APP_GetPeerInactiveState(battle, joinIndex);
        return (PeerInactiveState.Invalid == state) ? 0u : PeerInactiveState.GetReason(state);
    }

    public ulong TrySetPeerInactive(in uint joinIndex, in uint reason) {
        return (UIntPtr.Zero == battle) ? PeerInactiveState.Invalid : APP_TrySetPeerInactive(battle, joinIndex, reason);
    }

    public ulong TryClearPeerInactive(in uint joinIndex, in uint expectedReasonMask) {
        return (UIntPtr.Zero == battle) ? PeerInactiveState.Invalid : APP_TryClearPeerInactive(battle, joinIndex, expectedReasonMask);
    }

    public int CountPeersWithInactiveReason(in uint reason) {
        if (UIntPtr.Zero == battle) {
            return 0;
        }
        int count = 0;
        for (int joinIndex = 1; joinIndex <= roomCapacity; ++joinIndex) {
            ulong state = APP_GetPeerInactiveState(battle, (uint)joinIndex);
            if (ulong.MaxValue != state && reason == (uint)(state & 0xFFFFFFFFul)) {
                ++count;
            }
        }
        return count;
    }

    public int GetInactivePeerCount() {
        if (UIntPtr.Zero == battle) {
            return 0;
        }
        ulong inactiveMask = APP_GetPeerInactiveMask(battle);
        int count = 0;
        while (0UL != inactiveMask) {
            inactiveMask &= (inactiveMask - 1UL);
            ++count;
        }
        return count;
    }

    // Used when "ResetP2PSession"/"onLobbyEntered" reset peer availability. A mid-battle rejoin uses
    // "FRONTEND_DirectSnatch", not "ResetStartRdf", so both the inactive bits and their opaque reasons must be cleared
    // natively. Deliberately not gated on "ROOM_STATE_IN_BATTLE": "onLobbyEntered" runs in the rejoining state; the
    // battle-handle guard keeps the pre-battle reset path safe.
    public bool ClearAllPeerInactive(in string motivation) {
        if (UIntPtr.Zero == battle) {
            p2pSessionManager?.ResetPeerInactiveSnapshot();
            return false;
        }
        ulong before = APP_GetPeerInactiveMask(battle);
        APP_ClearAllPeerInactive(battle);
        p2pSessionManager?.ResetPeerInactiveSnapshot();
        ulong after = APP_GetPeerInactiveMask(battle);
        if (0UL != before || 0UL != after) {
            Debug.Log($"[REJOIN-MASK] cleared native inactive mask {before:X}->{after:X} (selfJoinIndex={selfJoinIndex}, roomCapacity={roomCapacity}): {motivation}");
        }
        return 0UL != before;
    }

    public void OnLobbyMemberRejoined(in uint joinIndex) {
        bool isCurrentLobbyOwner = p2pSessionManager.GetIsCurrentLobbyOwner();
        Debug.Log($"OnLobbyMemberRejoined with joinIndex={joinIndex}, battleState={battleState}, thread ud={Thread.CurrentThread.ManagedThreadId}, isCurrentLobbyOwner={isCurrentLobbyOwner}.");

        startFrozenGracePeriod($"[PEER REJOINED] joinIndex={joinIndex}"); // [REMINDER] After "RemoveDisconnectedRecord(joinIndex)", all will be awaiting the first "UpsyncSnapshot" from this rejoined peer after it handles "[REJOIN SNATCH] due to `RejoinRefRdf`"
        /*
        A re-established session deserves a fresh clock-gap brake. Without this the "gave up waiting for the owner" latch
        survives the reconnect, and a non-owner peer that was left seconds ahead of the new host (the usual outcome of a
        Wi-Fi switch during host migration) never waits again -- its clock stays divergent for the rest of the match with
        no freezing at all.
        */
        if (resyncGaveUpWaitingForOwner) {
            Debug.LogWarning($"OnLobbyMemberRejoined: re-arming the clock-gap brake, it had given up after resyncBrakeRdfCnt={resyncBrakeRdfCnt} rdf.");
            resyncGaveUpWaitingForOwner = false;
            resyncBrakeRdfCnt = 0;
        }
        if (isCurrentLobbyOwner) {
            // Reference snapshots travel on the P2P owner-signal channel, the same reliable AutoRestart path as the
            // periodic broadcast. Keeping them off lobby chat avoids Steam's 4 KiB SendLobbyChatMsg limit entirely.
            produceAndBroadcastAuthoritativeDaRegularAsOwner("RejoinRefRdf");
        }
    }

    protected unsafe void handleSingleDownsyncSnapshotBytes(in byte[] snapshotBytes, in int bytesCnt, in int toGenIfdId) {
        Bindings.PreemptDownsyncSnapshotBeforeMerge(downsyncSnapshotHolder, PbPrimitivesOverride.Instance.getUnderlying());
        downsyncSnapshotHolder.MergeFrom(snapshotBytes, 0, bytesCnt); // [TODO] Reduce redundant parsing in C# by fetching parsed results from C++ interface

        switch (downsyncSnapshotHolder.Act) {
            case DownsyncAct.DaBattlePrepare:
                Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId} with battleState={battleState}, handling DaBattlePrepare in main thread");
                prepareForBattle(downsyncSnapshotHolder);
                break;
            case DownsyncAct.DaBattleStopped:
                OnBattleStopped($"@csharpTimerRdfId={csharpTimerRdfId} received DaBattleStopped with battleState={battleState}");
                StartCoroutine(delayToShowSettlementPanel());
                break;
            case DownsyncAct.DaRegular:
                // [REMINDER] When the "Lobby owner" handles a "DaRegular" (produced by its own frontend and looped back via the owner-signal self-loopback) by "FRONTEND_OnDownsyncSnapshotReceived(...)", the fields "lcacIfdId" and "udpLcacIfdId" will be incremented and thus break "lag-induced-freezing".   
                if (UIntPtr.Zero == battle || 0 > csharpTimerRdfId) {
                    // A late DaRegular from a previous battle (after onBattleStopped set csharpTimerRdfId == -1) can sit
                    // in the queue while battleState is IDLE/WAITING/PREPARE, which Update does NOT early-return for.
                    // FRONTEND_OnDownsyncSnapshotReceived below would apply it to a cleared battle, so skip it. This
                    // cannot drop a rejoin RefRdf: a Steam rejoin never has csharpTimerRdfId < 0 (the battle stays
                    // live), and the only other rejoin state AWAITING_AUTO_REJOIN is the WS backend's, never set here.
                    return;
                }
                var ifdBatch = downsyncSnapshotHolder.IfdBatch;
                /*
                if (null != downsyncSnapshotHolder.RefRdf && PbPrimitivesOverride.Instance.getUnderlying().TerminatingRenderFrameId != downsyncSnapshotHolder.RefRdfId) {
                    if (p2pSessionManager.GetIsCurrentLobbyOwner() && downsyncSnapshotHolder.RefRdfId > csharpTimerRdfId) {
                        var lastIfdId = (null != ifdBatch && 0 < ifdBatch.Count) ? (downsyncSnapshotHolder.StIfdId + ifdBatch.Count - 1) : 0;
                        Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId}, toGenIfdId={toGenIfdId}, oldLcacIfdId={newLcacIfdId}, handling DaRegular as owner, downsyncSnapshotHolder.RefRdfId={downsyncSnapshotHolder.RefRdfId}, downsyncLastIfdId={lastIfdId}");
                    }
                }
                */
                int postTimerRdfEvictedCnt = 0, postTimerRdfDelayedIfdEvictedCnt = 0;
#if DEBUG
                int debugPrevLcacIfdId = newLcacIfdId;
                int debugPrevUdpLcacIfdId = newUdpLcacIfdId;
#endif
                fixed (byte* pData = snapshotBytes)
                fixed (int* newChaserRdfIdPtr = &newChaserRdfId, newLcacIfdIdPtr = &newLcacIfdId, newUdpLcacIfdIdPtr = &newUdpLcacIfdId, maxPlayerInputFrontIdPtr = &maxPlayerInputFrontId, minPlayerInputFrontIdPtr = &minPlayerInputFrontId) {
                    Bindings.FRONTEND_OnDownsyncSnapshotReceived(battle, (char*)pData, bytesCnt, &postTimerRdfEvictedCnt, &postTimerRdfDelayedIfdEvictedCnt, newChaserRdfIdPtr, newLcacIfdIdPtr, newUdpLcacIfdIdPtr, maxPlayerInputFrontIdPtr, minPlayerInputFrontIdPtr);

                    if (0 < postTimerRdfEvictedCnt) {
                        SteamNetworkDoctor.Instance.LogForceResyncImmediatePump();
                    }
                }
#if DEBUG
                if (!p2pSessionManager.GetIsCurrentLobbyOwner()) {
                    uint debugOwnerJoinIndex = p2pSessionManager.GetJoinIndexInLobby(p2pSessionManager.GetCurrentLobbyOwnerId().m_SteamID);
                    if (PbPrimitivesOverride.Instance.getUnderlying().MagicJoinIndexInvalid != debugOwnerJoinIndex) {
                        Debug.Log($"[RESYNC-TRACE] DaRegular applied from ownerJoinIndex={debugOwnerJoinIndex}: lcac {debugPrevLcacIfdId}->{newLcacIfdId}, udpLcac {debugPrevUdpLcacIfdId}->{newUdpLcacIfdId}, settled={p2pSessionManager.IsPeerSettled(debugOwnerJoinIndex)}, disconnected={p2pSessionManager.IsPeerDisconnected(debugOwnerJoinIndex)}, brake={resyncTimerGapBrake}, gaveUp={resyncGaveUpWaitingForOwner}");
                    }
                }
#endif

                if (null != ifdBatch && 0 < ifdBatch.Count) {
                    var firstIfdId = downsyncSnapshotHolder.StIfdId;
                    var lastIfdId = downsyncSnapshotHolder.StIfdId + ifdBatch.Count - 1;
                    SteamNetworkDoctor.Instance.LogInputFrameDownsync(firstIfdId, lastIfdId);
                }

                if (null != downsyncSnapshotHolder.RefRdf && PbPrimitivesOverride.Instance.getUnderlying().TerminatingRenderFrameId != downsyncSnapshotHolder.RefRdfId) {
                    if (p2pSessionManager.GetIsCurrentLobbyOwner() && downsyncSnapshotHolder.RefRdfId > csharpTimerRdfId) {
                        int timerRdfId = -1, chaserRdfIdLowerBound = -1, localRequiredIfdId = -1;
                        bool inFrozenGracePeriod = (frozenRdfCount >= frozenRdfCountLimit);
                        ifdFrontShouldFreeze = false;
                        fixed (int* newChaserRdfIdPtr = &newChaserRdfId, pToGenIfdId = &toGenIfdId, newLcacIfdIdPtr = &newLcacIfdId, newUdpLcacIfdIdPtr = &newUdpLcacIfdId) {
                            bool ok1 = Bindings.FRONTEND_GetRdfAndIfdIds(battle, &timerRdfId, newChaserRdfIdPtr, &chaserRdfIdLowerBound, newLcacIfdIdPtr, newUdpLcacIfdIdPtr, pToGenIfdId, &localRequiredIfdId);
                            //Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId}, toGenIfdId={toGenIfdId}, newLcacIfdId={newLcacIfdId}, handling DaRegular as owner, chaserRdfIdLowerBound={chaserRdfIdLowerBound}, timerRdfId={timerRdfId}");
                        }
                    }
                    readyGoPanel.hideReady();
                    readyGoPanel.hideGo();
                    if (IsInRejoinState) {
                        autoRejoinQuota = DEFAULT_AUTO_REJOIN_QUOTA;
                        rejoinPrompt.OnCancel(null);
                        DisposeRejoinTimer("RefRdf/DirectSnatch recovery"); // rejoin succeeded: no more timeout
                        var prevCsharpTimerRdfId = csharpTimerRdfId;
                        if (FRONTEND_DirectSnatch(battle)) {
                            skipInterpolation = true;
                            forceCameraTeleport = true;
                            csharpTimerRdfId = downsyncSnapshotHolder.RefRdfId;
                            startFrozenGracePeriod($"[REJOIN SNATCH] @csharpTimerRdfId={prevCsharpTimerRdfId}->{csharpTimerRdfId}, chaserRdfIdLowerBound={downsyncSnapshotHolder.RefRdfId}, lcacIfdId={newLcacIfdId}, lastSentIfdId={lastSentIfdId}, udpLcacIfdId={newUdpLcacIfdId}");
                        }
                    }
                    // Safe because the DaRegular case is guarded by (battle != 0 && csharpTimerRdfId >= 0) at its top,
                    // so a late snapshot from a previous battle cannot reach this write.
                    battleState = PbPrimitivesOverride.ROOM_STATE_IN_BATTLE;
                    enableBattleInput(true);
                }
                break;
        }
    }

    protected unsafe void pollAndHandleFromOwnerRecvBuffer(int* pTimerRdfId, int* pNewChaserRdfId, int* pChaserRdfIdLowerBound, int* pToGenIfdId, int* pLocalRequiredIfdId) {
        while (p2pSessionManager.DequeLocalDownsyncSnapshotBytesBuffer(out byte[] recvBytes, out int recvBytesCnt, out uint fromJoinIndex)) {
            try {
                if (0u != fromJoinIndex) {
                    p2pSessionManager.ClearInBattleUnavailableOnInboundTraffic(fromJoinIndex, "downsyncSnapshotRecv");
                }
                handleSingleDownsyncSnapshotBytes(recvBytes, recvBytesCnt, *pToGenIfdId);
            } finally {
                p2pSessionManager.ReturnDownsyncSnapshotBuffer(recvBytes);
            }
        }

        int oldLcacIfdId = -1, oldUdpLcacIfdId = -1;
        bool ok1 = Bindings.FRONTEND_GetRdfAndIfdIds(battle, pTimerRdfId, pNewChaserRdfId, pChaserRdfIdLowerBound, &oldLcacIfdId, &oldUdpLcacIfdId, pToGenIfdId, pLocalRequiredIfdId);

        if (ok1 && !p2pSessionManager.GetIsCurrentLobbyOwner()) {
            //Debug.Log($"pollAndHandleFromOwnerRecvBuffer, @csharpTimerRdfId={csharpTimerRdfId}, timerRdfId={*pTimerRdfId}, newChaserRdfId={*pNewChaserRdfId}, chaserRdfIdLowerBound={*pChaserRdfIdLowerBound}, toGenIfdId={*pToGenIfdId}, localRequiredIfdId={*pLocalRequiredIfdId}, newLcacIfdId={newLcacIfdId}, newUdpLcacIfdId={newUdpLcacIfdId}");
        }
    }

    protected unsafe void handleSingleUpsyncSnapshotBytes(in IntPtr pData, in int bytesCnt) {
        fixed (int* newChaserRdfIdPtr = &newChaserRdfId, newUdpLcacIfdIdPtr = &newUdpLcacIfdId, maxPlayerInputFrontIdPtr = &maxPlayerInputFrontId, minPlayerInputFrontIdPtr = &minPlayerInputFrontId) {
            Bindings.FRONTEND_OnUpsyncSnapshotReqReceived(battle, (char*)pData, bytesCnt, newChaserRdfIdPtr, newUdpLcacIfdIdPtr, maxPlayerInputFrontIdPtr, minPlayerInputFrontIdPtr);
        }
    }

    protected unsafe void pollAndHandleUdpRecvBuffer(in int oldUdpLcacIfdId) {
        int messageCount = 0;
        int realtimeUdpLcacIfdId = oldUdpLcacIfdId;

        while (p2pSessionManager.DequeLocalUpsyncSnapshotBytesBuffer(out byte[] recvBytes, out int recvBytesCnt, out uint fromJoinIndex)) {
            try {
                if (p2pSessionManager.TryHandleRecoveryProbeInbound(recvBytes, recvBytesCnt, fromJoinIndex, "upsyncSnapshotRecv")) {
                    continue;
                }
                if (0u != fromJoinIndex) {
                    p2pSessionManager.RemoveDisconnectedRecord(fromJoinIndex, "upsyncSnapshotRecv");
                }
                fixed (byte* pData = recvBytes) {
                    handleSingleUpsyncSnapshotBytes((IntPtr)pData, recvBytesCnt);
                    SteamNetworkDoctor.Instance.LogUpsyncSnapshot(i: realtimeUdpLcacIfdId, j: newUdpLcacIfdId);
                    realtimeUdpLcacIfdId = newUdpLcacIfdId;
                    ++messageCount;
                }
            } finally {
                p2pSessionManager.ReturnUpsyncSnapshotBuffer(recvBytes);
            }
        }

        if (0 >= messageCount) {
            SteamNetworkDoctor.Instance.LogUpsyncSnapshot(i: realtimeUdpLcacIfdId, j: realtimeUdpLcacIfdId);
        }
    }

    protected void startFrozenGracePeriod(in string motivation) {
        frozenRdfCount = frozenRdfCountLimit;
        frozenGracingRdfCnt = 0;
        if (!String.IsNullOrEmpty(motivation)) {
            Debug.LogWarning($"Started frozen grace period: {motivation}");
        }
    }

    /**
    [RESYNC] Replays our own already-produced input frames over a fixed window ending at "toGenIfdId", so that a
    peer which fell behind can re-confirm the hole that keeps its own "ifdFrontShouldFreeze" engaged. This is the
    "twin" of the timer-gap brake: braking without this would stall BOTH peers, because a braked peer emits nothing
    and the other peer's "udpLcacIfdId" would then never advance (the "lag-induced-freezing avalanche").

    [WARNING] The window deliberately does NOT start at "newUdpLcacIfdId + 1": on the peer that used to be the
    lobby owner, "udpLcacIfdId" gets dragged forward to "lcacIfdId" by its own DaRegular loopback adoption
    (see "if (lcacIfdId > udpLcacIfdId) udpLcacIfdId = lcacIfdId;" in the C++ counterpart), i.e. it sits at our
    front at the moment of the host migration and knows nothing about the older frames the new host still lacks.
    A fixed-width window is therefore the only reliable lower bound available from C#, and the receiver simply skips
    the ifd ids it already has ("if (ifdId <= lcacIfdId) continue;").

    "FRONTEND_ProduceUpsyncSnapshotRequest" is callable with an arbitrary range -- the regular send path only ever
    asks for "[lastSentIfdId + 1, toGenIfdId + 1)", which by construction can never repair an already-sent-and-lost
    hole. The resulting "WsReq(UA_CMD)" travels on the UPSYNC channel, which (unlike the DOWNSYNC channel) is neither
    owner-gated on send nor filtered by sender identity on receive, and it carries only "cmd_list" (never a
    "ref_rdf"), so it can never hijack the receiver's "chaserRdfIdLowerBound".

    Deliberately NOT advancing "lastSentIfdId" here: that field belongs to the regular send path.
    */
    protected unsafe void trySendResyncRetransmit(in int toGenIfdId) {
        if (0.0f <= resyncLastRetransmitAtRealtime && (Time.realtimeSinceStartup - resyncLastRetransmitAtRealtime) < RESYNC_RETRANSMIT_INTERVAL_SECONDS) {
            return;
        }
        if (0 > toGenIfdId) {
            return;
        }
        int windowIfd = (RESYNC_BRAKE_MAX_RDF >> InputScaleFramesRuntime);
        int stIfdId = (toGenIfdId - windowIfd + 1);
        if (0 > stIfdId) {
            stIfdId = 0;
        }
        int edIfdId = toGenIfdId;
        if (stIfdId > edIfdId) {
            return;
        }
        if (stIfdId + windowIfd < edIfdId) {
            edIfdId = stIfdId + windowIfd - 1;
        }
        byte[] snapshotBytes = p2pSessionManager.RentUpsyncSnapshotBuffer(SteamP2PSessionManager.UPSYNC_SNAPSHOT_BUFFER_BYTES);
        long snapshotBytesCnt = SteamP2PSessionManager.UPSYNC_SNAPSHOT_BUFFER_BYTES;
        long* snapshotBytesCntPtr = &snapshotBytesCnt;
        bool enqueued = false;
        try {
            fixed (byte* snapshotBytesPtr = snapshotBytes) {
                int actualLastIfdInBatch = -1;
                FRONTEND_ProduceUpsyncSnapshotRequest(battle, upsyncSeqNo++, stIfdId, edIfdId + 1, &actualLastIfdInBatch, (char*)snapshotBytesPtr, snapshotBytesCntPtr);
                resyncLastRetransmitAtRealtime = Time.realtimeSinceStartup;
                if (0 < snapshotBytesCnt) {
                    int bytesCnt = (int)snapshotBytesCnt;
                    p2pSessionManager.EnqueSenderBuffer(snapshotBytes, bytesCnt);
                    enqueued = true;
                    ++resyncRetransmitSentCnt;
                    resyncRetransmitLastBytes = bytesCnt;
                    resyncRetransmitLastStIfdId = stIfdId;
                    resyncRetransmitLastEdIfdId = actualLastIfdInBatch;
#if DEBUG
                    Debug.Log($"[RESYNC-TRACE] replay #{resyncRetransmitSentCnt} ifd=[{stIfdId}, {actualLastIfdInBatch}] bytes={bytesCnt} toGenIfdId={toGenIfdId} intervalMs={RESYNC_RETRANSMIT_INTERVAL_SECONDS * 1000.0f:F0}");
#endif
                    //Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId} [RESYNC] retransmitted self cmds for ifd[{stIfdId}, {actualLastIfdInBatch}], bytesCnt={bytesCnt}, toGenIfdId={toGenIfdId}");
                } else {
                    ++resyncRetransmitEmptyCnt;
#if DEBUG
                    Debug.Log($"[RESYNC-TRACE] replay empty #{resyncRetransmitEmptyCnt} ifd=[{stIfdId}, {edIfdId}] toGenIfdId={toGenIfdId} intervalMs={RESYNC_RETRANSMIT_INTERVAL_SECONDS * 1000.0f:F0}");
#endif
                }
            }
        } finally {
            if (!enqueued) {
                p2pSessionManager.ReturnUpsyncSnapshotBuffer(snapshotBytes);
            }
        }
    }

    protected string formatResyncDiagnostics(in int localRequiredIfdId, in int toGenIfdId, in int chaserRdfIdLowerBound) {
        int gapRdf = (localRequiredIfdId - newUdpLcacIfdId);
        if (0 > gapRdf) {
            gapRdf = 0;
        }
        gapRdf <<= InputScaleFramesRuntime;
        int hostFrontEstRdf = (newUdpLcacIfdId << InputScaleFramesRuntime);
        int localRemainingRdf = (battleDurationFrames - csharpTimerRdfId);
        int hostRemainingEstRdf = (battleDurationFrames - hostFrontEstRdf);
        float fps = PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
        return $"gap={gapRdf}rdf({gapRdf / fps:F2}s), localCountdown={localRemainingRdf}rdf({localRemainingRdf / fps:F2}s), hostCountdownEst={hostRemainingEstRdf}rdf({hostRemainingEstRdf / fps:F2}s), localRequiredIfdId={localRequiredIfdId}, udpLcacIfdId={newUdpLcacIfdId}, lcacIfdId={newLcacIfdId}, toGenIfdId={toGenIfdId}, chaserRdfIdLowerBound={chaserRdfIdLowerBound}, waitedRdf={resyncBrakeRdfCnt}({resyncBrakeRdfCnt / fps:F2}s)";
    }

    public void OnWaitingInterrupted() {
        Debug.Log($"{GetType()}.onWaitingInterrupted, calling cleanupNetworkSessionsReentrantSafe");
        cleanupNetworkSessionsReentrantSafe(); // Make sure that all resources are properly deallocated        
        Debug.Log($"Replaying from character-select due to onWaitingInterrupted at battleState={battleState}.");
        battleState = PbPrimitivesOverride.ROOM_STATE_STOPPED;
        showCharacterSelection();
    }

    public void onCharacterSelectGoAction(uint speciesId) {
        Debug.Log($"Executing {GetType()}.onCharacterSelectGoAction with selectedSpeciesId={speciesId}, battleState={battleState}");

        // GO starts a fresh room search. The previous-match rejoin prompt/timer must not outlive that intent: its
        // async match-list callback would otherwise create a lobby while a stale rejoin state controls adoption.
        DisposeRejoinTimer($"{GetType()}.onCharacterSelectGoAction");
        hideRejoinPrompt();
        battleState = PbPrimitivesOverride.ROOM_STATE_IDLE;

        JoltWsSessionManager.Instance.SetSpeciesId(speciesId);
        p2pSessionManager.FindAvailableLobbies();
    }

    protected override void Start() {
        base.Start();
        uploadFilteredConfigConsts();
        bindP2PSessionManager();
        roomCapacity = 2; // [TODO] Don't hardcode!
        playerWaitingPanel.InitPlayerSlots(this, roomCapacity);
        p2pSessionManager.ResetP2PSession(this, "SteamOnlineMapController init");
        selfPlayerInfo = new PlayerMetaInfo();

        enableBattleInput(false);

        arenaModeSettings.SetCallbacks(uiSoundSource, thePostCancelledCb: () => {

        }, theExitCb: () => {
            OnBattleStopped("Exit from settings"); // [WARNING] Deliberately NOT calling "pauseAllAnimatingCharacters(false)" such that "iptmgr.gameObject" remains inactive, unblocking the keyboard control to "characterSelectPanel"! 
            showCharacterSelection();
        });

        int rdfBufferSize = 60 * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
        battle = Bindings.FRONTEND_CreateBattle(rdfBufferSize, true);

        characterSelectPanel.SetCallbacks(this, uiSoundSource, () => {
            SceneManager.LoadScene(PlayerSettingsManager.Instance.GetLoginSceneName(), LoadSceneMode.Single);
        });

        battleState = PbPrimitivesOverride.ROOM_STATE_IMPOSSIBLE;
    }

    // Replaces base.Start()'s config upload before any battle is created; clones keep offline tables intact.
    private unsafe void uploadFilteredConfigConsts() {
        var pkts = PbPrimitivesOverride.Instance.getUnderlying().Pkts;
        var configConsts = new ConfigConsts();
        foreach (var pair in PbCharactersOverride.Instance.getUnderlying()) {
            var cc = new CharacterConfig(pair.Value);
            if (null != cc.DropOptions) {
                for (int i = cc.DropOptions.Entries.Count - 1; i >= 0; i--) {
                    uint pickupType = cc.DropOptions.Entries[i].PickupType;
                    if (pkts.Coin == pickupType || pkts.DragonCrystal == pickupType) {
                        cc.DropOptions.Entries.RemoveAt(i);
                    }
                }
            }
            configConsts.CharacterConfigs.Add(pair.Key, cc);
        }
        configConsts.SkillConfigs.Add(PbSkillsOverride.Instance.getUnderlying());
        configConsts.BuffConfigs.Add(PbBuffsOverride.Instance.getUnderlying());
        configConsts.DebuffConfigs.Add(PbDebuffsOverride.Instance.getUnderlying());
        configConsts.TriggerConfigs.Add(PbTriggersOverride.Instance.getUnderlying());
        configConsts.TrapConfigs.Add(PbTrapsOverride.Instance.getUnderlying());
        configConsts.PickableConfigs.Add(PbPickablesOverride.Instance.getUnderlying());

        byte[] configsBytes = configConsts.ToByteArray();
        fixed (byte* configsBytesPtr = configsBytes) {
            ConfigConsts_Init((char*)configsBytesPtr, configsBytes.Length);
        }
    }

        /*
        The arena's air-mobility ruleset, expressed as claim bits on "skill_tree_state" -- the same bits the species tables
        key their quota maps by. All three characters leave "isolated_air_jump_and_dash_quota" at its false default, so one
        maneuver spends both quotas even where both are granted.
        */
        private static ulong arenaSkillTreeStateFor(uint speciesId) {
            var primitives = PbPrimitivesOverride.Instance.getUnderlying();
            var chSpecies = primitives.ChSpecies;
            if (chSpecies.Bladegirl == speciesId) return (primitives.AirJumpQuotaClaimMask | primitives.AirDashQuotaClaimMask);
            if (chSpecies.Bountyhunter == speciesId) return primitives.AirJumpQuotaClaimMask;
            if (chSpecies.RedRidinghood == speciesId) return primitives.AirJumpQuotaClaimMask;
            return 0UL;
        }

        /*
        "uploadFilteredConfigConsts" only ships "ConfigConsts" (character configs, skills, drops), which carries no
        per-character state, so the claim bits are seeded on the start-rdf request instead.
        */
        private void seedArenaSkillTreeStates(WsReq req) {
            if (null == req || null == req.SelfParsedRdf || 0 == req.SelfParsedRdf.Players.Count) return;
            foreach (var player in req.SelfParsedRdf.Players) {
                ulong claimBits = arenaSkillTreeStateFor(player.Chd.SpeciesId);
                if (0UL == claimBits) continue;
                if (null == req.BattleSpecificConfig) {
                    req.BattleSpecificConfig = new BattleSpecificConfig();
                }
                ulong playerUd = APP_CalcPlayerUserData(player.JoinIndex);
                req.BattleSpecificConfig.CharacterOverrides[playerUd] = new CharacterBattleSpecificConfig {
                    SkillTreeState = claimBits,
                };
                Debug.Log($"[seedArenaSkillTreeStates] playerUd={playerUd}, speciesId={player.Chd.SpeciesId}, skillTreeState={claimBits}");
            }
        }

    protected virtual unsafe void prepareForBattle(DownsyncSnapshot prepareSignal) {
        if (PbPrimitivesOverride.ROOM_STATE_WAITING != battleState) {
            return;
        }

        p2pSessionManager.SetLockedLobbyMemberBindingsWhenWaiting(prepareSignal.PeerSteamBindingList);
        // Clear stale inactive state before PunchPeers; otherwise a peer that left during WAITING can
        // gate its own opening hole punch through the leftover snapshot.
        ClearAllPeerInactive($"{GetType()}.prepareForBattle");
        p2pSessionManager.PunchPeers();

        var speciesIdList = new uint[roomCapacity];
        for (int i = 0; i < roomCapacity; i++) {
            speciesIdList[i] = prepareSignal.PeerSteamBindingList[i].ChSpeciesId;
        }
        frameLogEnabled = downsyncSnapshotHolder.PrepareInfo.FrameLogEnabled;
        frameLogDumped = false;
        Bindings.APP_SetFrameLogEnabled(battle, frameLogEnabled);
        resetCurrentMatch(downsyncSnapshotHolder.PrepareInfo.StageName);
        preallocateFrontendOnlyHolders();
        calcCameraCaps();
        cachedWsReqForStartRdf = createSelfParsedStartRdf(speciesIdList);
        seedArenaSkillTreeStates(cachedWsReqForStartRdf);

        foreach (var player in cachedWsReqForStartRdf.SelfParsedRdf.Players) {
            if (player.JoinIndex == selfJoinIndex) {
                selfPlayerInfo.BulletTeamId = player.Chd.BulletTeamId;
            }
        }

        cachedWsReqForStartRdf.Act = UpsyncAct.UaSelfParsedRdf;
        cachedWsReqForStartRdf.BattleDurationSeconds = battleDurationSeconds;
        cachedWsReqForStartRdf.JoinIndex = selfJoinIndex;

        applyRdf(cachedWsReqForStartRdf.SelfParsedRdf, null, 0);
        if (null != networkInfoPanel) {
            networkInfoPanel.gameObject.SetActive(true);
        }
        playerWaitingPanel.ClearAvatars(); // [REMINDER] Clear before the panel is hidden, so that the next lobby can't inherit any avatar of the previous round.
        playerWaitingPanel.gameObject.SetActive(false);
        characterSelectPanel.gameObject.SetActive(false);

        // Debug.Log($"[DaBattlePrepare] with battleState={battleState}, teleport camera to selfPlayer");

        byte[] buffer = cachedWsReqForStartRdf.ToByteArray();
        fixed (byte* bufferPtr = buffer) {

            FRONTEND_ResetStartRdf(battle, (char*)bufferPtr, buffer.Length, selfJoinIndex, selfPlayerId, selfCmdAuthKey);

            newChaserRdfId = 0;

            int preparedStRdfId = 0, preparedEdRdfId = 0;
            Bindings.APP_GetRdfBufferBounds(battle, &preparedStRdfId, &preparedEdRdfId);
            Debug.Log($"[DaBattlePrepare] Now preparedStRdfId={preparedStRdfId}, preparedEdRdfId={preparedEdRdfId}");
        }
        p2pSessionManager?.ResetPeerInactiveSnapshot();

        rejoinPrompt.SetCallbacks(this, uiSoundSource, () => {

        });

        rdfHolder = cachedWsReqForStartRdf.SelfParsedRdf;
        forceCameraTeleport = true;
        battleState = PbPrimitivesOverride.ROOM_STATE_PREPARE;

        readyGoPanel.playReadyAnim(() => { }, () => {
            int startedStRdfId = 0, startedEdRdfId = 0;
            Bindings.APP_GetRdfBufferBounds(battle, &startedStRdfId, &startedEdRdfId);
            Debug.Log($"About to start battle, now startedStRdfId={startedStRdfId}, startedEdRdfId={startedEdRdfId}");
            readyGoPanel.playGoAnim();
            battleState = PbPrimitivesOverride.ROOM_STATE_IN_BATTLE;
            csharpTimerRdfId = PbPrimitivesOverride.Instance.getUnderlying().StartingRenderFrameId;
            startFrozenGracePeriod("ReadyGo");
            bgmSource.Play();
            Debug.Log($"Battle started by local ready-go timer!");
            /*
             [WARNING] Peers having big network-delay with the "Lobby owner" and/or "slow CPU" might start the battle significantly slower than others (i.e. more unfair compared with "OnlineJoltMapController" using "jtbattlesrv").
             */
        });
    }

    public long GetBattleState() {
        return battleState;
    }

    public enum AttemptToRejoinBattleResult {
        NotLive,          // battle dead or target Nil: cannot rejoin
        JoinRequested,    // FRONTEND_REJOINING: a fresh rejoin is in flight
        AlreadyInTarget,  // Steam still lists self: IN_BATTLE restored (session + peers restored)
    }

    public AttemptToRejoinBattleResult AttemptToRejoinBattle() {
        CSteamID targetLobbyId = p2pSessionManager.GetCurrentLobbyId();
        bool battleStillLive = (UIntPtr.Zero != battle) && (0 <= csharpTimerRdfId);
        if (CSteamID.Nil == targetLobbyId || !battleStillLive) {
            // csharpTimerRdfId == -1 is the dead-battle signal: onBattleStopped sets it and it only advances once the
            // next battle runs Update. localTimerEnded is deliberately NOT used -- it is already true during the
            // end-of-match confirmation window (still IN_BATTLE, waiting <=10s for the last downsync confirmations),
            // and OnBattleStopped/resetCurrentMatch clear it. Treating localTimerEnded as dead here would strand that
            // still-live window in AWAITING_MANUAL_REJOIN instead of letting the rejoin settle it.
            Debug.LogWarning($"AttemptToRejoinBattle skipped: targetLobbyId={targetLobbyId}, battleStillLive={battleStillLive}, csharpTimerRdfId={csharpTimerRdfId}, localTimerEnded={localTimerEnded}, battleState={battleState}.");
            hideRejoinPrompt();
            if (!battleStillLive && IsInRejoinState) {
                battleState = PbPrimitivesOverride.ROOM_STATE_IDLE;
            }
            return AttemptToRejoinBattleResult.NotLive;
        }

        SteamP2PSessionManager.JoinTargetLobbyResult joinResult = p2pSessionManager.JoinTargetLobby(targetLobbyId, "AttemptToRejoinBattle");
        if (SteamP2PSessionManager.JoinTargetLobbyResult.JoinRequested == joinResult) {
            battleState = PbPrimitivesOverride.ROOM_STATE_FRONTEND_REJOINING;
            // Arm here (not only in OnLobbyEntered) so a LobbyEnter_t that never arrives still times out, and so each
            // new attempt gets a fresh 10s instead of inheriting a stale deadline from the previous attempt.
            rejoinDeadlineAtRealtime = Time.realtimeSinceStartup + 10.0f;
            // Same reasoning as "OnLobbyMemberRejoined": a rejoining client must be allowed to brake again, otherwise a
            // clock gap that made the previous attempt give up is never waited out after the rejoin completes.
            resyncGaveUpWaitingForOwner = false;
            resyncBrakeRdfCnt = 0;
            return AttemptToRejoinBattleResult.JoinRequested;
        }

        hideRejoinPrompt();
        if (SteamP2PSessionManager.JoinTargetLobbyResult.AlreadyInTarget == joinResult) {
            // AlreadyInTarget means Steam still lists self here: a spurious self-left, or a late LobbyEnter_t success
            // after the deadline retired the join. Resume the battle and restore the P2P session + peer availability,
            // since the rejoin branch (which does this) was bypassed. Deliberately do NOT reset the resync brake
            // (resyncGaveUpWaitingForOwner/resyncBrakeRdfCnt): the client never actually left the lobby, so its "gave
            // up waiting for the owner" state is still the truth -- unlike JoinRequested, which re-arms it.
            battleState = PbPrimitivesOverride.ROOM_STATE_IN_BATTLE;
            DisposeRejoinTimer($"{GetType()}.AttemptToRejoinBattle/AlreadyInTarget"); // defensive: no deadline should be live here, but clear any stray one
            startP2PSessionTaskIfNotYet();
            p2pSessionManager.ClearPeerAvailabilityAfterRejoin($"{GetType()}.AttemptToRejoinBattle/AlreadyInTarget");
            p2pSessionManager.PunchPeers();
            return AttemptToRejoinBattleResult.AlreadyInTarget;
        }
        Debug.LogWarning($"AttemptToRejoinBattle could not join targetLobbyId={targetLobbyId}, result={joinResult}, battleState={battleState}.");
        return AttemptToRejoinBattleResult.NotLive;
    }

    public void OnRejoinFailed() {
        // The rejoin attempt is over either way (deadline expiry or a failed LobbyEnter_t): clear the deadline so a
        // later attempt starts fresh instead of being aborted by a stale value.
        DisposeRejoinTimer("OnRejoinFailed");
        long origBattleBattle = Interlocked.CompareExchange(ref battleState, PbPrimitivesOverride.ROOM_STATE_FRONTEND_AWAITING_MANUAL_REJOIN, PbPrimitivesOverride.ROOM_STATE_FRONTEND_REJOINING);
        if (PbPrimitivesOverride.ROOM_STATE_FRONTEND_REJOINING == origBattleBattle) {
            Debug.Log($"rejoin failed at battleState={origBattleBattle}, about to re-enable SteamRejoinPrompt UI");
        } else {
            Debug.LogWarning($"OnRejoinFailed: state already advanced past FRONTEND_REJOINING (battleState={origBattleBattle}); ignoring the late failure.");
        }
    }

    // A join that failed while this client is already in a room or a battle: the session manager reports it here
    // instead of fabricating a fallback lobby. The arena has nothing to fall back to, so it tells the player.
    public virtual void OnLobbyEnterUnavailable(in CSteamID targetLobbyId, in long battleState, in EChatRoomEnterResponse resp) {
        Debug.LogError($"###Failed to enter targetLobbyId={targetLobbyId} at battleState={battleState} due to {resp}###");
        if (null == acknowledgePrompt) {
            Debug.LogError($"{GetType()}.OnLobbyEnterUnavailable has no acknowledgePrompt assigned in the scene.");
            return;
        }
        acknowledgePrompt.SetCallbacks(() => {
            acknowledgePrompt.gameObject.SetActive(false);
            DisposeRejoinTimer("OnLobbyEnterUnavailable/Acknowledge");
            OnBattleStopped("Exit from LobbyEnterUnavailable");
            showCharacterSelection();
        });
        acknowledgePrompt.gameObject.SetActive(true);
        acknowledgePrompt.toggleUIInteractability(true);
    }

    public unsafe void OnBattleStopped(in string motivation) {
        Debug.LogWarning($"Beginning Steam{GetType()}.OnBattleStopped: {motivation}, thread ud={Thread.CurrentThread.ManagedThreadId}.");
        // Reference https://docs.unity3d.com/ScriptReference/Application-persistentDataPath.html
        dumpFrameLogIfNeeded();

        autoRejoinQuota = DEFAULT_AUTO_REJOIN_QUOTA;
        cleanupNetworkSessionsReentrantSafe(); // Make sure that all resources are properly deallocated
        base.onBattleStopped();
        // Only the next match preparation resets this normally; clearing it here stops a stray IN_BATTLE from ending instantly.
        localTimerEnded = false;
        p2pSessionManager?.ResetPeerInactiveSnapshot();
        if (null != readyGoPanel) {
            readyGoPanel.resetCountdown();
        }
        if (null != bgmSource) {
            bgmSource.Stop();
        }

        DisposeRejoinTimer($"{GetType()}.OnBattleStopped");
        hideRejoinPrompt();

        Debug.LogWarning($"Ending {GetType()}.OnBattleStopped: thread ud={Thread.CurrentThread.ManagedThreadId}.");
    }

    protected unsafe void dumpFrameLogIfNeeded() {
        if (!frameLogEnabled || UIntPtr.Zero == battle || frameLogDumped) {
            return;
        }
        try {
            int stRdfId = 0, edRdfId = 0;
            Bindings.APP_GetRdfBufferBounds(battle, &stRdfId, &edRdfId);
            if (0 < edRdfId) {
                FrameLogPrinter.wrapUpFrameLogs(battle, stRdfId, edRdfId, false, Application.persistentDataPath, $"p{selfJoinIndex}-jolt-{DateTime.Now.ToString("yyyy_MM_ddTHH_mm_ss")}.log");
                frameLogDumped = true;
                Debug.Log($"Frame log written with stRdfId={stRdfId}, edRdfId={edRdfId}");
            }
        } catch (Exception e) {
            Debug.LogError($"Error occurred when wrapUpFrameLogs with battle={battle:X}: {e.StackTrace}");
        }
    }

    /*
    Produces a "DaRegular" from the Lobby owner's own frontend ring ("FRONTEND_ProduceDownsyncSnapshot") and broadcasts it --
    no step and no force-confirm happens here. The batch is [lcacIfdId + 1, ConvertToDelayedInputFrameId(timerRdfId))
    with "ref_rdf"/"ref_step_result" at the first rdf of the consumed-ifd range; for any ifd whose remote inputs have
    not arrived via upsync yet, the frontend's prefabbed (hold-last) inputs are what goes out.

    [WARNING] This is the intended authority model: the Lobby owner's frontend view is canonical. Every receiver adopts the
    batch as fully confirmed ("CopyIfd" + "confirmed_list = allConfirmedMask" in "FrontendBattle::OnDownsyncSnapshotReceived")
    and the Lobby owner adopts its own snapshot too through the "ownerSignalSend" self-loopback
    ("localDownsyncSnapshotBytesBuffer"). A late actual upsync for an already-broadcast ifd is dropped
    ("alreadyTcpConfirmed" in "BaseBattle::getOrPrefabInputFrameDownsync"), so the Lobby owner's prediction (its own and the
    prefabbed remote inputs) becomes the ground truth for every peer, the Lobby owner included.

    Callers: the periodic ref broadcast every "REF_RDF_ID_INTERVAL_RDF_CNT" rdf, the Lobby owner's freeze-avalanche breaker,
    and the rejoin ref broadcast. Because the batch reaches the Lobby owner's consumed front rather than an all-confirmed
    front, that predicted tail is deliberately broadcast as authoritative -- do not "cap" it to all-confirmed without
    changing this model.
    */
    protected unsafe bool produceAndBroadcastAuthoritativeDaRegularAsOwner(in string motivation) {
        // Count every attempt for scheduling, including producer failures. Otherwise an initial-ref failure would
        // rerun this every FixedUpdate.
        lastRefBroadcastAttemptAtTimerRdfIdAsOwner = csharpTimerRdfId;
        byte[] snapshotBytes = p2pSessionManager.RentDownsyncSnapshotBuffer(OUTGOING_DOWNSYNC_SNAPSHOT_BUFFER_BYTES);
        long snapshotBytesCnt = OUTGOING_DOWNSYNC_SNAPSHOT_BUFFER_BYTES;
        long* snapshotBytesCntPtr = &snapshotBytesCnt;
        int refRdfId = -1;
        bool broadcastAttempted = false;
        try {
            fixed (byte* snapshotBytesPtr = snapshotBytes) {
                bool produced = Bindings.FRONTEND_ProduceDownsyncSnapshot(battle, (char*)snapshotBytesPtr, snapshotBytesCntPtr, &refRdfId);
                if (produced && 0 < snapshotBytesCnt) {
                    broadcastAttempted = true;
                    return broadcastDaRegularAsOwner(snapshotBytes, (int)snapshotBytesCnt, refRdfId, motivation);
                }
                Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId}, failed to produce DaRegular (refRdfId={refRdfId}, limit={OUTGOING_DOWNSYNC_SNAPSHOT_BUFFER_BYTES}, bytes={snapshotBytesCnt}): {motivation}; next reference attempt is scheduled after {REF_RDF_ID_INTERVAL_RDF_CNT} rdf");
                return false;
            }
        } finally {
            // "broadcastDaRegularAsOwner" owns the return/transfer decision once it is called; producer failures
            // and native throws still have to give the slot back here.
            if (!broadcastAttempted) {
                p2pSessionManager.ReturnDownsyncSnapshotBuffer(snapshotBytes);
            }
        }
    }

    protected bool broadcastDaRegularAsOwner(in byte[] toSendBytes, in int bytesCnt, in int refRdfId, in string motivation) {
        if (refRdfId < lastSentRefRdfIdAsOwner) {
            p2pSessionManager.ReturnDownsyncSnapshotBuffer(toSendBytes);
            return false;
        }
        try {
            p2pSessionManager.EnqueOwnerSignalSenderBuffer(toSendBytes, bytesCnt);
        } catch {
            p2pSessionManager.ReturnDownsyncSnapshotBuffer(toSendBytes);
            throw;
        }

        if (refRdfId > lastSentRefRdfIdAsOwner) {
            lastSentRefRdfIdAsOwner = refRdfId;
        }

        if (!String.IsNullOrEmpty(motivation)) {
            Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId}, broadcasted DaRegular (refRdfId={refRdfId}, lastSentRefRdfIdAsOwner={lastSentRefRdfIdAsOwner}) from owner [lastSentIfdId={lastSentIfdId}, newLcacIfdId={newLcacIfdId}, newUdpLcacIfdId={newUdpLcacIfdId}]: {motivation}");
        }

        return true;
    }

    protected virtual unsafe void Update() {
        /*
        if (0 < csharpTimerRdfId) {
            Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId}, Update() calling with rdfHolder.Id={rdfHolder.Id}, battleState={battleState}, (frozenRdfCount/frozenRdfCountLimit)=({frozenRdfCount}/{frozenRdfCountLimit}), (frozenGracingRdfCnt/frozenGracePeriodRdfCount)=({frozenGracingRdfCnt}/{frozenGracePeriodRdfCount}), acLagShouldLockStep={acLagShouldLockStep}, ifdFrontShouldFreeze={ifdFrontShouldFreeze}");
        }
        */

        if (PbPrimitivesOverride.ROOM_STATE_IMPOSSIBLE == battleState) {
            //Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId}, Update() NOT callling applyRdf with rdfHolder.Id={rdfHolder.Id}, battleState=ROOM_STATE_IMPOSSIBLE, (frozenRdfCount/frozenRdfCountLimit)=({frozenRdfCount}/{frozenRdfCountLimit}), (frozenGracingRdfCnt/frozenGracePeriodRdfCount)=({frozenGracingRdfCnt}/{frozenGracePeriodRdfCount}), acLagShouldLockStep={acLagShouldLockStep}, ifdFrontShouldFreeze={ifdFrontShouldFreeze}");
            return;
        }

        if (PbPrimitivesOverride.ROOM_STATE_STOPPED == battleState) {
            // For proactive exit
            return;
        }

        if (PbPrimitivesOverride.ROOM_STATE_IN_SETTLEMENT == battleState) {
            // For settlement 
            return;
        }

        if (PbPrimitivesOverride.ROOM_STATE_FRONTEND_AWAITING_MANUAL_REJOIN == battleState) {
            if (null != rejoinPrompt) {
                rejoinPrompt.gameObject.SetActive(true);
                rejoinPrompt.ToggleUIInteractability(true);
                rejoinPrompt.TogglePlayerInput(true);
            }
            return;
        }

        if (PbPrimitivesOverride.ROOM_STATE_FRONTEND_REJOINING == battleState
            && 0.0f <= rejoinDeadlineAtRealtime
            && Time.realtimeSinceStartup >= rejoinDeadlineAtRealtime) {
            OnRejoinFailed();
            return;
        }

        int timerRdfId = -1, chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, oldUdpLcacIfdId = -1, toGenIfdId = -1, localRequiredIfdId = -1;
        bool inFrozenGracePeriod = (frozenRdfCount >= frozenRdfCountLimit);
        ifdFrontShouldFreeze = false;
        fixed (int* newChaserRdfIdPtr = &newChaserRdfId) {
            bool ok1 = Bindings.FRONTEND_GetRdfAndIfdIds(battle, &timerRdfId, newChaserRdfIdPtr, &chaserRdfIdLowerBound, &oldLcacIfdId, &oldUdpLcacIfdId, &toGenIfdId, &localRequiredIfdId);
            if (!ok1) {
                return;
            }

            SteamAPI.RunCallbacks();

            pollAndHandleFromOwnerRecvBuffer(&timerRdfId, newChaserRdfIdPtr, &chaserRdfIdLowerBound, &toGenIfdId, &localRequiredIfdId);

            pollAndHandleUdpRecvBuffer(oldUdpLcacIfdId);

            // Drain inbound recovery evidence before deciding whether a suspicion timed out this frame.
            sweepSuspectedDisconnectingPeers();

            p2pSessionManager.MaybeEnqueRecoveryProbes();

            // "Freezing" is mainly for "self input & rdfId progress", thus handled in "FixedUpdate()" instead.
        }

        if (0 > csharpTimerRdfId) {
            //Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId}, Update() NOT callling applyRdf with rdfHolder.Id={rdfHolder.Id}, battleState={battleState}, (frozenRdfCount/frozenRdfCountLimit)=({frozenRdfCount}/{frozenRdfCountLimit}), (frozenGracingRdfCnt/frozenGracePeriodRdfCount)=({frozenGracingRdfCnt}/{frozenGracePeriodRdfCount}), acLagShouldLockStep={acLagShouldLockStep}, ifdFrontShouldFreeze={ifdFrontShouldFreeze}");

            return;
        }

        applyRdf(rdfHolder, stepResultHolder, Time.deltaTime);
        /*
        Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId}, Update() called with rdfHolder.Id={rdfHolder.Id}, battleState={battleState}, (frozenRdfCount/frozenRdfCountLimit)=({frozenRdfCount}/{frozenRdfCountLimit}), (frozenGracingRdfCnt/frozenGracePeriodRdfCount)=({frozenGracingRdfCnt}/{frozenGracePeriodRdfCount}), acLagShouldLockStep={acLagShouldLockStep}, ifdFrontShouldFreeze={ifdFrontShouldFreeze}");
        */
    }

    protected virtual void LateUpdate() {
        if (PbPrimitivesOverride.ROOM_STATE_PREPARE == battleState) {
            cameraTrack(rdfHolder, null);
            return;
        }

        if (PbPrimitivesOverride.ROOM_STATE_IMPOSSIBLE == battleState) {
            return;
        }

        if (PbPrimitivesOverride.ROOM_STATE_STOPPED == battleState) {
            // For proactive exit
            return;
        }

        if (PbPrimitivesOverride.ROOM_STATE_IN_SETTLEMENT == battleState) {
            // For settlement 
            return;
        }

        if (0 > csharpTimerRdfId) {
            return;
        }

        cameraTrack(rdfHolder, null);
    }

    protected virtual unsafe void FixedUpdate() {
        try {
            if (PbPrimitivesOverride.ROOM_STATE_IMPOSSIBLE == battleState) {
                return;
            }

            if (PbPrimitivesOverride.ROOM_STATE_STOPPED == battleState) {
                // For proactive exit
                return;
            }

            if (PbPrimitivesOverride.ROOM_STATE_IN_SETTLEMENT == battleState) {
                // For settlement 
                return;
            }

            if (PbPrimitivesOverride.ROOM_STATE_IN_BATTLE != battleState) {
                return;
            }

            int timerRdfId = -1, chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, oldUdpLcacIfdId = -1, toGenIfdId = -1, localRequiredIfdId = -1;
            bool inFrozenGracePeriod = (frozenRdfCount >= frozenRdfCountLimit);
            fixed (int* newChaserRdfIdPtr = &newChaserRdfId) {
                bool ok1 = Bindings.FRONTEND_GetRdfAndIfdIds(battle, &timerRdfId, newChaserRdfIdPtr, &chaserRdfIdLowerBound, &oldLcacIfdId, &oldUdpLcacIfdId, &toGenIfdId, &localRequiredIfdId);

                if (!ok1) {
                    return;
                }

                SteamNetworkDoctor.Instance.LogLocalRequiredIfdId(localRequiredIfdId);
                if (resyncLastObservedUdpLcacIfdId != newUdpLcacIfdId) {
                    resyncLastObservedUdpLcacIfdId = newUdpLcacIfdId;
                    resyncLastUdpLcacAdvanceAtRealtime = Time.realtimeSinceStartup;
                }
                int chaserRdfIdValueNow = newChaserRdfId;
                if (!acLagShouldLockStep) {
                    var (tooFastOrNot, ifdLag, sendingFps, peerUpsyncFps, rollbackFrames, ifdFrontLockedStepsCnt) = SteamNetworkDoctor.Instance.IsTooFast(roomCapacity, selfJoinIndexInt, maxPlayerInputFrontId, minPlayerInputFrontId: newUdpLcacIfdId, ifdLagTolerance: freezeIfdLagThreshold, p2pSessionManager.GetUnavailablePeerJoinIndicesCount());
                    int acIfdLag = (localRequiredIfdId - newLcacIfdId);
                    if (0 > acIfdLag) {
                        acIfdLag = 0;
                    }
                    if (acIfdLag < ifdLag) {
                        Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId}, acIfdLag={acIfdLag} < ifdLag={ifdLag}, how is this possible#1? localRequiredIfdId={localRequiredIfdId}, lcacIfdId={newLcacIfdId}, newUdpLcacIfdId={newUdpLcacIfdId}");
                    }
                    ifdFrontShouldFreeze = (!inFrozenGracePeriod && tooFastOrNot);

                    // [RESYNC] See the comment block above "RESYNC_ENGAGE_RDF". "ifdLag" is measured in ifd ids
                    // (2 rdf == 33.3ms at the runtime input scale), so it is the host's battle-clock distance in disguise; an engage
                    // threshold of 2s keeps ordinary prediction latency from being mistaken for a clock skew.
                    // A peer that left or was settled after an in-battle timeout must stop the brake and let this survivor run free.
                    bool resyncPeerConnected = (p2pSessionManager.GetUnavailablePeerJoinIndicesCount() + 1 < roomCapacity);
                    bool resyncSelfIsOwner = p2pSessionManager.GetIsCurrentLobbyOwner();
                    byte selfIsOwnerAsByte = (byte)(resyncSelfIsOwner ? 1 : 0);
                    if (resyncLastObservedSelfIsOwner != selfIsOwnerAsByte) {
                        if (255 != resyncLastObservedSelfIsOwner) {
                            if (resyncGaveUpWaitingForOwner) {
                                Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId} [RESYNC] lobby ownership changed (selfIsOwner={resyncSelfIsOwner}): re-arming the clock-gap brake after it had given up at resyncBrakeRdfCnt={resyncBrakeRdfCnt} rdf, {formatResyncDiagnostics(localRequiredIfdId, toGenIfdId, chaserRdfIdLowerBound)}");
                                resyncGaveUpWaitingForOwner = false;
                                resyncBrakeRdfCnt = 0;
                            } else if (resyncLogEnabled) {
                                Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId} [RESYNC] lobby ownership changed (selfIsOwner={resyncSelfIsOwner}): keeping the clock-gap brake state (braking={resyncTimerGapBrake}, resyncBrakeRdfCnt={resyncBrakeRdfCnt} rdf)");
                            }
                        }
                        resyncLastObservedSelfIsOwner = selfIsOwnerAsByte;
                    }
                    int ifdLagInRdf = (ifdLag << InputScaleFramesRuntime);
                    if (resyncSelfIsOwner || !resyncPeerConnected) {
                        if (resyncTimerGapBrake) {
                            if (resyncLogEnabled) {
                                Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId} [RESYNC-WAIT] stopped waiting without the host catching up, because (selfIsOwner={resyncSelfIsOwner}, peerConnected={resyncPeerConnected}); ifdLag={ifdLag}, {formatResyncDiagnostics(localRequiredIfdId, toGenIfdId, chaserRdfIdLowerBound)}");
                            }
                            resyncTimerGapBrake = false;
                        } else if (resyncLogEnabled && resyncPeerConnected && ifdLagInRdf >= RESYNC_ENGAGE_RDF) {
                            // [RESYNC] We can't be the one waiting here (we're the Lobby owner, or the peer is gone), but a large
                            // "ifdLag" still means OUR front is stuck for lack of the other side's confirmations. Logged
                            // only while the peer is still recorded as present -- once it is detached its ifdLag can never
                            // close again.
                            if (0 >= resyncWaitLogRdfCnt) {
                                resyncWaitLogRdfCnt = RESYNC_WAIT_LOG_INTERVAL_RDF;
                                Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId} [RESYNC-WAIT-OWNER] cannot wait (selfIsOwner={resyncSelfIsOwner}, peerConnected={resyncPeerConnected}) but own front is stuck: ifdLag={ifdLag}ifd == {ifdLagInRdf}rdf >= RESYNC_ENGAGE_RDF={RESYNC_ENGAGE_RDF}rdf, {formatResyncDiagnostics(localRequiredIfdId, toGenIfdId, chaserRdfIdLowerBound)}");
                            } else {
                                --resyncWaitLogRdfCnt;
                            }
                        }
                    } else if (!resyncTimerGapBrake && !resyncGaveUpWaitingForOwner && ifdLagInRdf >= RESYNC_ENGAGE_RDF) {
                        resyncTimerGapBrake = true;
                        resyncBrakeRdfCnt = 0;
                        resyncWaitLogRdfCnt = 0;
                        resyncLastRetransmitAtRealtime = -1.0f;
                        resyncLastUdpLcacAdvanceAtRealtime = Time.realtimeSinceStartup;
                        resyncRetransmitSentCnt = 0;
                        resyncRetransmitEmptyCnt = 0;
                        resyncRetransmitLastBytes = 0;
                        resyncRetransmitLastStIfdId = -1;
                        resyncRetransmitLastEdIfdId = -1;
                        if (resyncLogEnabled) {
                            Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId} [RESYNC-WAIT] DETECTED that this non-owner peer is AHEAD OF THE HOST and must wait: ifdLag={ifdLag}ifd == {ifdLagInRdf}rdf >= RESYNC_ENGAGE_RDF={RESYNC_ENGAGE_RDF}rdf, {formatResyncDiagnostics(localRequiredIfdId, toGenIfdId, chaserRdfIdLowerBound)}");
                        }
                    } else if (resyncTimerGapBrake && ifdLagInRdf <= freezeRdfLagThreshold) {
                        if (resyncLogEnabled) {
                            Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId} [RESYNC-WAIT] RESUMED, host caught up after waitedRdf={resyncBrakeRdfCnt}: ifdLag={ifdLag}ifd == {ifdLagInRdf}rdf <= freezeRdfLagThreshold={freezeRdfLagThreshold}rdf, {formatResyncDiagnostics(localRequiredIfdId, toGenIfdId, chaserRdfIdLowerBound)}, retransmit(sent={resyncRetransmitSentCnt}, empty={resyncRetransmitEmptyCnt}, lastBytes={resyncRetransmitLastBytes}, lastIfd=[{resyncRetransmitLastStIfdId}, {resyncRetransmitLastEdIfdId}])");
                        }
                        resyncTimerGapBrake = false;
                        resyncGaveUpWaitingForOwner = false;
                    }
                    ifdFrontShouldFreeze = (ifdFrontShouldFreeze || resyncTimerGapBrake);
                    if (resyncTimerGapBrake && RESYNC_BRAKE_MAX_RDF <= resyncBrakeRdfCnt) {
                        Debug.LogError($"@csharpTimerRdfId={csharpTimerRdfId} [RESYNC-WAIT] GIVING UP after resyncBrakeRdfCnt={resyncBrakeRdfCnt} >= RESYNC_BRAKE_MAX_RDF={RESYNC_BRAKE_MAX_RDF}: proceeding with a divergent clock rather than freezing forever, {formatResyncDiagnostics(localRequiredIfdId, toGenIfdId, chaserRdfIdLowerBound)}, retransmit(sent={resyncRetransmitSentCnt}, empty={resyncRetransmitEmptyCnt}, lastBytes={resyncRetransmitLastBytes}, lastIfd=[{resyncRetransmitLastStIfdId}, {resyncRetransmitLastEdIfdId}])");
                        resyncTimerGapBrake = false;
                        resyncGaveUpWaitingForOwner = true;
                        ifdFrontShouldFreeze = false;
                    }

                    if (null != networkInfoPanel) {
                        networkInfoPanel.SetValues(sendingFps, peerUpsyncFps, ifdLag, ifdFrontLockedStepsCnt, rollbackFrames);
                    }
                }

                // [WARNING] Chasing should be executed regardless of whether or not "shouldLockStep" -- in fact it's even better to chase during "shouldLockStep"!
                if (1 < timerRdfId) {
                    Bindings.FRONTEND_ChaseRolledBackRdfs(battle, newChaserRdfIdPtr, false);
                }
                if (chaserRdfIdValueNow + 1 >= csharpTimerRdfId) {
                    SteamNetworkDoctor.Instance.LogChasedToPlayerRdfId();
                }

                SteamNetworkDoctor.Instance.LogRollbackFrames(timerRdfId > newChaserRdfId ? (timerRdfId - newChaserRdfId) : 0);
            }

            //Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId}, FixedUpdate() callling with rdfHolder.Id={rdfHolder.Id}, battleState=ROOM_STATE_IN_BATTLE, (frozenRdfCount/frozenRdfCountLimit)=({frozenRdfCount}/{frozenRdfCountLimit}), (frozenGracingRdfCnt/frozenGracePeriodRdfCount)=({frozenGracingRdfCnt}/{frozenGracePeriodRdfCount}), acLagShouldLockStep={acLagShouldLockStep}, ifdFrontShouldFreeze={ifdFrontShouldFreeze}");

            if (localTimerEnded) {
                Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId} localTimerEnded with newLcacIfdId={newLcacIfdId}, localRequiredIfdId={localRequiredIfdId}, timeoutMillisAwaitingLastAllConfirmedInputFrameDownsync={timeoutMillisAwaitingLastAllConfirmedInputFrameDownsync}");
                bool rdfAllConfirmed = (newLcacIfdId >= localRequiredIfdId) || (newUdpLcacIfdId >= localRequiredIfdId) || (minPlayerInputFrontId >= localRequiredIfdId);
                if (rdfAllConfirmed) {
                    timerEndedRdfDerivedFromAllConfirmedInputFrameDownsync = true;
                }
                if (!timerEndedRdfDerivedFromAllConfirmedInputFrameDownsync && 0 < timeoutMillisAwaitingLastAllConfirmedInputFrameDownsync) {
                    // TODO: Popup some GUI hint to tell the player that we're awaiting downsync only, as the local "timerRdfId" is monotonically increasing, there's no way to rewind and change any input from here!
                    timeoutMillisAwaitingLastAllConfirmedInputFrameDownsync -= (int)(Time.fixedDeltaTime * 1000);
                } else {
                    // settlementRdfId = timerRdfId;
                    OnBattleStopped($"@csharpTimerRdfId={csharpTimerRdfId} localTimerEnded");
                    StartCoroutine(delayToShowSettlementPanel());
                }
                return;
            }

            // No acknowledgement means the host stopped consuming our replays, which on a Wi-Fi switch is temporary: keep
            // the brake and re-punch, and let "sweepSuspectedDisconnectingPeers" decide when the peer is really gone.
            if (resyncTimerGapBrake && 0 < resyncRetransmitSentCnt && RESYNC_NO_ACK_TIMEOUT_MILLIS <= (Time.realtimeSinceStartup - resyncLastUdpLcacAdvanceAtRealtime) * 1000.0f) {
                uint hostJoinIndex = p2pSessionManager.GetJoinIndexInLobby(p2pSessionManager.GetCurrentLobbyOwnerId().m_SteamID);
                bool newlySuspected = (PbPrimitivesOverride.Instance.getUnderlying().MagicJoinIndexInvalid != hostJoinIndex) && p2pSessionManager.MarkPeerSuspectedDisconnecting(hostJoinIndex, SteamP2PSessionManager.PeerDisconnectCause.ResyncNoAck, "resyncNoAckDeadManSwitch");
                if (newlySuspected) {
                    p2pSessionManager.PunchPeers();
                }
                Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId} [RESYNC-WAIT] no acknowledgement for {((Time.realtimeSinceStartup - resyncLastUdpLcacAdvanceAtRealtime) * 1000.0f):F0}ms, hostJoinIndex={hostJoinIndex} is suspectedDisconnecting (newlySuspected={newlySuspected}): re-punching and holding the brake up to {SUSPECTED_DISCONNECTING_TIMEOUT_MILLIS:F0}ms until it answers or times out, {formatResyncDiagnostics(localRequiredIfdId, toGenIfdId, chaserRdfIdLowerBound)}");
                resyncLastUdpLcacAdvanceAtRealtime = Time.realtimeSinceStartup;
                return;
            }

            if (acLagShouldLockStep || ifdFrontShouldFreeze || ifdFrontShouldLockStep) {
                if (resyncTimerGapBrake) {
                    // [RESYNC] Hard brake: zero "frozenRdfCount"/"frozenGracingRdfCnt" so "inFrozenGracePeriod" stays
                    // false and no grace period can release this brake, and broadcast no periodic DaRegular from here
                    // (a non-owner can't do that anyway). Instead keep replaying our own already-produced input frames
                    // to the host, which is the only thing that can unblock the host's "udpLcacIfdId" while we stand still.
                    ++resyncBrakeRdfCnt;
                    frozenRdfCount = 0;
                    frozenGracingRdfCnt = 0;
                    SteamNetworkDoctor.Instance.LogIfdFrontLockedStepCnt();
                    trySendResyncRetransmit(toGenIfdId);
                    if (resyncLogEnabled) {
                        ++resyncWaitLogRdfCnt;
                        if (resyncWaitLogRdfCnt >= RESYNC_WAIT_LOG_INTERVAL_RDF) {
                            resyncWaitLogRdfCnt = 0;
                            Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId} [RESYNC-WAIT] STILL WAITING for the host to catch up: {formatResyncDiagnostics(localRequiredIfdId, toGenIfdId, chaserRdfIdLowerBound)}, retransmit(sent={resyncRetransmitSentCnt}, empty={resyncRetransmitEmptyCnt}, lastBytes={resyncRetransmitLastBytes}, lastIfd=[{resyncRetransmitLastStIfdId}, {resyncRetransmitLastEdIfdId}])");
                        }
                    }
                    ifdFrontShouldLockStep = false;
                    ifdFrontShouldFreeze = false;
                    acLagShouldLockStep = false;
                    return;
                }
                if (acLagShouldLockStep) {
                    Debug.LogWarning($"Frozen by acLagShouldLockStep @csharpTimerRdfId={csharpTimerRdfId}");
                    frozenRdfCount = 0;
                    frozenGracingRdfCnt = 0;
                } else if (ifdFrontShouldFreeze) {
                    SteamNetworkDoctor.Instance.LogIfdFrontLockedStepCnt();
                    // [RESYNC] Even in the legacy (300ms-threshold) freeze path, keep replaying our own commands once
                    // the freeze has lasted long enough to look like a real hole rather than a transient hiccup --
                    // this is what lets the other peer confirm our frames and release whichever of us is stuck.
                    if (frozenRdfCount >= RESYNC_RETRANSMIT_MIN_FROZEN_RDF) {
                        trySendResyncRetransmit(toGenIfdId);
                    }
                    if (!inFrozenGracePeriod && frozenRdfCount + 1 >= frozenRdfCountLimit) {
                        //startFrozenGracePeriod($"ifdLag={networkInfoPanel.ifdLagValue.text}, ifdFrontShouldFreeze={ifdFrontShouldFreeze}, frozenRdfCount={frozenRdfCount}");
                        startFrozenGracePeriod("");
                    }
                    ++frozenRdfCount;
                    if (p2pSessionManager.GetIsCurrentLobbyOwner() && frozenRdfCountDaRegularBroadcastingThreshold == frozenRdfCount) {
                        if (-1 != lastRefBroadcastAttemptAtTimerRdfIdAsOwner) {
                            produceAndBroadcastAuthoritativeDaRegularAsOwner(""); // For breaking "lag-induced-freezing avalanche across all players"
                        }
                    }
                } else {
                    SteamNetworkDoctor.Instance.LogIfdFrontLockedStepCnt();
                }
                ifdFrontShouldLockStep = false;
                ifdFrontShouldFreeze = false;
                acLagShouldLockStep = false;

                return;
            }

            enableBattleInput(true);
            if (!inFrozenGracePeriod) frozenRdfCount = 0;

            if (inFrozenGracePeriod) {
                if (frozenGracingRdfCnt >= frozenGracePeriodRdfCount) {
                    frozenRdfCount = 0;
                    frozenGracingRdfCnt = 0;
                    //Debug.LogWarning($"Ended frozen grace period at csharpTimerRdfId={csharpTimerRdfId}, battleState={battleState}");
                } else {
                    ++frozenGracingRdfCnt;
                }
            }

            // Forward cursor only: rollback/chase replays natively from "ifdBuffer" and never re-enters this encode.
            var currSelfInput = null == iptmgr ? 0 : iptmgr.GetEncodedInput(timerRdfId);
            int rdfBufferStRdfId = 0, rdfBufferEdRdfId = 0;

            bool toGenIfdSelfConfirmed = false;
            fixed (byte* ifdFetchBufferPtr = ifdFetchBuffer, rdfFetchBufferPtr = rdfFetchBuffer, stepResultFetchBufferPtr = stepResultFetchBuffer)
            fixed (int* newChaserRdfIdPtr = &newChaserRdfId) {
                long outBytesCnt = 0;
                long* outBytesCntPtr = &outBytesCnt;
                *outBytesCntPtr = pbBufferSizeLimit;

                bool cmdInjected = FRONTEND_UpsertSelfCmd_With_Ifd_Output(battle, currSelfInput, newChaserRdfIdPtr, (char*)ifdFetchBufferPtr, outBytesCntPtr);
                if (!cmdInjected) {
                    Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId}, failed to inject currSelfInput={currSelfInput}, localRequiredIfdId={localRequiredIfdId}, lcacIfdId={newLcacIfdId}, newUdpLcacIfdId={newUdpLcacIfdId}");
                } else {
                    PreemptInputFrameDownsyncBeforeMerge(ifdHolder, PbPrimitivesOverride.Instance.getUnderlying());
                    ifdHolder.MergeFrom(ifdFetchBuffer, 0, (int)(*outBytesCntPtr));

                    ulong effSelfInput = ifdHolder.InputList[selfJoinIndexArrIdx];
                    toGenIfdSelfConfirmed = (0 < (ifdHolder.ConfirmedList & selfJoinIndexMask) || 0 < (ifdHolder.UdpConfirmedList & selfJoinIndexMask));

                    if (effSelfInput != currSelfInput && toGenIfdSelfConfirmed) {
                        if (toGenIfdId <= newLcacIfdId) {
                            Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId}, (toGenIfdId:{toGenIfdId} <= newLcacIfdId:{newLcacIfdId}), effSelfInput={effSelfInput} conflicting currSelfInput={currSelfInput} with selfJoinIndex={selfJoinIndex}, confirmedList={ifdHolder.ConfirmedList}, udpConfirmedList={ifdHolder.UdpConfirmedList}, lastSentIfdId={lastSentIfdId}, newUdpLcacIfdId={newUdpLcacIfdId}, chaserRdfIdLowerBound={chaserRdfIdLowerBound}");
                        }
                    }
                }
                FRONTEND_Step(battle);

                if (p2pSessionManager.GetIsCurrentLobbyOwner()) {
                    bool initialRefDue = (-1 == lastRefBroadcastAttemptAtTimerRdfIdAsOwner) && (csharpTimerRdfId > (REF_RDF_ID_INTERVAL_RDF_CNT << 1));
                    bool periodicRefDue = (-1 != lastRefBroadcastAttemptAtTimerRdfIdAsOwner) && (csharpTimerRdfId > (lastRefBroadcastAttemptAtTimerRdfIdAsOwner + REF_RDF_ID_INTERVAL_RDF_CNT));
                    if (initialRefDue || periodicRefDue) {
                        produceAndBroadcastAuthoritativeDaRegularAsOwner("");
                    }
                }

                csharpTimerRdfId = timerRdfId + 1;
                bool snatched = (csharpTimerRdfId == chaserRdfIdLowerBound);
                if (!snatched) {
                    if (toGenIfdId <= newLcacIfdId && FRONTEND_DirectSnatch(battle)) {
                        /*
                        [REMINDER]

                        In this case

                        ``` 
                        localRequiredIfdId = APP_ConvertToDelayedInputFrameId(csharpTimerRdfId) < APP_ConvertToDelayedInputFrameId(chaserRdfIdLowerBound) <= newLcacIfdId <= newUdpLcacIfdId 
                        ```

                        , hence no slowing down would occur.
                        */
                        snatched = true;
                        var prevCsharpTimerRdfId = csharpTimerRdfId;
                        csharpTimerRdfId = chaserRdfIdLowerBound;
                        toGenIfdSelfConfirmed = true;
                        startFrozenGracePeriod($"[UPDATE SNATCH]@csharpTimerRdfId:{prevCsharpTimerRdfId}->{csharpTimerRdfId}, toGenIfdId:{toGenIfdId} <= lcacIfdId={newLcacIfdId}, localRequiredIfdId:{localRequiredIfdId}, lastSentIfdId:{lastSentIfdId}, udpLcacIfdId:{newUdpLcacIfdId}");
                    }
                }

                if (snatched) {
                    //skipInterpolation = true;
                    //forceCameraTeleport = true;
                    SteamNetworkDoctor.Instance.LogForceResyncFutureApplied();
                }

                *outBytesCntPtr = pbBufferSizeLimit;
                bool rdfFetched = APP_GetRdf(battle, csharpTimerRdfId, (char*)rdfFetchBufferPtr, outBytesCntPtr);
                Bindings.APP_GetRdfBufferBounds(battle, &rdfBufferStRdfId, &rdfBufferEdRdfId);
                if (false == rdfFetched) {
                    throw new ArgumentNullException($"@csharpTimerRdfId={csharpTimerRdfId}, failed to fetch rdf for rendering with rdfBufferStRdfId={rdfBufferStRdfId}, rdfBufferEdRdfId={rdfBufferEdRdfId}, selfJoinIndex={selfJoinIndex}");
                }
                PreemptRenderFrameBeforeMerge(rdfHolder, PbPrimitivesOverride.Instance.getUnderlying());
                rdfHolder.MergeFrom(rdfFetchBuffer, 0, (int)(*outBytesCntPtr));
                //Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId}, FixedUpdate() assigned rdfHolder.Id={rdfHolder.Id}, (frozenRdfCount/frozenRdfCountLimit)=({frozenRdfCount}/{frozenRdfCountLimit}), (frozenGracingRdfCnt/frozenGracePeriodRdfCount)=({frozenGracingRdfCnt}/{frozenGracePeriodRdfCount})");
                *outBytesCntPtr = pbBufferSizeLimit;
                PreemptStepResult(stepResultHolder, primitives);
                bool stepResultFetched = APP_GetStepResult(battle, csharpTimerRdfId, (char*)stepResultFetchBufferPtr, outBytesCntPtr);
                if (stepResultFetched) {
                    stepResultHolder.MergeFrom(stepResultFetchBuffer, 0, (int)(*outBytesCntPtr));
                    /*
                    if (0 < stepResultHolder.AimingRayCount) {
                        Debug.Log($"There's {stepResultHolder.AimingRayCount} aiming rays at csharpTimerRdfId={csharpTimerRdfId}#1");
                    }
                    */
                }
            }

            if (newLcacIfdId > lastSentIfdId) {
                lastSentIfdId = newLcacIfdId;
            }
            if (lastSentIfdId < toGenIfdId) {
                byte[] snapshotBytes = p2pSessionManager.RentUpsyncSnapshotBuffer(SteamP2PSessionManager.UPSYNC_SNAPSHOT_BUFFER_BYTES);
                long snapshotBytesCnt = SteamP2PSessionManager.UPSYNC_SNAPSHOT_BUFFER_BYTES;
                long* snapshotBytesCntPtr = &snapshotBytesCnt;
                bool enqueued = false;
                try {
                    fixed (byte* snapshotBytesPtr = snapshotBytes) {
                        int proposedBatchIfdIdSt = lastSentIfdId + 1;
                        int proposedBatchIfdIdEd = toGenIfdId + 1;
                        int actualLastIfdInBatch = -1;
                        FRONTEND_ProduceUpsyncSnapshotRequest(battle, upsyncSeqNo++, proposedBatchIfdIdSt, proposedBatchIfdIdEd, &actualLastIfdInBatch, (char*)snapshotBytesPtr, snapshotBytesCntPtr);
                        if (0 < snapshotBytesCnt) {
                            if (newLcacIfdId < actualLastIfdInBatch) {
                                int bytesCnt = (int)snapshotBytesCnt;
                                p2pSessionManager.EnqueSenderBuffer(snapshotBytes, bytesCnt);
                                enqueued = true;
                            } else {
                                // else no need to waste bandwidth in sending an already all-confirmed "UpsyncSnapshot".
                                Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId}, lastSentIfdId={lastSentIfdId}, toGenIfdId={toGenIfdId}, newLcacIfdId={newLcacIfdId}, actualLastIfdInBatch={actualLastIfdInBatch}, newUdpLcacIfdId={newUdpLcacIfdId}: skip sending (but still log sending rate for reference)");
                            }

                            lastSentIfdId = actualLastIfdInBatch;
                            SteamNetworkDoctor.Instance.LogSending(proposedBatchIfdIdSt, proposedBatchIfdIdEd);
                        } else if (toGenIfdSelfConfirmed) {
                            Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId}, produced 0 bytes while toGenIfdSelfConfirmed=true, couldn't send for lastSentIfdId={lastSentIfdId}, toGenIfdId={toGenIfdId}, newLcacIfdId={newLcacIfdId}, actualLastIfdInBatch={actualLastIfdInBatch}, newUdpLcacIfdId={newUdpLcacIfdId}");
                        }
                    }
                } finally {
                    if (!enqueued) {
                        p2pSessionManager.ReturnUpsyncSnapshotBuffer(snapshotBytes);
                    }
                }
            } else {
                SteamNetworkDoctor.Instance.LogSending(toGenIfdId, toGenIfdId + 1);
            }

            {
                var (tooFastOrNot, ifdLag, sendingFps, peerUpsyncFps, rollbackFrames, ifdFrontLockedStepsCnt) = SteamNetworkDoctor.Instance.IsTooFast(roomCapacity, selfJoinIndexInt, maxPlayerInputFrontId, minPlayerInputFrontId: newUdpLcacIfdId, ifdLagTolerance: slowDownIfdLagThreshold, p2pSessionManager.GetUnavailablePeerJoinIndicesCount());

                ifdFrontShouldLockStep = tooFastOrNot;
                if (inFrozenGracePeriod && ifdFrontShouldLockStep) {
                    if (!p2pSessionManager.GetIsCurrentLobbyOwner() && (csharpTimerRdfId > chaserRdfIdLowerBound + (freezeRdfLagThreshold << 1))) {
                        // [REMINDER] This is the "P2P analogy" of "acLagShouldLockStep".
                        //Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId}, chaserRdfIdLowerBound={chaserRdfIdLowerBound} inFrozenGracePeriod but too advanced as Lobby non-owner, will disable frozenGracePeriod: localRequiredIfdId={localRequiredIfdId}, lcacIfdId={newLcacIfdId}, newUdpLcacIfdId={newUdpLcacIfdId}");
                    } else {
                        ifdFrontShouldLockStep = false;
                    }
                }
                int acIfdLag = (localRequiredIfdId - newLcacIfdId);
                if (0 > acIfdLag) acIfdLag = 0;
                if (acIfdLag < ifdLag) {
                    Debug.LogWarning($"@csharpTimerRdfId={csharpTimerRdfId}, acIfdLag={acIfdLag} < ifdLag={ifdLag}, how is this possible#2? localRequiredIfdId={localRequiredIfdId}, lcacIfdId={newLcacIfdId}, newUdpLcacIfdId={newUdpLcacIfdId}");
                }
                if (null != networkInfoPanel) {
                    networkInfoPanel.SetValues(sendingFps, peerUpsyncFps, ifdLag, ifdFrontLockedStepsCnt, rollbackFrames);
                }
            }

            if (csharpTimerRdfId > battleDurationFrames && !resyncTimerGapBrake) {
                localTimerEnded = true;
            } else if (!resyncTimerGapBrake) {
                // [RESYNC] While the timer-gap brake holds, the battle clock must look STOPPED -- otherwise this peer
                // keeps counting down while the host is still 3s behind, which is the very symptom being fixed.
                readyGoPanel.setCountdown(csharpTimerRdfId, battleDurationFrames);
            }

            battleResultIsSet = isBattleResultSet(stepResultHolder);
            if (battleResultIsSet) {
                //settlementRdfId = timerRdfId;
                OnBattleStopped($"@csharpTimerRdfId={csharpTimerRdfId} battleResultIsSet=true");
                StartCoroutine(delayToShowSettlementPanel());
            } else {
                if (skipInterpolation) {
                    skipInterpolation = false;
                }
            }
            //throw new NotImplementedException("Intended");
        } catch (Exception ex) {
            Debug.LogError($"Error during OnlineMap.FixedUpdate csharpTimerRdfId={csharpTimerRdfId}, battleState={battleState}, calling cleanupNetworkSessionsReentrantSafe for manual rejoin: {ex.StackTrace}");
            if (PbPrimitivesOverride.ROOM_STATE_IN_BATTLE == battleState) {
                battleState = PbPrimitivesOverride.ROOM_STATE_FRONTEND_AWAITING_MANUAL_REJOIN;
                autoRejoinQuota = 0; // To require manual rejoin.
            }
        }
    }

    protected void resetCurrentMatch(string theme) {
        if (null != underlyingMap) {
            Destroy(underlyingMap);
        }
        string path = $"LevelMaps/{theme}/map";
        GameObject underlyingMapPrefab = Addressables.LoadAssetAsync<GameObject>(path).WaitForCompletion();
        if (null == underlyingMapPrefab) {
            Debug.LogError($"underlyingMapPrefab is null for theme={theme}");
        }
        underlyingMap = GameObject.Instantiate(underlyingMapPrefab, this.gameObject.transform);

        battleResultIsSet = false;

        // Reset lockstep and the per-match resync state
        frameLogDumped = false;
        ifdFrontShouldLockStep = false;
        ifdFrontShouldFreeze = false;
        resyncTimerGapBrake = false;
        resyncBrakeRdfCnt = 0;
        resyncLastRetransmitAtRealtime = -1.0f;
        resyncGaveUpWaitingForOwner = false;
        resyncLastObservedSelfIsOwner = 255;
        resyncLastObservedUdpLcacIfdId = -2;
        resyncLastUdpLcacAdvanceAtRealtime = Time.realtimeSinceStartup;
        frozenRdfCount = 0;
        frozenGracingRdfCnt = 0;
        localTimerEnded = false;
        rejoinDeadlineAtRealtime = -1.0f; // no rejoin is in flight at match start; also cleared by OnBattleStopped/DisposeRejoinTimer
        lastSentIfdId = -1;
        newLcacIfdId = -1;
        newUdpLcacIfdId = -1;
        maxPlayerInputFrontId = 0;
        minPlayerInputFrontId = 0;
        lastSentRefRdfIdAsOwner = -1;
        lastRefBroadcastAttemptAtTimerRdfIdAsOwner = -1;
        timerEndedRdfDerivedFromAllConfirmedInputFrameDownsync = false;
        timeoutMillisAwaitingLastAllConfirmedInputFrameDownsync = DEFAULT_TIMEOUT_FOR_LAST_ALL_CONFIRMED_IFD;

        SteamNetworkDoctor.Instance.Reset();
    }

    protected Task p2pSessionTask;
    protected CancellationTokenSource p2pSessionCancellationTokenSource;
    protected CancellationToken p2pSessionCancellationToken;
    protected void cleanupNetworkSessionsReentrantSafe() {
        SteamNetworkDoctor.Instance.Reset();

        if (null != p2pSessionCancellationTokenSource) {
            try {
                if (!p2pSessionCancellationTokenSource.IsCancellationRequested) {
                    //Debug.Log($"{GetType()}.cleanupNetworkSessions, cancelling udp session");
                    p2pSessionCancellationTokenSource.Cancel();
                } else {
                    //Debug.LogWarning($"{GetType()}.cleanupNetworkSessions, udpCancellationTokenSource is already cancelled!");
                }
                p2pSessionCancellationTokenSource.Dispose();
            } catch (ObjectDisposedException ex) {
                //Debug.LogWarning($"{GetType()}.cleanupNetworkSessions, udpCancellationTokenSource is already disposed: {0}", ex);
            } finally {
                Debug.Log($"{GetType()}.cleanupNetworkSessionsReentrantSafe, udpCancellationTokenSource disposed");
            }
            p2pSessionCancellationTokenSource = null;
        }

        if (null != p2pSessionTask) {
            if (TaskStatus.Canceled != p2pSessionTask.Status && TaskStatus.Faulted != p2pSessionTask.Status) {
                bool joined = false;
                try {
                    //Debug.Log($"{GetType()}.cleanupNetworkSessions, about to wait for p2pSessionTask with status={p2pSessionTask.Status}");
                    joined = p2pSessionTask.Wait(3000);
                } catch (Exception ex) {
                    //Debug.LogWarning($"{GetType()}.cleanupNetworkSessions, p2pSessionTask is already cancelled: {0}", ex);
                }
                if (joined) {
                    try {
                        p2pSessionTask.Dispose(); // frontend of this project targets ".NET Standard 2.1", thus calling "Task.Dispose()" explicitly, reference, reference https://learn.microsoft.com/en-us/dotnet/api/system.threading.tasks.task.dispose?view=net-7.0
                    } catch (ObjectDisposedException ex) {
                        //Debug.LogWarning($"{GetType()}.cleanupNetworkSessions, p2pSessionTask is already disposed: {0}", ex);
                    } catch (InvalidOperationException ex) {
                        //Debug.LogWarning($"{GetType()}.cleanupNetworkSessions, p2pSessionTask is still running: {0}", ex);
                    } finally {
                        Debug.Log($"{GetType()}.cleanupNetworkSessionsReentrantSafe, p2pSessionTask disposed");
                    }
                } else {
                    // "Task.Dispose()" on a still-running Task throws "InvalidOperationException", so it is skipped here;
                    // calling it anyway would abort teardown mid-way. Background loops do not read the battle handle,
                    // so the remaining hazard is shared session state rather than a use-after-free; keep the loud log.
                    Debug.LogError($"{GetType()}.cleanupNetworkSessionsReentrantSafe, p2pSessionTask still running after 3000ms (status={p2pSessionTask.Status}), Task.Dispose() skipped: background loops may still touch shared session state");
                }
            }
            p2pSessionTask = null;
        }

        p2pSessionManager.LeaveCurrentLobbyReentrantSafe();
        // The sender task can enqueue its owner self-loopback after the receiver's finally has already drained the
        // queue; clear once more after the teardown wait so no snapshot slot survives into the next battle on a
        // reused MapController.
        p2pSessionManager.ClearLocalBufferedSnapshots();
    }

    protected void showCharacterSelection() {
        if (characterSelectPanel.gameObject.activeSelf) {
            Debug.LogWarning("Calling showCharacterSelection while the panel is already active");
            return;
        }
        characterSelectPanel.ToggleUIInteractability(true);
        characterSelectPanel.gameObject.SetActive(true);
        Debug.LogWarning("Called showCharacterSelection");

        if (settlementPanel.gameObject.activeSelf) {
            settlementPanel.gameObject.SetActive(false);
        }
    }

    protected IEnumerator delayToShowSettlementPanel() {
        yield return new WaitForEndOfFrame();
        var arenaSettlementPanel = settlementPanel as ArenaSettlementPanel;
        if (PbPrimitivesOverride.ROOM_STATE_IN_BATTLE == battleState) {
            Debug.LogWarning($"Why calling delayToShowSettlementPanel during active battle? timerRdfId = {csharpTimerRdfId}");
        } else {
            battleState = PbPrimitivesOverride.ROOM_STATE_IN_SETTLEMENT;
            arenaSettlementPanel.postSettlementCallback = () => {
                showCharacterSelection();
            };
            arenaSettlementPanel.gameObject.SetActive(true);
            arenaSettlementPanel.toggleUIInteractability(true);
            /*
            var (ok, rdf) = renderBuffer.GetByFrameId(settlementRdfId - 1);
            if (ok && null != rdf) {
                arenaSettlementPanel.SetCharacters(rdf.PlayersArr);
            } else {
                Debug.LogWarning("No character info to show for settlementRdfId=" + settlementRdfId);
            }
            */
        }
    }

    protected override bool useArenaReflectingPoolRehearsal => true;

    public override void OnSettingsClicked() {
        if (PbPrimitivesOverride.ROOM_STATE_IN_BATTLE != battleState) return;
        arenaModeSettings.ToggleUIInteractability(true);
        arenaModeSettings.gameObject.SetActive(true);
    }

    protected override void OnDestroy() {
        OnBattleStopped($"{GetType()}.OnDestroy#1, about to clean up network sessions");
        if (UIntPtr.Zero != battle) {
            APP_DestroyBattle(battle);
            battle = UIntPtr.Zero;
        }
        bool shutdownRes = JPH_Shutdown();
        Debug.Log($"{GetType()}.OnDestroy#2, Jolt infra shutdown result = {shutdownRes}");

        cleanupNetworkSessionsReentrantSafe();
        Debug.LogWarning($"{GetType()}.OnDestroy#3, cleaned network sessions");
    }

    protected void OnApplicationQuit() {
        Debug.LogWarning($"{GetType()}.OnApplicationQuit#1");
        dumpFrameLogIfNeeded();

        // Cancel and join the p2p loops before the battle handles die: Unity calls "OnApplicationQuit" before
        // "OnDestroy", and "OnDestroy" then skips its own destroy. The loops no longer read the native battle
        // handle (they use PeerInactiveSnapshot), but the join still keeps old loops from overlapping the shared
        // session state of a restarted session.
        cleanupNetworkSessionsReentrantSafe();

        if (UIntPtr.Zero != battle) {
            APP_DestroyBattle(battle);
            battle = UIntPtr.Zero;
        }
        bool shutdownRes = JPH_Shutdown();
        Debug.Log($"{GetType()}.OnApplicationQuit#2, Jolt infra shutdown result = {shutdownRes}");

        Debug.LogWarning($"{GetType()}.OnApplicationQuit#3");
    }

    protected void OnApplicationFocus(bool hasFocus) {
        if (!hasFocus) {
            //Debug.Log("Application lost focus at: " + Time.time);
            if (null != focusLossPrompt) {
                focusLossPrompt.gameObject.SetActive(true);
                focusLossPrompt.toggleUIInteractability(true);
            }
        } else {
            //Debug.Log("Application regained focus.");
            focusLossPrompt.OnExit();
        }
    }
}
