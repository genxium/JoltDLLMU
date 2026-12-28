# Reflecting Pool wish timing and close-ack latch

Two related pieces:

1. `ReflectingPoolInputTiming.ResolveAppliedRdfId` maps the timer read before a step to the first rendered
   RDF whose step consumes the command encoded at that timer.
2. `ReflectingPoolCloseAckPolicy` uses that target to keep the wish card suppressed until the command is
   expected to apply, then retries if the window is still open.

The timing formula is subtle because the runtime overrides `InputScaleFrames` to 1 while
`InputDelayFrames` stays 2. A common proposed change is to replace the first shift with
`(preStepTimerRdfId + inputDelayFrames) >> inputScaleFrames`; that is the **delayed** IFD consumed by the
current step, not the IFD the new command enters, and is ~2 RDF late at runtime values. Do not make that
change.

## Code map (search tokens, not line numbers)

| File / token | Role |
|---|---|
| `frontend6/Assets/Scripts/ReflectingPoolInputTiming.cs`: `ResolveAppliedRdfId` | maps pre-step timer + delay + scale to the applied RDF |
| same file: `ReflectingPoolCloseAckPolicy.ShouldHold` / `ShouldRetry` / `MatchesWindow` | latch hold, bounded retry and same-trigger-window checks |
| `frontend6/Assets/Scripts/BattleInputManager.cs`: `GetEncodedInput(preStepTimerRdfId)`, `takePendingShopCommandBits`, `QueueReflectingPoolChoice`/`QueueReflectingPoolCancel`, `ReflectingPoolCommandTargetRdfId` | consumes queued wish bits exactly once and records the target RDF |
| `frontend6/Assets/Scripts/Abstract/AbstractJoltMapController.cs`: `isReflectingPoolCloseAckPending`, `armReflectingPoolCloseAck`, `onAppliedRdf`, `useArenaReflectingPoolRehearsal` | holds/releases the card and retries into the captured trigger window |
| `OnlineMapController.cs` / `SteamOnlineMapController.cs`: `useArenaReflectingPoolRehearsal => true` | enables the arena rehearsal path (Story has its own paused wallet flow) |
| `JoltDLLMU/JoltBindings/joltc/BaseBattle.h`: `ConvertToGeneratingIfdId`, `ConvertToDelayedInputFrameId`, `ConvertToFirstUsedRenderFrameId` | native conversions the helper mirrors |
| `JoltDLLMU/JoltBindings/joltc/FrontendBattle.cpp`: `UpsertSelfCmd` (writes generating IFD), `Step` (consumes delayed IFD, produces RDF +1) | native timing source of truth |
| `frontend6/Assets/Tests/EditMode/AttackInputBufferTests.cs`: `ReflectingPoolInput_ResolvesToTheRdfWhoseStepConsumesTheEncodedIfd`, `ReflectingPoolLatch_HoldsAcrossTheInputDelayWindowAndReleasesAtTheTargetRdf` | reflection-invoked regression coverage |
| `frontend6/Assets/Scripts/JtsharedOverrides/PbPrimitivesOverride.cs` | runtime `InputScaleFrames = 1`; `InputDelayFrames` stays 2 from `PbPrimitives` |

## Native timing and the applied RDF

At pre-step timer `T` the controller calls `GetEncodedInput(T)` and then
`FRONTEND_UpsertSelfCmd_With_Ifd_Output`; native `UpsertSelfCmd` writes the command into the
**generating** IFD:

```
g = ConvertToGeneratingIfdId(T) = T >> inputScaleFrames
```

The following `Step` at timer `t` consumes the **delayed** IFD
`ConvertToDelayedInputFrameId(t) = (t - inputDelayFrames) >> inputScaleFrames` and produces RDF `t + 1`.
IFD `g` is therefore first consumed at

```
t_first = max(T, (g << inputScaleFrames) + inputDelayFrames)
applied Rdf = t_first + 1
```

