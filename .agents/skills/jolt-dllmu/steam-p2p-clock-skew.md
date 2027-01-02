# Steam P2P battle-clock skew, resync, and peer availability

## The symptom is a real time offset, not a display bug

The HUD countdown is not a clock:

```
remaining = battleDurationFrames - csharpTimerRdfId        // ReadyGo.setCountdown
```

`csharpTimerRdfId` is a **per-process** render-frame cursor. "12s vs 9s" therefore means the two
simulations are 180 rdf apart (60 fps) — different points in the same match. Each peer also ends
the match on its own cursor (`if (csharpTimerRdfId > battleDurationFrames) localTimerEnded = true`),
so the ahead peer shows settlement ~3 s before the other finishes.

How a skew is *created*: a peer stalls (Wi-Fi switch, long main-thread hang), Unity's fixed-timestep
loop then runs the backlog in a burst (`Time.fixedDeltaTime = 1/BATTLE_DYNAMICS_FPS`), and each
`FixedUpdate` steps exactly one rdf using **predicted** peer input (`regulateCmdBeforeRender`).
While that peer is the lobby owner it is the frame authority -- its
`produceAndBroadcastAuthoritativeDaRegularAsOwner` snapshots adopt its own front via the owner-signal
self-loopback -- so it is allowed to run ahead.

## Why the stock mechanisms can never repair it

`timerRdfId` has exactly three writers, and all are one-way:

| Writer | Effect | Gate |
|---|---|---|
| `FrontendBattle::Step` | `+1` per call | none |
| `DirectSnatch` | `timerRdfId = chaserRdfIdLowerBound` | `if (timerRdfId > chaserRdfIdLowerBound) return false;` — **refuses to pull an ahead peer back** |
| `OnDownsyncSnapshotReceived` | `timerRdfId = refRdfId` | only when `refRdfId >= rdfBuffer.StFrameId + rdfBuffer.N` (a full 60 s buffer, `rdfBufferSize = 60 * FPS`) |

The refRdf adoption predicate itself is a fixed point of a constant offset:
`if (refRdfId >= oldChaserRdfIdLowerBound) { chaserRdfId = chaserRdfIdLowerBound = refRdfId; }`.
Two cursors advancing at the same +1/tick rate keep a constant difference, so the behind peer's
owner-published refRdf is **permanently "stale"** for the ahead peer and gets dropped. Rollback
(`handleIncorrectlyRenderedPrediction`, `ChaseRolledBackRdfs`) rewinds `chaserRdfId` only — it
never rewinds `timerRdfId`, so it cannot touch the countdown.

The pre-existing freeze cannot close it either:

- it is keyed on `ifdIdLag = localRequiredIfdId - newUdpLcacIfdId` against a **300 ms** tolerance,
  not on the timer difference;
- it is time-boxed: `frozenRdfCountLimit = 1.5*FPS = 90` steps, then `startFrozenGracePeriod`
  forces a release for a fixed `frozenGracePeriodRdfCount = FPS = 60` steps, during which
  `ifdFrontShouldFreeze = (!inFrozenGracePeriod && tooFastOrNot)` is **false**. The release window used
  to shrink 90→45→30 with a floor; that ladder was removed, so a frozen peer is now let through for the
  same 1 s every cycle (frozen ~60% of the time);
- it is symmetric, and a braked peer emits nothing (`return` happens before
  `FRONTEND_UpsertSelfCmd_With_Ifd_Output` and `FRONTEND_ProduceUpsyncSnapshotRequest`), so the
  other peer's front also stalls and it brakes too — the "lag-induced-freezing avalanche". Its
  only escape hatch, `produceAndBroadcastAuthoritativeDaRegularAsOwner`, is **owner-only**, and after
  migration the ahead peer is the non-owner that needs it.

## The shipped fix (C# logic + native peer-inactive state)

In the Unity client project, `Assets/Scripts/PageController/SteamOnlineMapController.cs` and
`Assets/Scripts/Jolt/SteamP2PSessionManager.cs`, with peer-inactive storage in native `BaseBattle`
(`joltc_api.h`) and the C# reason table in `JoltCSharpBindings.cs`. The only proto change is
`UA_RECOVERY_PROBE` in `UpsyncAct`; no scene change.
Search tokens, not line numbers, since lines drift:

| grep for | Role |
|---|---|
| `RESYNC_ENGAGE_RDF` (constants block) | 2 s engage threshold, 20 s safety valve, 32-rdf retransmit interval/real-time throttle, diagnostics fields |
| `trySendResyncRetransmit` | the UPSYNC command retransmit (the "twin", see below); produces directly into a rented 16 KiB upsync slot |
| `formatResyncDiagnostics` | shared one-line diagnostics used by every `[RESYNC-WAIT]` log |
| `MaybeEnqueRecoveryProbes`, `EnqueRecoveryProbe`, `TryHandleRecoveryProbeInbound`, `HandleRecoveryProbeInbound`, `sessionFailureRecoveryCandidateGenerations` | `SessionFailure` recovery probe: main enqueues a serialized `WsReq` carrying its candidate generation in `seq_no` into `senderBuffer`; `send` revalidates the main-thread-written generation mirror and sends on upsync channel 0 with `AutoRestartBrokenSession`; the main-thread upsync poll routes probes before `RemoveDisconnectedRecord`, and only while the sender is still a candidate clears `TransportDisconnected` |
| `PeerInactiveSnapshot`, `RefreshPeerInactiveSnapshot`, `ResetPeerInactiveSnapshot` | immutable main-thread-published copy of native peer-inactive reasons/count for background send and DEBUG traces; refreshed after each native transition and reset with `ClearAllPeerInactive`/`APP_ClearBattle`/`ResetStartRdf`, so background jobs never read the native battle handle |
| `SnapshotBufferPool`, `RentDownsyncSnapshotBuffer`, `RentUpsyncSnapshotBuffer`, `ClearLocalBufferedSnapshots` | fixed-capacity preallocated snapshot slots (256 KiB downsync, 16 KiB upsync; `ConcurrentQueue` free list); queue items carry the logical length, producers/receivers rent, senders/handlers return; teardown drains/returns slots |
| `resyncPeerConnected =` | the brake state machine, inside the existing pre-step `IsTooFast` block; uses `GetUnavailablePeerJoinIndicesCount()` |
| `if (resyncTimerGapBrake)` (first one in the frozen branch) | hard brake: zeroes `frozenRdfCount`/`frozenGracingRdfCnt` so no grace period can release it |
| `RESYNC_RETRANSMIT_MIN_FROZEN_RDF` | also retransmit from the legacy 300 ms freeze path after ~133 ms |
| `&& !resyncTimerGapBrake` | freezes the countdown and withholds `localTimerEnded` while braked |
| `Reset lockstep` | per-match reset of the resync state |
| `PeerDisconnectCause`, `PeerInactiveReason`, `MarkPeerSettled` | resync-no-ack settlement: `MarkPeerSettled` closes the stale Steam session to force fresh ICE and stores native reason `ResyncSettled` (inactive bit set, counts as unavailable for free-run), but sends/`AutoRestartBrokenSession` stay enabled; lobby-left and session-failure timeouts still use `AddDisconnectedRecord` -> `TransportDisconnected` (close + send gate) |
| `ClearInBattleUnavailableOnInboundTraffic` | owner-gated downsync/lobby-chat inbound clears native `ResyncSettled`/suspicion only; a genuine `TransportDisconnected` reason is left alone |
| `ClearSuspectedDisconnecting`, `RemoveDisconnectedRecord`, `ClearInBattleUnavailableOnInboundTraffic` | recovery/clear hooks used by `onSessionRequest`, `onLobbyDataUpdated`, the owner downsync/lobby-chat paths, and the main-thread poll handlers (`pollAndHandleFromOwnerRecvBuffer`/`pollAndHandleUdpRecvBuffer`) that drain `BufferedSnapshot`s from the receive loops |
| `APP_GetPeerInactiveMask`, `APP_GetPeerInactiveState`, `APP_TrySetPeerInactive`, `APP_TryClearPeerInactive`, `APP_ClearAllPeerInactive` | native owns an opaque `uint32_t` reason per peer (0 = active) plus the derived `inactiveJoinMask`; C# defines the numbers in `PeerInactiveReason` and decodes packed old state via `PeerInactiveState`. Probes, writes and mask reads are lock-free atomics; there is no native mutex and no C# write lock. `FrontendBattle` has a single writer (main thread); authoritative `BackendBattle` ordering is owned by `backend/jtbattlesrv/Battle/Room.cs`. There is no C# availability dictionary or lock |
| `produceAndBroadcastAuthoritativeDaRegularAsOwner`, `broadcastDaRegularAsOwner`, `ownerSignalSend` | all owner reference snapshots (initial, periodic, `RejoinRefRdf`, freeze-avalanche breaker) are enqueued on the P2P owner-signal channel, never lobby chat: `SteamNetworkingMessages` permits up to 512 KiB while `SendLobbyChatMsg` is capped at 4 KiB. The producer rents a 256 KiB `SnapshotBufferPool` slot and produces directly into it (no per-snapshot `new byte[]`/`BlockCopy`); scheduling uses `lastRefBroadcastAttemptAtTimerRdfIdAsOwner` (set even when the producer fails) so a failed snapshot cannot retry every FixedUpdate. `lastSentRefRdfIdAsOwner` advances only after an actual enqueue/send. `prepareSignal` (59 bytes) remains the only lobby-chat payload. |
| `ClearAllPeerInactive`, `ResetP2PSession`, `onLobbyEntered` | `ResetP2PSession`/`onLobbyEntered` clear C# suspicion and call the native clear-all (battle-handle guarded, not battleState gated), removing both the inactive bits and their reasons so a mid-battle rejoin that uses `DirectSnatch` instead of `ResetStartRdf` cannot keep a peer inactive. Logs `[REJOIN-MASK] cleared native inactive mask …`. |

Design points that matter:

- **Non-owner only, and only while the peer is available.** The lobby owner is the frame authority
  and must keep moving; skip when `GetUnavailablePeerJoinIndicesCount() + 1 >= roomCapacity`
  (1v1: `roomCapacity == 2` is hardcoded in `Start()`). "Unavailable" is the native inactive union (either
  `TransportDisconnected` or `ResyncSettled` reason).
- **The gap is measured as `ifdLag << InputScaleFramesRuntime`** (runtime `InputScaleFrames` is
  overridden to 1 in `PbPrimitivesOverride`, so 1 ifd = 2 rdf = 33.3 ms), i.e. the
  host's clock distance in disguise, recomputed every tick. Deliberately *not* from
  `downsyncSnapshotHolder.RefRdfId`: that arrives on the Lobby owner's `REF_RDF_ID_INTERVAL_RDF_CNT = 300`
  rdf (5 s) cadence — coarser than the 3 s being fixed — and needs staleness extrapolation.
- Engage at `RESYNC_ENGAGE_RDF = 120` rdf, release at `freezeRdfLagThreshold = 18` rdf
  (hysteresis; no overlap with the legacy threshold of `freezeIfdLagThreshold = 4` ifd = 16 rdf).
- 20 s `RESYNC_BRAKE_MAX_RDF` valve logs `LogError ... GIVING UP`, sets `resyncGaveUpWaitingForOwner` (a NON-owner-only latch: an owner never waits for itself) and falls
  through; without that latch the next `FixedUpdate` re-engages on the still-present gap, so the clock
  advances 1 rdf per 20 s forever. In the normal resync-no-ack path the 5 s suspicion timeout settles
  the peer first, so the brake stops through `!resyncPeerConnected` and `resyncGaveUpWaitingForOwner` stays
  false; the 20 s valve is the fallback when no settlement happened (for example DaRegulars keep
  arriving while the host front stays stuck).