which is exactly what `ResolveAppliedRdfId` returns for `g > 0`. For `generatingIfdId == 0`, the first
delayed IFD clamps to 0, so the upcoming step at `T` always consumes it (whether `T < delay` or `T` is
inside IFD 0's unclamped window) and the helper returns `T + 1`. The generic formula would give
`delay + 1 > T + 1` in the clamped region (e.g. `T = 0`, `delay = 2` gives 3 instead of 1), which is why
the early return exists.

Runtime example (`inputDelayFrames = 2`, `inputScaleFrames = 1`):

| pre-step timer T | generating IFD `T >> 1` | first consuming timer | first rendered RDF |
|---|---|---|---|
| 10 or 11 | 5 | `(5 << 1) + 2 = 12` | 13 |
| 12 or 13 | 6 | `(6 << 1) + 2 = 14` | 15 |

The tempting `(T + inputDelayFrames) >> inputScaleFrames` gives IFD 6 for `T = 10`. IFD 6 is the IFD
consumed at timer 14 (first rendered RDF 15), not the IFD the command was written into (IFD 5, first
rendered RDF 13). The current step at timer 10 consumes IFD 4 (`(10 - 2) >> 1`). Using the tempting
formula as the target would be 2 RDF late: it holds the latch two extra frames and delays the retry
decision when a command was dropped and the window is still open. It does not turn the current helper
into an early target.

Watch the off-by-one naming trap: `ConvertToFirstUsedRenderFrameId(g) = (g << scale) + delay` returns the
**timer** at which IFD `g` is first consumed, not the produced RDF id (add 1 for that). With runtime
`delay = 2`, `scale = 1`, that timer (12 for IFD 5) is also not the generating timer for IFD 5: timers 10/11
generate IFD 5, while timer 12 generates IFD 6. Do not invert the generating/delayed relation from
`ConvertToFirstUsedRenderFrameId`.

`preStepTimerRdfId` is the native `timerRdfId` fetched immediately before `UpsertSelfCmd`/`Step` (via
`FRONTEND_GetRdfAndIfdIds`), not the `csharpTimerRdfId` after the step and not a delayed IFD id.

## Close-ack latch

- `armReflectingPoolCloseAck` is called at submission (choice or cancel), capturing the open trigger id
  and the purchased option; it does not wait for the 1 s close tween.
- `isReflectingPoolCloseAckPending(rdf)` runs in `onAppliedRdf`:
  - hold while the same trigger window is open and the command is still pending, or the applied RDF id is
    below `ReflectingPoolCommandTargetRdfId`;
  - once the target is reached with the same window still open, retry the captured choice/cancel while
    retries remain (and then release);
  - a different trigger id (for example a second shrine opened during the tween) does not match; release
    and let the card re-derive rather than auto-submitting the old choice into the new window;
  - zero input never arms the latch and is a native no-op, so it cannot dismiss an already-open card.
- `resetReflectingPoolTransientState` (called at battle start and stop) clears the latch/retry state and
  calls `iptmgr.ClearReflectingPoolCommand()`, which also resets the target RDF; after either boundary no
  applied RenderFrame is guaranteed to arrive, so the latch cannot rely on `onAppliedRdf` to release it.

## Logs and verification

- Normal choice close: `[ReflectingPool] arena choice queued: <name> (free rehearsal)` then
  `[ReflectingPool] purchase close tween start/done`. A healthy run must **not** log
  `[ReflectingPool] close command not visible at target rdfId=...; retrying (...)`; that warning means the
  applied RDF reached the target while the same trigger window was still open. It appears for real
  owner-snapshot overwrites, not for every choice. Systematic retries for every choice/cancel point at a
  target RDF that is too **early** (for example using `ConvertToFirstUsedRenderFrameId(g)` directly, which
  gives 12 instead of the produced RDF 13 for `T = 10`). The delayed-IFD alternative is too **late** (15
  instead of 13): it holds the latch two extra frames and delays the retry when a command was actually
  dropped; it does not retry early.
- The `[ReflectingPool]` window-close evidence is the trigger state in the RDF, not the UI panel close: the
  panel's 1 s tween runs independently of the applied RDF.
- EditMode coverage in `AttackInputBufferTests.cs` (reflection, because the test asmdef does not reference
  Assembly-CSharp) asserts: `(10, 2, 1) -> 13`, `(11, 2, 1) -> 13`, `(2, 2, 1) -> 5`, `(1, 2, 1) -> 2`,
  `(0, 2, 1) -> 1`, `(10, 0, 1) -> 11`, `(10, 2, 0) -> 13`, `(-1, 2, 1) -> -1`.
- Runtime log cross-check: the rejoin line at `csharpTimerRdfId=1062` reports `toGenIfdId=531` and
  `localRequiredIfdId=530`, i.e. `1062 >> 1` and `(1062 - 2) >> 1`, confirming the runtime delay/scale used
  above. The 2026-12-31 arena logs also show three completed choice closes (p1 two, p2 one) with no
  `close command not visible` retry warnings.

## Pitfalls

- Treating the one-shot `pendingShopCommandBits` drain as a rollback hazard: `GetEncodedInput` is called once per
  **forward** `timerRdfId` in the networked FixedUpdate path (OnlineMapController/SteamOnlineMapController), and its
  result goes straight into the generating IFD. `FrontendBattle::ChaseRolledBackRdfs` and `regulateCmdBeforeRender`
  replay natively from the already-encoded `ifdBuffer`; `handleIncorrectlyRenderedPrediction` rewinds only
  `chaserRdfId`, never `timerRdfId`; `OnDownsyncSnapshotReceived` only drags the timer forward. A replayed rdf is
  therefore never re-encoded and a second read returning 0 cannot desync. `preStepTimerRdfId` only computes the
  local close-ack target RDF, not simulation state. A command dropped because an owner snapshot already
  TCP-confirmed the IFD is intentionally discarded by `getOrPrefabInputFrameDownsync` and re-queued by the close-ack
  policy.
- The rejected alternative `(preStepTimerRdfId + inputDelayFrames) >> inputScaleFrames` is not an early
  correction: it computes the IFD consumed later and would target ~2 RDF late at runtime delay 2 /
  scale 1. Leave the generating IFD shift and add the delayed consumption window as
  `(generatingIfdId << scale) + delay`, then `+1` for the rendered RDF id.
- Using `ConvertToFirstUsedRenderFrameId(g)` directly as the applied RDF id, or as the generating timer
  under runtime constants, is off by one or more frames; see the naming trap above.
- Treating `ConvertToDelayedInputFrameId(preStepTimerRdfId)` as the IFD holding the newly encoded command.
  It is the IFD the current step consumes; the command went into `preStepTimerRdfId >> scale`.
- Disabling `useArenaReflectingPoolRehearsal` to silence retries is not a fix; the arena rehearsal path
  is expected to be enabled in `OnlineMapController` and `SteamOnlineMapController`. Story has its own
  paused close flow and overrides `onAppliedRdf`.
- Basing the latch only on the queued-command interval misses the delayed-input interval after encoding;
  both must be held. Do not release just because `pendingShopCommandBits` became zero.
- Putting the target RDF computation in the controller/UI instead of `BattleInputManager`; `GetEncodedInput`
  is the single place that drains the bits and knows the pre-step timer.
- Forgetting that `ReflectingPoolCloseAckPolicy.MatchesWindow` requires a valid captured trigger id
  (`>= 0`); `-1` (no trigger) never matches, preventing retries into a closed/missing window.