### The twin: why the brake alone deadlocks, and the retransmit primitive

A braked peer produces no new commands. When the host still needs the ahead peer's frames to fill a
hole (the host-migration case the twin was added for), the host's `udpLcacIfdId` stops advancing and
the host brakes itself within ~4 ifd; an owner can also self-advance via its own loopback/inactive
mask, in which case the replay is only a repair/keepalive path. Where the host is stuck, the repair
must come from the ahead peer, and it can:

```
FRONTEND_ProduceUpsyncSnapshotRequest(battle, seqNo, proposedStIfdId, proposedEdIfdId, &outLastIfdId, bytes, &cnt)
```

accepts an **arbitrary ifd range** (the regular path only ever asks for
`[lastSentIfdId + 1, toGenIfdId + 1)`, which by construction can never repair an already-sent-and-lost
hole). The resulting `WsReq(UA_CMD)` goes over the **UPSYNC** channel, which is neither owner-gated
on send nor filtered by sender identity on receive — unlike DOWNSYNC, where
`SteamP2PSessionManager.downsyncSnapshotRecv` drops anything whose sender is not
`GetCurrentLobbyOwnerId()`. It carries only `cmd_list` (never a `ref_rdf`), so it cannot hijack the
receiver's `chaserRdfIdLowerBound`.

Traps encoded in `trySendResyncRetransmit`:

- **Do not anchor the window at `newUdpLcacIfdId + 1`.** On the peer that used to be the Lobby owner,
  `udpLcacIfdId` was dragged up to `lcacIfdId` by its own DaRegular loopback adoption
  (`if (lcacIfdId > udpLcacIfdId) udpLcacIfdId = lcacIfdId;`), so it sits at that peer's front and
  knows nothing about the older frames the new host still lacks. Use a fixed window ending at
  `toGenIfdId` (`RESYNC_BRAKE_MAX_RDF >> InputScaleFramesRuntime`, 600 ifd = 20 s at the runtime
  scale; the 20:08 log's `[1647, 2245]` replay was 619 B); the receiver skips ids it already has
  (`if (ifdId <= lcacIfdId) continue;`).
- **Do not advance `lastSentIfdId`** — that field belongs to the regular send path.
- **Do not throttle the replay on `csharpTimerRdfId`.** While the brake holds, that cursor is frozen,
  so a `refRdfId < lastRetransmitRdfId + interval` guard allows exactly one replay per brake. The
  throttle uses `Time.realtimeSinceStartup` and `RESYNC_RETRANSMIT_INTERVAL_SECONDS` (32 rdf ≈
  533 ms); `trySendResyncRetransmit` is also called from the legacy-freeze path, which freezes the
  cursor the same way.

The host consumes it in `Update()` → `pollAndHandleUdpRecvBuffer` → `FRONTEND_OnUpsyncSnapshotReqReceived`,
then `moveForwardUdpLastConsecutivelyAllConfirmedIfdId` advances `udpLcacIfdId`, and its own
`ifdIdLag` collapses. This works **because** the receive path is in `Update()`, not gated by the
`FixedUpdate` freeze.

## Constants and tuning

| Constant | Value | Meaning |
|---|---|---|
| `RESYNC_ENGAGE_RDF` | `2 * FPS` = 120 | engage threshold; raise if it fires in a healthy match |
| release threshold | `freezeRdfLagThreshold` = 18 | residual ≤ 0.3 s; tighten only if tick-digit parity matters more than chatter |
| `RESYNC_BRAKE_MAX_RDF` | `20 * FPS` = 1200 | give-up valve, latched after it first fires |
| `RESYNC_NO_ACK_TIMEOUT_MILLIS` | 2000 | no acknowledgement for this long while braked ⇒ host marked `suspectedDisconnecting` and re-punched, brake held (no forfeit yet) |
| `SUSPECTED_DISCONNECTING_TIMEOUT_MILLIS` / `_REPUNCH_INTERVAL_MILLIS` | 5000 / 1000 | window a suspected peer gets before `MarkPeerSettled` (ResyncNoAck only) / `AddDisconnectedRecord` (lobby-left and session-failure paths), and the re-punch cadence inside it |
| `RECOVERY_PROBE_INTERVAL_MILLIS` | 2000 | low-rate `AutoRestartBrokenSession` `WsReq` probe on upsync channel 0 for `SessionFailure`-origin candidates; enqueued into the existing upsync sender; no dedicated probe channel |
| `RESYNC_RETRANSMIT_INTERVAL_RDF` | 32 | real-time throttled, ~1.9 replays/s (~533 ms) while braked; 615–619 B per replay ⇒ ~1.2 KB/s |
| `RESYNC_RETRANSMIT_MIN_FROZEN_RDF` | 8 | delay before repairing from the legacy freeze path |
| replay window | `RESYNC_BRAKE_MAX_RDF >> InputScaleFramesRuntime` = 600 ifd at runtime scale 1 | fixed window ending at `toGenIfdId`, covers the 20 s valve |
| `RESYNC_WAIT_LOG_INTERVAL_RDF` | `FPS` = 60 | 1 s heartbeat |
| `resyncLogEnabled` | `true` | plain field (not serialized) — defaults true without touching the scene |

Related existing values worth knowing: `freezeIfdLagThreshold = 4` ifd (300 ms),
`slowDownIfdLagThreshold = 1` ifd (130 ms), `frozenRdfCountLimit = 90`,
`frozenGracePeriodRdfCount = 60` (fixed release window, no ladder), `REF_RDF_ID_INTERVAL_RDF_CNT = 300`,
`rdfBufferSize = 3600` rdf.

## Reading the logs

Search `[RESYNC` in `%USERPROFILE%\AppData\LocalLow\<companyName>\<productName>\Player.log`
(Editor: type `RESYNC` in the Console filter; two instances on one machine overwrite each other —
launch one with `-logFile C:\tmp\p2.log`).

| Line | Meaning |
|---|---|
| `[RESYNC-WAIT] DETECTED that this non-owner peer is AHEAD OF THE HOST` | the brake fired; carries `gap=...rdf(...s)`, `localCountdown`, `hostCountdownEst`, `localRequiredIfdId`, `udpLcacIfdId`, `toGenIfdId`, `chaserRdfIdLowerBound` |
| `[RESYNC-WAIT] STILL WAITING` | 1/s; `gap` must fall and `udpLcacIfdId` must rise |
| `[RESYNC-WAIT] RESUMED, host caught up after waitedRdf=` | success; `waitedRdf` ≈ the original skew |
| `[RESYNC-WAIT-OWNER] cannot wait ... own front is stuck` | mirror line, always the host side |
| `[RESYNC-WAIT] stopped waiting without the host catching up` | ownership changed, or the peer became unavailable (settled in battle, disconnected outside) |
| `[RESYNC-WAIT] no acknowledgement for <n>ms, hostJoinIndex=… is suspectedDisconnecting` | the ack clock fired: the host is suspected and re-punched, and the brake is held for the suspicion window |
| `[SUSPECT] peerJoinIndex=… suspectedDisconnecting since=…, cause=…` | a session failure/resync no-ack was treated as transient; sends to that peer continue |
| `[SUSPECT] peerJoinIndex=… suspectedDisconnecting cleared` | inbound traffic proved the link is back |
| `[SUSPECT] peerJoinIndex=… did not come back within <n>ms, settling with a stale-session close while keeping sends/AutoRestart enabled` | only the ResyncNoAck timeout: stored native reason `ResyncSettled`, closed the stale session to force fresh ICE, kept sends enabled; the survivor runs free |
| `[SETTLE] peerJoinIndex=… cause=…: closed stale session, sends/AutoRestart stay enabled…` | `MarkPeerSettled` closed the stale session, set the native `ResyncSettled` reason + inactive bit and counted the peer as unavailable |
| `[SUSPECT] peerJoinIndex=… did not come back within <n>ms, recording it as disconnected` | `LogError`; session-failure/other non-ResyncNoAck timeout path records a transport disconnect (`CloseSessionWithUser` + send gate). Lobby-left records immediately via `Closed … AddDisconnectedRecord/onLobbyChatUpdated/…` |
| `[RESYNC-TRACE] …` | **DEBUG builds only** (`#if DEBUG`): replay cadence/bytes, owner downsync arriving while settled/suspected, DaRegular application with before/after lcac and brake state, rate-limited sends to settled/disconnected peers, `MarkPeerSettled` counts |
| `[RESYNC-WAIT] GIVING UP` | `LogError`; real divergence, now latched so the clock runs free instead of re-freezing |
| `[PROBE] armed recovery probe for peerJoinIndex=…` | a `SessionFailure` suspicion timed out into `TransportDisconnected`; peer added to recovery candidates before the stale-session close |
| `[PROBE] enqueued recovery probe for peerJoinIndex=…, generation=…` | main-thread `Update` queued a `WsReq` probe into `senderBuffer` every `RECOVERY_PROBE_INTERVAL_MILLIS` while the candidate was still `TransportDisconnected` |
| `[PROBE] sent recovery probe to peerJoinIndex=…, generation=…` | the existing `send` task sent the probe on upsync channel 0 with `AutoRestartBrokenSession`; includes `sentCnt`, `sendResult` |
| `[PROBE] dropped queued recovery probe generation=…` | by the time `send` dequeued the probe, the candidate mirror no longer matched that generation, or the peer was no longer `TransportDisconnected`; no Steam call was made |
| `[PROBE] received recovery probe from peerJoinIndex=…, generation=…` | the main-thread upsync poll parsed the Act-first prefix and `seq_no`, then routed the probe to `HandleRecoveryProbeInbound`; `generation` is sender-local diagnostic data |
| `Peer joinIndex=… recovered from session-failure disconnect` / `Ignored stale recovery probe…` | main-thread handler accepted (still a candidate, cleared only `TransportDisconnected`) or ignored (candidate already removed by lobby-left/settle/recover/reset) |

Diagnosis: flat `gap` + static `udpLcacIfdId` with `retransmit(sent>0, empty=0)` means the host is
receiving (or the replay is queued) but not applying. With the real-time 32-rdf throttle, `sent`
should rise by ~1.9/s while braked; a `sent` stuck at 1 for the whole brake means the throttle
regressed to the old frozen-`csharpTimerRdfId` bug. `empty>0`/`lastBytes=0` means the producing side
had nothing self-confirmed. No `DETECTED` at all with a visible mismatch means the peer never crossed
2 s of **ifd** lag or still thinks it is the Lobby owner.

When `udpLcacIfdId` and `lcacIfdId` are both `-1`, no frames were ever exchanged and it was never a
skew — the session died. Observed cause (2026-12): the Steam client's own networking lifecycle
wedged, so `SteamNetworkingMessages.GetSessionConnectionInfo` reads
`k_ESteamNetworkingConnectionState_ProblemDetectedLocally` with `m_eEndReason = 5003`
(`k_ESteamNetConnectionEnd_Misc_SteamConnectivity`) while the lobby still lists both peers, and only a
Steam-client restart clears it. The game's answer is `OnSessionWithPeerFailed` → `suspectedDisconnecting`: the
peer is still transmitted to (closing the session would silence `send` and with it the
`AutoRestartBrokenSession` ICE retry), re-punched every `SUSPECTED_DISCONNECTING_REPUNCH_INTERVAL_MILLIS`, and
resolved after `SUSPECTED_DISCONNECTING_TIMEOUT_MILLIS`: a `ResyncNoAck` timeout goes to `MarkPeerSettled`
(closes the stale session to force fresh ICE, keeps sends/AutoRestart enabled, adds the inactive mask);
lobby-left and session-failure timeouts still use `AddDisconnectedRecord` (close + send gate). A
`SessionFailure` timeout also arms a recovery candidate: `Update` enqueues a serialized `WsReq` carrying
its candidate generation in `seq_no` into the existing upsync sender every `RECOVERY_PROBE_INTERVAL_MILLIS`.
The probe is written as `[0x18, UA_RECOVERY_PROBE, 0x08, varint(seq_no)]`, so `Act` comes first and the
first two bytes are a fixed probe signature; normal upsync payloads are not C#-parsed. Candidate and
native-state writes stay on the main thread; the existing `send` task sees the prefix, parses `SeqNo` with
its own reused `WsReq`, `Volatile.Read`s the per-peer generation mirror, and sends only while the exact
generation matches and the peer is still `TransportDisconnected` (a lobby-left/settle/recover/reset disarm
drops the queued probe). The generation counter is reset per battle in `ClearSessionFailureRecoveryCandidates`
so it is bounded and cannot overflow; it is only a sender-side optimization because receipt is gated by the
receiver's own candidate set. Probes bypass the normal `TransportDisconnected` gate, skip self-loopback, and
use channel 0 with `AutoRestartBrokenSession`. `upsyncSnapshotRecv` still polls only channel 0; the
main-thread `pollAndHandleUdpRecvBuffer` detects and parses the probe prefix before
`RemoveDisconnectedRecord` and native `FRONTEND_OnUpsyncSnapshotReqReceived`, so a probe never reaches the
normal upsync path. `HandleRecoveryProbeInbound` clears only when the sender is still a candidate and only
`TransportDisconnected`, so even a probe already past the send check and in flight cannot clear a
lobby-left gate. The receiver does not compare `seq_no` with its local mirror; it is sender-local and only
logged. This lets a symmetric outage longer than the 5 s timeout rebuild the session without an
external event. Candidates are dropped when the reason clears, the peer is settled, or a lobby-left event
replaces the cause. The
`RESYNC_NO_ACK_TIMEOUT_MILLIS` dead-man switch is what starts that window when the host stops acknowledging:
`newUdpLcacIfdId` is the only proof the host consumed anything — our own UPSYNC is looped back into
`localUpsyncSnapshotBytesBuffer` by `send()`, so a recv-buffer counter merely counts our own replays. A new
session request/upsync is the main wake path for a resync-settled peer (`onSessionRequest`/`upsyncSnapshotRecv`
clear settlement and the owner resumes sends); an owner DaRegular/lobby chat also clears settled/suspicion.
Genuine `TransportDisconnected` inactive reasons are not cleared by downsync.

## Verify

No editor needed. `Assembly-CSharp.csproj` is the source of truth (its `HintPath`s also reveal the
Unity install root, e.g. `C:\Program Files\Unity 6000.1.17f1\Editor\Data`):

1. If `.dsh-tmp/compile_frontend.py` exists at the checkout root (gitignored, machine-local), run it
   and expect `CSC_EXIT=0 errors=0`.
2. Portable fallback: build a `.rsp` from the csproj — every `Reference/HintPath`, plus
   `Library/ScriptAssemblies/{Assembly-CSharp-firstpass,com.rlabrecque.steamworks.net}.dll` for the
   `ProjectReference`s, plus every `Compile/@Include`; flags `-target:library -nostdlib+
   -langversion:9.0 -unsafe+ -define:<DefineConstants>`; compile with Unity's own Roslyn:
   `<Editor>/Data/NetCoreRuntime/dotnet.exe <Editor>/Data/DotNetSdkRoslyn/csc.dll @file.rsp`.
   The only warnings from `SteamOnlineMapController.cs` are three pre-existing unused `ex`
   (CS0168) in the session-cleanup catches.
3. Playtest: one clean 1v1 must produce **no** `[RESYNC-WAIT]` at all (otherwise the 2 s engage threshold is
   too tight for that network). Then the real case: peer A hosts, A stalls/switches Wi-Fi and bursts
   ahead, B becomes the Lobby owner — expect `DETECTED` → falling `gap` → `RESUMED`, with the frozen HUD
   countdown resuming only when both agree.
4. Dead session / Wi-Fi switch:
   - Quit the peer's Steam client mid-battle: expect `onLobbyChatUpdated/k_EChatMemberStateChangeLeft` →
     `Closed SteamNetworkingMessages session … AddDisconnectedRecord/onLobbyChatUpdated/…` and `OnLobbyPeerLeft`;
     a session-failure timeout likewise ends in `[SUSPECT] … recording it as disconnected` + close.
   - A Wi-Fi switch whose ICE session breaks: the lobby-left close must happen so the returning peer gets a **new**
     SteamNetworkingMessages session. If the resync brake engaged before the reconnect, expect `[RESYNC-WAIT] DETECTED`
     → `[SUSPECT] … cause=ResyncNoAck` → `[SETTLE] peerJoinIndex=… cause=ResyncNoAck: closed stale session,
     sends/AutoRestart stay enabled…`. The new session request/upsync clears settlement (`Peer joinIndex=… in-battle
     unavailable state cleared` / `settled in-battle state removed`), the owner resumes sends, and if lag is still
     ≥ 120 rdf the brake re-engages and ends in `RESUMED`.
   - Watch the DEBUG-only `[RESYNC-TRACE]` lines (replay cadence, downsync while settled, DaRegular application,
     sends to settled/disconnected peers). If a battle is force-closed while hung, `OnApplicationQuit` now dumps the
     frame log before destroying the battle; otherwise no p log is produced.
   - Rejoin: expect `broadcasted DaRegular (refRdfId=…): RejoinRefRdf`; it travels through `ownerSignalSend` like
     every other owner reference snapshot (no lobby-chat chunk callbacks). If the producer cannot fit its 256 KiB
     buffer, expect `failed to produce DaRegular (…): <motivation>; next reference attempt is scheduled after 300
     rdf`; it retries only at the next reference interval, never once per FixedUpdate. If the P2P task had
     completed/faulted, the rejoin branch restarts it first (`Started/restarted p2pSessionTask in OnLobbyEntered
     rejoin branch`), so `send`/`ownerSignalSend`/`upsyncSnapshotRecv` exist again.
   - Late auto-rejoin failure after recovery: a Wi-Fi switch can fail the `JoinLobby` issued by
     `AttemptToRejoinBattle` while the old P2P session already delivers a `RefRdf` and `FRONTEND_DirectSnatch`
     restores `IN_BATTLE`. The pending `LobbyEnter_t` then arrives with `k_EChatRoomEnterResponseError` at
     `battleState=4`. Expect `Ignoring obsolete failed LobbyEnter_t for current lobby …` and **no**
     `OnLobbyEnterUnavailable` prompt: the rejoin failure is obsolete once the client is back in the same lobby's
     battle. A failure while still `FRONTEND_REJOINING` must still reach `OnRejoinFailed`, and a failed join to a
     different lobby while in battle must still raise `LobbyEnterUnavailable`.
   - Rejoin deadline and late callbacks: the rejoin timeout is a main-thread `rejoinDeadlineAtRealtime` (a `System.Threading.Timer` was removed: its callback fires on a ThreadPool thread but touched Unity UI) armed on
     `JoinRequested` (`AttemptToRejoinBattle`) and refreshed on `OnLobbyEntered`; `Update` expires it to
     `AWAITING_MANUAL_REJOIN` via `OnRejoinFailed` (which also clears the deadline). A `LobbyEnter_t` (success or
     failure) arriving after that expiry is abandoned and ignored (`###Ignoring late LobbyEnter_t … (rejoin already
     retired)###`) rather than half-adopted or surfaced as `OnLobbyEnterUnavailable`. `AttemptToRejoinBattle`
     returns `AttemptToRejoinBattleResult { NotLive, JoinRequested, AlreadyInTarget }`, so `OnLobbySelfLeft`
     treats `AlreadyInTarget` as a resume (no manual prompt) instead of clobbering the restored `IN_BATTLE`.
     The `AlreadyInTarget` resume and the late-success retirement both call `ClearPeerAvailabilityAfterRejoin`
     (C# suspicion + recovery candidates + native inactive mask + snapshot); the late-success retirement also
     re-adopts lobby ownership (`AdoptLobbyOwnership`) but only when the callback matches the retired rejoin
     target or the current lobby (an unrelated pending request is ignored as stale), and the resume restores the P2P
     session via `startP2PSessionTaskIfNotYet` + `PunchPeers`. A self-left while
     `localTimerEnded` (finalizing) leaves `IN_BATTLE` so the settlement handler stops the battle.

## Pitfalls

- Assuming `NetworkDoctor` is the live Steam path. The scene's controller calls
  **`SteamNetworkDoctor.IsTooFast`** (no `sendingFps` gate, no skip quota); `NetworkDoctor` is the
  WS/`OnlineMapController` path.
- Anchoring the retransmit at `udpLcacIfdId + 1` (the drag problem above), or letting the retransmit
  carry a `ref_rdf` (a non-owner refRdf would set the receiver's `chaserRdfIdLowerBound` and cause a
  visible jump).
- Braking the Lobby owner, or forgetting that `allOthersDisconnected`
  (`GetUnavailablePeerJoinIndicesCount() + 1 >= roomCapacity`) short-circuits the brake — that bypass
  must be preserved, and the unavailable count comes from the native inactive mask covering both
  `ResyncSettled` and `TransportDisconnected` reasons.
- Treating the ResyncNoAck timeout as a transport forfeit: `MarkPeerSettled` must store `ResyncSettled`,
  not `TransportDisconnected`, so `send`/`ownerSignalSend` keep `AutoRestartBrokenSession` alive, **but
  `MarkPeerSettled` must close the stale Steam session** so fresh ICE can form. Do not route
  `onLobbyChatUpdated` left/disconnected events or `SessionFailure` timeouts through `MarkPeerSettled`:
  those must still use `AddDisconnectedRecord` (close + send gate). Keeping p2's old broken session open
  on a host Wi-Fi switch produced 154 consecutive ICE end-to-end timeouts and no recovery; closing it is
  what lets the returning peer establish a new session.
- Treating a `SessionFailure` timeout as permanent: the 5 s `TransportDisconnected` gate is paired with the
  low-rate probe. Keep it as a serialized `WsReq` with `UA_RECOVERY_PROBE` on the existing upsync channel
  (fixed Act-first two-byte prefix) and arm candidates only from the `SessionFailure` cause; a lobby-left
  disconnect must not be probed.
- Clearing a probe receipt via `RemoveDisconnectedRecord` (`PeerInactiveReason.Any`) or without the candidate
  check: an in-flight probe can arrive after `onLobbyChatUpdated` set `TransportDisconnected`, and would
  re-enable sends to a departed peer. `HandleRecoveryProbeInbound` must require membership in
  `sessionFailureRecoveryCandidateJoinIndices` and clear only `TransportDisconnected`.
- Sending probes from `Update` or adding a dedicated probe receive loop/task/channel: enqueue them into the
  existing `senderBuffer` processed by `send`; `upsyncSnapshotRecv` still polls only channel 0, so there are
  still only the four P2P I/O tasks and no main-thread Steam call. In `pollAndHandleUdpRecvBuffer`, route
  probes before `RemoveDisconnectedRecord` and the native parser.
- Revalidating a queued probe only with `IsPeerTransportDisconnected`: a lobby-left
  `AddDisconnectedRecord` disarms the candidate without changing an already-`TransportDisconnected` native
  reason, so the queued probe would still be sent and could reopen a session path to a departed peer. Tag
  each queued probe with its per-peer candidate generation (carried in `seq_no`); write the generation
  mirror only on the main thread alongside the candidate set, let the `send` task `Volatile.Read` it just
  before sending and drop mismatches, and never let the `send` task write candidates or native state.
- Letting downsync clear a genuine `TransportDisconnected` reason: `downsyncSnapshotRecv` and
  `onLobbyChatMsg` clear `ResyncSettled`/suspicion only.
- Treating every failed `LobbyEnter_t` during a battle as fatal: after `AttemptToRejoinBattle`, the old P2P
  session can deliver a `RefRdf` and `FRONTEND_DirectSnatch` can restore `IN_BATTLE` **before** Steam's failed
  enter callback for that same lobby arrives. `onLobbyEntered` must ignore that obsolete failure when
  `battleState == IN_BATTLE && targetLobbyId == m_currentLobbyId`; otherwise a Wi-Fi-switch rejection becomes a
  false `LobbyEnterUnavailable` prompt while the battle is still running (and the peer has already accepted the
  recovered session). Keep the `FRONTEND_REJOINING` branch ahead of it so a real rejoin failure still reaches
  `OnRejoinFailed`, and keep the generic path for a failed join to a different lobby.
- Treating a `LobbyEnter_t` that lands after the rejoin deadline as still live: `Update` expires the deadline to
  `AWAITING_MANUAL_REJOIN` before Steam's late callback arrives. `onLobbyEntered` must then abandon and ignore both
  a late success (which would half-adopt the lobby with no session restart) and a late failure (which would
  otherwise fall through to `OnLobbyEnterUnavailable`). Guard both on `battleState == AWAITING_MANUAL_REJOIN`.
- Writing the native inactive bit outside `APP_TrySetPeerInactive`/`APP_TryClearPeerInactive` (the old
  `APP_SetPlayerActive`/`APP_SetPlayerInactive`/`APP_SetInactiveJoinMask` setters were removed): the bit and
  its reason would disagree, so `send`/counts and the reason probe would describe different states. The two
  remaining writers update the packed state + mask directly, but they are **separate atomics**: a second
  concurrent writer can leave them transiently disagreeing. Keep one writer at a time; do not add a native
  or C# write mutex.
- Treating backend `joinerLock` as covering all native state writes: it covers the join/dismiss lifecycle,
  but `BACKEND_ResetStartRdf` and `APP_ClearBattle` run after it is released, so their ordering relies on
  room state/lifecycle in `Room.cs`, not on `joinerLock` itself.
- Moving the `ClearInBattleUnavailableOnInboundTraffic`/`RemoveDisconnectedRecord` calls back into the
  `downsyncSnapshotRecv`/`upsyncSnapshotRecv` tasks would reintroduce a background writer and break the
  frontend single-writer assumption behind the lock-free native state. Receive loops enqueue a
  `BufferedSnapshot(bytes, bytesCnt, fromJoinIndex)` and the main-thread poll performs the clear before handling, so
  all frontend native state writes stay on the main thread. Snapshot deserialization/application itself was
  already main-thread (`pollAndHandleFromOwnerRecvBuffer`/`pollAndHandleUdpRecvBuffer` in `Update`).
  `sweepSuspectedDisconnectingPeers()` runs after those polls in `Update`, so queued inbound evidence clears
  suspicion before a timeout can promote it.
- Treating a snapshot as one reusable scratch array or returning it from both sender and handler:
  `SnapshotBufferPool` slots move producer → `ownerSignalSend`/`send` → self-loopback queue → main handler (or
  receiver → main queue → handler) with one owner at a time; the sender must not return after enqueuing the
  self-loopback, and the handler returns the slot in `finally` only after the native read (downsync also after the
  C# `MergeFrom`). Teardown must drain and return (`ResetP2PSession`, receiver/sender `finally`, and
  `cleanupNetworkSessionsReentrantSafe` after the task wait) so a late self-loopback cannot survive into the next
  battle. `BufferedSnapshot.BytesCnt` is authoritative for snapshot and sender queue items; never use
  `byte[].Length` as the payload length. `Return` ignores non-slot arrays (small lobby-chat copies, probes,
  the peer hole-puncher, and oversized fallbacks).
- Putting a per-peer reason probe back on the healthy sweep/send path: `sweepSuspectedDisconnectingPeers`
  first checks the lock-free `GetUnavailablePeerJoinIndicesCount()` and only calls
  `GetSettledPeerJoinIndicesCount()` when the mask is nonzero; each send loop captures one
  `PeerInactiveSnapshot` per message (`UnavailableCount`, then `IsTransportDisconnected` per recipient)
  instead of reading the native battle handle. This boundary is deliberate: `cleanupNetworkSessionsReentrantSafe`
  waits only 3 s and can then call `APP_DestroyBattle`, so a background native read is a teardown
  use-after-free. Do not replace it with deferred battle destruction alone: old loops also touch singleton
  member arrays/queues and Jolt shutdown must wait for every old battle, so that route needs a Jolt
  lifecycle epoch/refcount plus per-session task isolation. Keep snapshot refresh/reset coverage in step
  with any new native transition or reset, or the background send gate will go stale. Refresh happens
  immediately after the native write, so a background loop can observe the pre-transition state for at
  most one message.
- Ordering the stale-session close before the native transition: that would let a concurrent recovery be
  overwritten by the late write. `ClosePeerSessionIfStillInactive` re-probes after the transition and skips
  closing if inbound traffic already cleared the reason. A recovery landing between that probe and
  `CloseSessionWithUser` can still close a live session, but the final state is active with sends enabled,
  so `AutoRestartBrokenSession` rebuilds it (transient, not a permanent inactive state).
- Sending an owner reference snapshot over `SteamMatchmaking.SendLobbyChatMsg` (the documented 4 KiB limit). The
  earlier lobby-chat chunking/framing/reassembly layer was removed: it introduced retry-storm scheduling and
  partial-transfer memory bugs. Keep reference snapshots on `ownerSignalSend`; only the small `prepareSignal` uses
  lobby chat.
- Assuming the rejoin branch always has a live `p2pSessionTask`: `startP2PSessionTaskIfNotYet` disposes a
  completed/faulted/canceled task and starts a new one, and the rejoin branch calls it. Do not re-add a
  lobby-chat chunked `RejoinRefRdf` fallback; keep the task alive and `ownerSignalSend` as the transport.
  Any P2P loop's unexpected exception now cancels the session token so the remaining loops exit and the
  task completes instead of hanging with one dead loop.
- Scheduling owner reference retries from `lastSentRefRdfIdAsOwner` or per-FixedUpdate: use
  `lastRefBroadcastAttemptAtTimerRdfIdAsOwner` for the initial/periodic gates and advance it on every producer
  attempt, including failure. A failed producer must wait a full `REF_RDF_ID_INTERVAL_RDF_CNT`, not enqueue or
  retry each FixedUpdate.
- Clearing the C# suspicion set in `ResetP2PSession`/`onLobbyEntered` without calling
  `ClearAllPeerInactive` -> `APP_ClearAllPeerInactive`: a mid-battle rejoin uses `FRONTEND_DirectSnatch`, not
  `ResetStartRdf`, so the native mask and reasons would keep a previously-inactive peer inactive while C#
  says available.
- Throttling `trySendResyncRetransmit` on the frozen `csharpTimerRdfId`; use real time and
  `RESYNC_RETRANSMIT_INTERVAL_RDF` (32 rdf ≈ 533 ms). If `retransmit(sent=…)` stays at 1 across a
  brake, this regressed.
- Entering `startFrozenGracePeriod` on the timer-gap path, or leaving `inFrozenGracePeriod` able to
  clear the flag — any one of those silently turns the hard brake back into the 90-step brake.
- Not zeroing `frozenRdfCount`/`frozenGracingRdfCnt` while braked: the legacy grace machinery then
  cancels the brake after 1.5 s.
- Changing the replay window (`RESYNC_BRAKE_MAX_RDF >> InputScaleFramesRuntime`, 600 ifd at the
  runtime scale) below the 20 s valve: a bigger skew can then never be replayed.
- Expecting `GIVING UP` to be recoverable in-band: once the Lobby owner has broadcast those frames as
  authoritative DaRegular,
  the ahead peer's real inputs can no longer be applied (`if (ifdId <= lcacIfdId) continue;`), so the
  states truly diverge — manual rejoin only.
- Keying peer liveness on received bytes: `send()` loops our own UPSYNC back into
  `localUpsyncSnapshotBytesBuffer`, so that signal counts our own retransmits. Use the
  `newUdpLcacIfdId` acknowledgement instead.

## Rejected alternatives (with the reason)

- **Key the brake on the Lobby owner's `refRdfId`.** 5 s cadence, needs age extrapolation to avoid
  over-braking on a stale sample, and `RefRdfId` may be absent/`TerminatingRenderFrameId`.
- **Fast-forward the host by calling `FRONTEND_Step` N times per `FixedUpdate`.** Works and is also
  C#-only, but it is a deliberate teleport/rollback burst (the `useFreezingLockStep` comment warns
  about exactly that) and requires extracting `FixedUpdate`'s per-step body into a method.
- **Any C++ change.** `DirectSnatch` refusing to move backwards and the refRdf gate are properties of
  the shared engine; the offset closes by the host advancing, so nothing in C++ has to move.

## Cross-repo file map

Paths below are relative to the exported JoltDLLMU checkout; only files synced there are listed.

The source of truth is `frontend6/Assets/Scripts/` in this MonsterInsight checkout, NOT the exported copies:
`SteamP2PCodeSnippets/*` are hand-synced snapshots for the public JoltDLLMU repo, so an API change here (e.g. the
`AttemptToRejoinBattle` bool->enum return or the `OnRejoinFailed()` signature) compiles against this checkout's callers
but must be re-synced to the snippets on publish. Also note `SteamOnlineMapController` and `OnlineMapController` are
SIBLINGS (both derive from `AbstractJoltMapController`): `OnlineMapController.onWsSessionClosed` is the WS/jtbattlesrv
path and its `FRONTEND_AWAITING_AUTO_REJOIN` is never set in the Steam P2P controller, so Steam-side code that includes
that state in `IsInRejoinState` does so only for symmetry and can never actually observe it.

| Role | Exported path |
|---|---|
| The whole P2P fix (exported copies) | `SteamP2PCodeSnippets/SteamOnlineMapController.cs` and `SteamP2PCodeSnippets/SteamP2PSessionManager.cs` |
| Steam brake predicate | `SteamP2PCodeSnippets/SteamNetworkDoctor.cs` (`IsTooFast`, `ifdIdLag`) |
| Transport, owner-only DOWNSYNC filter, peer-inactive helpers | `SteamP2PCodeSnippets/SteamP2PSessionManager.cs` |
| Lockstep engine + peer-inactive state | `JoltBindings/joltc/FrontendBattle.cpp/.h`, `JoltBindings/joltc/BaseBattle.cpp/.h`, `JoltBindings/joltc/joltc_api.cpp/.h` |
| C# reason table / inactive-state decode | `JoltBindings/JoltCSharpBindings.cs` (`PeerInactiveReason`, `PeerInactiveState`) |
| Primitive constants (`BATTLE_DYNAMICS_FPS=60`; runtime `InputScaleFrames=1` via `SteamP2PCodeSnippets/JtsharedOverrides/PbPrimitivesOverride.cs`, source constant is 2) | `JoltBindings/Overridables/PbPrimitives.cs` |
