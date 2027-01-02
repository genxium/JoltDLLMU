---
name: jolt-dllmu
description: >-
  Use when planning or modifying JoltDLLMU core game logic or its Steam P2P netcode layer. C++ side:
  BaseBattle.cpp/.h and derived battle classes, rollback-compatible dynamics, Jolt job-system barriers in
  BaseBattle::CalcSingleStep, order-insensitive collision handling, atomic-counter indexing, the
  batchPutIntoPhySysFromCache / batchNonContactConstraintsSetupFromCache / batchRemoveFromPhySysAndCache cycle
  plus Clear() reuse, protobuf preallocation rules, and CppTests builds. Also covers the C#-side Steam P2P
  battle-clock skew/resync brake, native peer-inactive reason state, owner reference-snapshot delivery, and
  rejoin lifecycle in SteamOnlineMapController and SteamP2PSessionManager, plus the arena Reflecting Pool wish
  command timing and close-ack latch (ReflectingPoolInputTiming, ReflectingPoolCloseAckPolicy,
  BattleInputManager.GetEncodedInput/takePendingShopCommandBits). Battle objects are reused across matches, so
  any member reset by neither ResetStartRdf nor Clear() leaks into the next battle (the inactiveJoinMask
  precedent).
whenToUse: >-
  Before planning or making any change to JoltDLLMU C++ game logic — especially BaseBattle.cpp,
  threading/barrier structure, collision handling, anything that spawns bullets/NPCs/pickables/traps/triggers
  into a RenderFrame, the batch cache cycle, Clear(), or per-battle fields and ResetStartRdf/Clear() reset
  coverage — and before touching SteamOnlineMapController's timer/resync/peer-availability state, RejoinRefRdf
  or ownerSignalSend reference broadcasts, or SteamP2PSessionManager's suspected-disconnecting records, native
  peer-inactive reason transitions, ClearAllPeerInactive, and rejoin/session paths. Also use before editing
  ReflectingPoolInputTiming.cs, BattleInputManager.takePendingShopCommandBits,
  AbstractJoltMapController.isReflectingPoolCloseAckPending/armReflectingPoolCloseAck, or
  useArenaReflectingPoolRehearsal; when a wish choice/cancel appears 2 RDF early/late, reopens the card, or logs
  "close command not visible at target rdfId"; or when a proposed change would replace the generating-IFD shift
  with (preStepTimerRdfId + inputDelayFrames) >> inputScaleFrames.
---

# JoltDLLMU core game logic (BaseBattle)

Rollback-netcode-compatible game dynamics. Most C++ core logic lives in
`JoltDLLMU/JoltBindings/joltc/BaseBattle.cpp` and its header
`JoltDLLMU/JoltBindings/joltc/BaseBattle.h`, with derived classes
`FrontendBattle.cpp` / `BackendBattle.cpp` in the same directory.

The Steam P2P layer — battle-clock skew/resync, peer availability, owner reference-snapshot delivery
and rejoin — is documented in the "Steam P2P battle-clock skew, resync, and peer availability" section
below. Its C# logic lives in `SteamOnlineMapController.cs` and `SteamP2PSessionManager.cs`; the
peer-inactive storage/API is in `BaseBattle.h`/`joltc_api.h`, with the C# reason table in
`JoltCSharpBindings.cs`.

## Hard constraints (do not violate)

0. These are **rollback-netcode-compatible game dynamics**. Every change must
   remain deterministic and replayable across simulation passes.

1. **Thread synchronization** is done by Jolt job-system barriers in
   `BaseBattle::CalcSingleStep`. Structure the step as:
   `prePhysicsUpdateMTBarrier` -> `phySys->Update(...)` ->
   `postPhysicsUpdateMTBarrier1` -> `postPhysicsUpdateMTBarrier2`, each with
   matching `CreateBarrier` / `WaitForJobs` / `DestroyBarrier`.

2. There are many **order-insensitive collision handling** operations inside
   those jobs, protected by the barriers. Do not make job results depend on
   traversal order.

3. **Atomic counters** index into collection-typed helper classes/structs to
   guarantee thread safety. Follow the same pattern for any new shared
   collection (e.g. `inactiveJoinMask`, `transientOffenderUdToSuperAtkGaugeInc`
   which is `ReusableHashMap<uint64_t, BattleAtomicInt>`).

4. Per frame, prepare/re-provision rollback-compatible states via
   `BaseBattle::batchPutIntoPhySysFromCache` and
   `BaseBattle::batchNonContactConstraintsSetupFromCache`, then clear them via
   `BaseBattle::batchRemoveFromPhySysAndCache`. These three are the cache
   lifecycle; any new cached collider/constraint type must follow it.

5. After a battle stops, `BaseBattle::Clear()` prepares the battle for reuse —
   it guarantees body indexing in the underlying Jolt engine is reset (the
   "free list" Jolt uses to quickly allocate/reuse memory blocks) and that the
   `BaseBattle` cache fields are reset.

6. Build/test uses the project scripts; do **not** invoke `protoc` or `cmake`
   yourself. See "Build & test" below.

7. **Never call protobuf `add_xxx()` on a `RenderFrame` top-level array from
   code reachable by the parallel jobs of `CalcSingleStep`.** A repeated field
   keeps its length in a plain (non-atomic) counter and grows by reallocating
   its element array, so concurrent `add_*()` corrupts the field — this is the
   real crash (`Check failed: index < current_size_`) that two simultaneous
   NPC pickable drops produced. Spawn into a preallocated slot instead:

   ```cpp
   auto slotIdx = mNextRdfXxxCount.fetch_add(1, std::memory_order_relaxed);
   if (slotIdx >= globalPrimitiveConsts-><xxx>_prealloc_capacity()) { --mNextRdfXxxCount; return ...; }
   Xxx* slot = mutablePreallocatedSlot(nextRdf->mutable_xxx(), slotIdx); // BaseBattle.h helper
   if (nullptr == slot) { --mNextRdfXxxCount; return ...; }
   ```

   Two granular categories (do not conflate them):

   **7a. `RenderFrame` top-level arrays (`players`, `npcs`, `bullets`,
   `pickables`, `dynamic_traps`, `triggers`): no per-rdf `add_xxx()` at all.**
   The ring frames are preallocated at creation — `BaseBattle::ArenaAllocRdf`
   adds every top-level array at its `*_prealloc_*_capacity()` (and provisions
   the per-character/trap nested slot contents), and `preallocateRdfArrays`
   adds the room-capacity `players` and the start rdf's `triggers`/`dynamic_traps`
   at `ResetStartRdf`/`CalcSingleStep` (their sizes are the start rdf's counts,
   known only after it is parsed; the level's trigger/trap counts are level data,
   so the ring frames follow the start rdf rather than the fixed capacity floor).
   The factories mirror `ArenaAllocRdf`: `TestHelper::NewPreallocatedRdf` calls it
   directly, the C# `JoltCSharpBindings.NewPreallocatedRdf` duplicates its slot
   layout (including `dynamic_traps`/`triggers`), and the C# level parse
   overwrites the map-placed trigger/trap slots in place (like the pickables),
   appending only when the parse exceeds the preallocated capacity. Frames
   are arena-allocated and persist across battles (`Clear()` does not free
   them), so this is a one-time cost per ring slot. `CopyRdf` then copies by the
   count bookkeeper with plain `to->mutable_xxx(i)` over `from->xxx_count()`,
   with no grow loops and no `i < to->size() ? mutable : add` ternary; if
   `from->xxx_count() > to->xxx_size()` it calls
   `reportPreallocationOverflow("<What>")` and clamps the loop. Overflow at a
   spawn capacity branch also calls `reportPreallocationOverflow("<What>")`.
   Its `ostringstream`, `Debug::Log`, and `JPH_ASSERT(false, ...)` are all under
   `#ifndef NDEBUG`, so Release builds drop or clamp the spawn silently; keep it
   that way rather than reintroducing unconditional diagnostic logging. Every
   new top-level array needs: a factory preallocation (`NewPreallocatedRdf` for
   the start rdf, plus `ArenaAllocRdf` for the ring frames), the spawner using
   `mutablePreallocatedSlot`, the overflow report in the spawner and in
   `CopyRdf`, and its `*_prealloc_*_capacity()` constant.

   **7b. Arrays directly under `PlayerCharacterDownsync` /
   `NpcCharacterDownsync` / `CharacterDownsync` (`buff_list`, `debuff_list`,
   `inventory_slots`, `bullet_immune_records`, `kinematic_knobs`) and
   `Trap.bullet_immune_records`: per-rdf `add_xxx()` is ALLOWED.** One Jolt job
   owns one character/trap for the rdf (quasi-exclusive access), so the nested
   growth patterns must stay: the `i < to->xxx_size() ? mutable : add_xxx()`
   ternaries in `CopyChd`/`CopyTrap`, `FillInventoryFromConfig`'s
   `while (inventory_slots_size() < effSlotCnt) add_inventory_slots()`,
   `grantAdhocSkillToInventory`'s `while ... <= slotArrIdx`, the immune-record
   appends in the character/trap hit handlers, and
   `ensureKinematicKnobCapacity`'s `add_kinematic_knobs` loop. Even a debuff
   applied by a bullet is applied inside the victim's own character job. This
   rests on one invariant: while the jobs run, a character's / trap's nested
   arrays are written only by that character's / trap's own job (or by the
   single-threaded phases — `CopyRdf`/`CopyChd` at step start, `leftShiftDead*`
   in the tail, `ResetStartRdf`). Cross-entity effects already go through the
   atomic handoff maps (`transientOffenderUdToSuperAtkGaugeInc`, ...) and are
   applied to the owner's `chd` by the owner's own job. If a new feature makes
   another entity's job write some character's nested array, route it through
   such an atomic handoff first — do not add a lock or promote the nested field
   to a frame-level array. The `default_per_character_*_capacity()` constants
   are snapshot provisioning sizes, not runtime caps (`DefaultPerCharacterBuffCapacity
   = 1`, `DefaultPerCharacterDebuffCapacity = 1`,
   `DefaultPerCharacterInventoryCapacity = 1`); never size the character
   provisioning to them and then remove the nested growth — that leaves the
   arrays too small and crashes `CopyChd` on `mutable_xxx(0)` (the TestCase42
   rdf-49 failure after the first no-growth attempt).

8. **Tear a battle down with `theAllocator->Reset()` BEFORE `reusedBattle->Clear()`,
   never the other way round, and never `Clear()` alone at a phase boundary.**
   This is not style. With the Windows **static** protobuf arena (no Abseil DLL,
   i.e. `USE_STATIC_PB=true`, `/MT`), calling the arena's `Reset()` *after*
   `Clear()` corrupts the heap after roughly 20 occurrences and the run aborts
   with `__acrt_first_block == header` (`ucrt/debug_heap.cpp:996`) in whichever
   test happens to be running — the victim moves between runs (60, 67, 69) and
   each test still passes on its own, which is what made this look like a
   mystery flake for so long. Applies to every `runTestCaseXxx(...)` and to any
   helper that drives its own scenario. Multi-phase tests do the pair at *every*
   phase boundary (`runTestCase6:8569`, `11:9049`, `18:9663`, `23:10084`), not
   once per test. The rule is stated in `main`'s warning comment in
   `CppTests/Frontend/Test.cpp`; measured proof: tests 52, 58/59's scenario
   helper, 67 and 68 violated it, and normalising exactly those four sites turned
   a full-suite abort at `TestCase60` into 72/72 passing.
   The order rule alone does not make caller-arena protobuf messages safe across
   the DLL boundary with static protobuf/Abseil/CRT: generated `CopyFrom` and
   destructor code in `joltc.dll` allocates through the DLL heap, while the test
   exe's `Arena::Reset()` frees through its own CRT heap. Keep `joltc_api.h` on
   serialized bytes, scalars and opaque handles; in C++ tests keep messages such
   as TestCase80's `DownsyncSnapshot` off the test arena (`DownsyncSnapshot
   snapshot;`) rather than creating them with the caller's `Arena`.
9. **No heap-owning field (`string`/`bytes`/message) on a per-rdf message.** Every
   `RenderFrame` child and every `CharacterDownsync` child (`InventorySlot`,
   `atk1_magazine`, `super_atk_gauge`, ...) is copied field by field on **every** rdf by
   `CopyChd`, then serialized again on every rdf on the wire. A string there costs a copy
   per character per frame and voids the "all primitive types, no alloc" promise that the
   `CopyFrom`/`MergeFrom` comments rely on, and the retyping is invisible in review
   because the copy site is one generic line. Keep snapshot fields scalar (an id or an
   index) and resolve text on the read side: `InventorySlot.badge_name` was removed for
   this reason and the badge now comes from `InventorySlotConfig.badge_name` through
   `APP_ResolveInventorySlotShape`. Strings are fine in `*Config` messages, `WsReq`,
   `DownsyncSnapshot`, and anything else that is not copied per rdf.

10. **Update or remove obsolete comments** in the code you touch. Before calling
    a change done, re-read the `[WARNING]` / `[REMINDER]` / doc comments on and
    around every edited symbol: if the diff changed the invariant, counter/timing,
    ownership, or lifecycle they describe, update them to match or delete them.
    Never leave a comment describing the old behavior (e.g. `CopyStepResult`
    still claiming a removed field is synced), and don't restyle unrelated
    untouched comments (`ai-comment-markers`).

11. **Never store a per-character/per-NPC scope object on a shared vision
    reaction object.** `globalNpcReactionMap` holds one `BaseNpcReaction` per
    species, shared by all NPCs of that species and called from parallel
    `postPhysicsUpdateMTBarrier1` jobs. Keep the reaction object stateless for
    per-pass results; store them per NPC `ud` in `BaseBattle` transient state
    (e.g. `NpcVisionBulletResult` / `transientUdToNpcVisionBulletResult`,
    prepopulated in `batchPutIntoPhySysFromCache`, cleared in
    `batchRemoveFromPhySysAndCache`, `ResetStartRdf(WsReq*)`, and `Clear()`).
    Do not substitute thread-local storage or add locks/atomics just to mask the
    shared-object scope: the scope belongs to the NPC, not the job thread.

## File map

| Purpose | Path |
|---|---|
| Core logic (most changes) | `JoltDLLMU/JoltBindings/joltc/BaseBattle.cpp` |
| Core header | `JoltDLLMU/JoltBindings/joltc/BaseBattle.h` |
| Frontend battle | `JoltDLLMU/JoltBindings/joltc/FrontendBattle.cpp` |
| Backend battle | `JoltDLLMU/JoltBindings/joltc/BackendBattle.cpp` |
| Collision filter base | `JoltDLLMU/JoltBindings/joltc/BaseBattleCollisionFilter.h` |
| Clean script | `JoltDLLMU/clean_all_build_install.sh` |
| Build+install script | `JoltDLLMU/build_and_install_all.sh` |
| Tests | `JoltDLLMU/JoltBindings/CppTests/` (built binaries: `JoltBindings/cmakeout/win64/<Debug\|Release>/FrontendTest.exe`, `BackendTest.exe`, `RingBufferMtTest.exe`) |

## Code map (line refs are snapshots — re-verify with grep before editing)

In `BaseBattle.cpp`:

| Function | Approx line |
|---|---|
| `updateChColliderBeforePhysicsUpdate_ThreadSafe` | ~709 |
| `CalcSingleStep` | ~768 |
| `Clear()` | ~1911 |
| `batchPutIntoPhySysFromCache` | ~4269 |
| `batchNonContactConstraintsSetupFromCache` | ~4629 (has its own `nonContactConstraintSetupMTBarrier`) |
| `batchRemoveFromPhySysAndCache` | ~4982 |

Barrier landmarks inside `CalcSingleStep`: `prePhysicsUpdateMTBarrier` ~834,
`phySys->Update(...)` ~1110, `postPhysicsUpdateMTBarrier1` ~1113,
`postPhysicsUpdateMTBarrier2` ~1317.

To re-locate cheaply:
`grep -nE "BaseBattle::(CalcSingleStep|Clear|batchPutIntoPhySysFromCache|batchNonContactConstraintsSetupFromCache|batchRemoveFromPhySysAndCache)" BaseBattle.cpp`

## Build & test

1. Clean: `./clean_all_build_install.sh`
2. Build+install: `./build_and_install_all.sh Debug --with-tests` (use `Release`
   only when explicitly asked). Since commit `2d485a17` tests are **not built by
   default**: without `--with-tests`, `build_and_install_joltc.sh` sets
   `WITH_TESTS=0` and runs `cmake --build ... --target joltc` only.
   `--with-tests` must come **after** the build type and builds `BackendTest`,
   `FrontendTest` and `RingBufferMtTest` into
   `JoltBindings/cmakeout/win64/<Debug|Release>/`.
3. `cmakeout/win64/Debug/` may be absent until a Debug `--with-tests` build is
   run (a clean or a Release-only configure leaves it empty/absent). Redirecting
   to `build_and_install_joltc.sh Debug win64 --with-tests` skips the host C#
   stage but still installs the Debug DLL to `UnityPackageOutput`.
4. **Post-build install caveat:** every build script run copies the freshly
   built `joltc.dll` / `joltc.lib` into
   `UnityPackageOutput/Runtime/Plugins/`, including Debug builds (Debug DLL
   ~19 MB vs Release ~4.5 MB; `cmakeout/win64/configure.stamp` records the last
   configured type). After a Debug build/test pass, re-run
   `./build_and_install_all.sh Release` (optionally `--with-tests`) so the
   tracked Unity DLL stays Release; confirm with a hash comparison against
   `JoltBindings/cmakeout/win64/Release/joltc.dll`.
5. Run tests directly from their output folder (they read `PrimitiveConsts.pb`
   and `ConfigConsts.pb` from beside the exe):
- `JoltBindings/cmakeout/win64/<Debug|Release>/FrontendTest.exe` (major
  suite; Release currently runs 103 TestCases (0..102) + LeakDetection in ~5 s)
   - `.../BackendTest.exe`, `.../RingBufferMtTest.exe`
   - Debug keeps `JPH_ASSERT` live and exits with `0x80000003` on a tripped
     assert. Resolve the crash dump with
     `llvm-symbolizer.exe --obj=<exe> 0x<preferred-base+rva>` (or the PDB) to
     get the source line. As of 12-28 HEAD, Debug `FrontendTest` aborts at the
     end-of-test assert in `runTestCase14` (`Test.cpp`: `0 != p2BlownUpByChargedCannonRdfId`)
     while Release passes 91/91; do not mistake that pre-existing gameplay
     state assert for a regression in an unrelated Jolt change.

## Ground reattachment subshape ID (`JPH::CompoundShape::GetMaterial` crash)

Symptom (Release playtest, 2026-12-28): `0xC0000005` in `joltc.dll`, minidump
reports a read at `0xFFFFFFFFFFFFFFFF`; native stack
`JPH::CompoundShape::GetMaterial` <- `JPH::BodyInterface::GetMaterial` <-
`BaseBattle::stepSingleChdState` <- `BaseBattle::CalcSingleStep` <-
`FrontendBattle::Step`. The player was falling onto a slope in `OfflineMapScene`
and transitioned `InAirIdle2ByJump -> Walking` just before the crash.

- **Cause:** the `(walkingUpSlope || walkingDownSlope) && isFreeForGroundReattachment(...)`
  fallback in `stepSingleChdState` reassigns `newGroundBodyID` from
  `currChd.ground_ud()` (the `transientUdToBodyID` / `staticColliderUdToBodyID`
  lookup) but still passed this rdf's `collector.mGroundBodySubShapeID` to
  `SetGroundBodyID` and `GetMaterial`. A fresh collector has
  `mGroundBodySubShapeID == SubShapeID()` (`cEmpty == 0xFFFFFFFF`) when it
  accepted no ground hit, or the id belongs to a different body.
  Jolt's `CompoundShape::GetMaterial` only `JPH_ASSERT`s
  `idx < mSubShapes.size()` (compiled out in Release) and indexes
  `mSubShapes[idx].mShape`, so the stale id is an out-of-bounds pointer
  dereference. The same pattern exists in `JoltDLLMU v0.2.1` (latent,
  data-dependent: needs the saved ground body to be a `CompoundShape` whose
  subshape layout makes the decoded index out of range).
- **Fix (commit `1383a01f`):** carry a local `newGroundBodySubShapeID` beside
  `newGroundBodyID`. While traversing the contact holder, capture
  `peerSubShapeID`/`peerBodyID` for records whose `udRhs == currChd.ground_ud()`
  (best up-dot, tie-break on smaller subshape id so the pick is independent of
  holder traversal order). In the reattachment branch use that captured id only
  when `prevGroundBodyID == newGroundBodyID`; otherwise mark it unknown and
  pass `PhysicsMaterial::sDefault` instead of calling `GetMaterial`. Use the
  same `newGroundBodySubShapeID` for both `SetGroundBodyID` and `GetMaterial`.
- **Traps:** do not go back to `collector.mGroundBodySubShapeID` at the
  copy-results site. `single->GetGroundSubShapeID()` cannot supply the previous
  rdf's id either: `batchRemoveFromPhySysAndCache` resets every pooled
  character collider to invalid body/empty subshape before the next rdf.
  Jolt's `mGroundBodySubShapeID` / `mGroundMaterial` are stored on the
  `JPH::Character` but never read by this simulation (`UpdateGroundState` has
  no callers), which is why defaulting the material is behaviour-preserving.

## Design notes and gotchas (from header comments)

- The three `batchXxx` functions are **single-threaded by design** and use
  `getOrCreateCachedXxx_NotThreadSafe`. The header explains why (allocator lock
  contention, non-thread-safe `push_back`/map setters, and that
  `bi->CreateBody` is at best equivalent to a preallocated vector + atomic
  counter). `biNoLock` is used there; per-body `SetGravityFactor/SetFriction/
  SetRestitution` (no QuadTree change) are the multi-threaded exception.

- `activeChColliders` removal in `batchRemoveFromPhySysAndCache` is
  **order-sensitive**: it MUST be reverse order w.r.t. the put order in
  `batchPutIntoPhySysFromCache` (players and NPCs alike), or
  `FrontendTest/runTestCase11` fails on rollback-chasing character alignment.
  The root cause is documented as UNKNOWN — don't "simplify" it away.

- Frontend input encoding is **forward-only on purpose**: `GetEncodedInput(timerRdfId)`
  drains the one-shot ReflectingPool wish bits in `BattleInputManager`, but the
  networked FixedUpdate calls it once per forward `timerRdfId`. Rollback/chase
  replays natively from `ifdBuffer` (`FrontendBattle::ChaseRolledBackRdfs`,
  `regulateCmdBeforeRender`), `handleIncorrectlyRenderedPrediction` rewinds only
  `chaserRdfId` (never `timerRdfId`), and `OnDownsyncSnapshotReceived` only drags
  the timer forward. Do not add a re-encode path for a rewound rdf; see
  [reflecting-pool-timing.md](reflecting-pool-timing.md).

- `JPH::Character` is used instead of `JPH::CharacterVirtual` deliberately:
  efficient Constraint & ContactConstraint calculation in `PhysicsSystem` with
  a `CollisionUdHolder_ThreadSafe` collector in `OnContactCommon`, then per-
  character state transitions from the collected holder.

- Shared shapes across bodies are intentionally dropped; each `JPH::Body`
  manages its own `JPH::Shape` memory via the cache approach.

- NPC vision volumes follow `aiming_q` as well as facing: both
  `BaseNpcReaction::postStepDeriveNpcVisionReaction` and the
  `BlackShooter2NpcReaction` override use `aimingQ * offenderEffQ` for the
  tapered-cylinder transform and its offset. Keep `visionDirection` facing-based
  for reaction/movement logic; only the collider follows the aim rotation.

- **Lock-change grace:** `NpcCharacterDownsync.last_lock_changed_rdf_id` is
  written by `BaseBattle` whenever `locking_on_ud` changes, and
  `BaseNpcReaction::applyLockChangeGrace` (called from both the base and
  BlackShooter2 post-step loops) holds the incumbent target for
  `LOCK_CHANGE_GRACE_RDF_CNT` (30) rdfs while it is alive. The reaction is
  skipped while an NPC turns, and the aim-oriented vision cone can otherwise
  re-target the opposite side on every half-turn. Dead/removed incumbents are
  not protected and target switching is free again after the window. Keep
  `ClearNpcChd`, `CopyNpcChd` and `AssertNearlySame` in step with the field.

- **Shared vision-reaction singleton scope check:** `globalNpcReactionMap` is
  keyed by species, not by NPC. If a reaction needs per-character scope (for
  example `visionOppoBulletUd` / `visionOppoAnyBulletUd` from one vision pass),
  never put it on `BaseNpcReaction`. Store it as per-NPC state keyed by the
  NPC's `ud` in the owning `BaseBattle` (for NPC vision results:
  `NpcVisionBulletResult` in `transientUdToNpcVisionBulletResult`, accessed
  through the `BaseBattleCollisionFilter` accessor), prepopulate/reset it in the
  single-threaded `batchPutIntoPhySysFromCache`, write only from that NPC's own
  job, and clear it in `batchRemoveFromPhySysAndCache`, `ResetStartRdf(WsReq*)`,
  and `Clear()`. A thread-local or a lock/atomic around a field on the shared
  reaction object does not fix the scope mismatch.

- **One vision-hit aggregator:** both `BaseNpcReaction::extractKeyEntitiesInVision`
  and the BlackShooter2 copy use `BaseNpcVisionHitAggregator` (BaseNpcReaction.h).
  `reportOppoBulletCandidates` is the only per-pass switch inside the class: true on
  the base path (fills `NpcVisionBulletResult.oppoBulletUd` /
  `oppoAnyBulletUd` through the `isVisionOppo*BulletCandidate` hooks; consumed by
  DemonFireSlime's LeapSlam counter), false on the BlackShooter2 path, which has no
  such outputs. Bullets are still evaluated by the `UDT_BL` branch in both passes.
  `ignoreSlipJumpablePlatforms` is set by each caller: the base virtual
  `shouldIgnoreSlipJumpablePlatformsInVision` (Acrobat1 true) vs. BlackShooter2's
  species check (`blackshooter2` only, so DefenseTower1 keeps false).

- `CharacterPartConfig` has two independent labels: `kind` (`CPK_HURTBOX` /
  `CPK_SHIELD` / `CPK_TERRAIN_ONLY`) controls collision behavior, while
  `part` (`CPART_BODY` / `CPART_HEAD` / `CPART_LEG` / `CPART_ARM`) is only the
  semantic body-part name. Do not conflate them or rename `kind` roles to body
  parts.

- **Protobuf repeated-field growth is NOT thread-safe** (`RenderFrame`
  players/npcs/bullets/pickables/dynamic_traps/triggers). `add_xxx()` mutates a
  non-atomic length counter and reallocates the element array, so two parallel
  callers corrupt it: the observed crash is
  `Check failed: index < current_size_` inside `repeated_ptr_field.h`, and it
  happened when two NPCs died in the same rdf and both spawned a pickable from
  the parallel `postPhysicsUpdateMTBarrier1` NPC jobs. The frame factory
  (`JoltCSharpBindings.NewPreallocatedRdf` and
  `TestHelper::NewPreallocatedRdf`) MUST preallocate every top-level array to
  at least its `*_prealloc_*_capacity()` constant (pickables included — they
  were the missing one that crashed); the ring frames are preallocated the same
  way in `BaseBattle::ArenaAllocRdf` (at creation) with their `players` added by
  `preallocateRdfArrays` at reset/step; the spawners then take an atomic index and
  write it with `BaseBattle::mutablePreallocatedSlot(...)` (see the
  `PREALLOCATED SLOT SPAWNING` comment in `BaseBattle.h`). Search for
  `mutablePreallocatedSlot(` to list the spawners that follow the rule
  (`addBlHitToNextFrame`, `addVfxAsBlHitToNextFrame`,
  `addNewCharacterBulletToNextFrame`, `addNewTerrainSpikeToNextFrame`,
  `addNewNpcToNextFrame`, `addNewPickableToNextFrame`,
  `addPkConsumedToNextFrame`). All `addNewXXX(nextRdf)` / VFX / bullet-hit /
  pickable spawners are called directly from parallel jobs and take disjoint
  preallocated slots via atomic count/ID counters. They are memory-safe, and
  the resulting slot order/IDs are allowed to depend on job completion order —
  "id order chaos after rollback chasing" is explicitly accepted. Do not add
  staging queues for spawner ordering. Prepared-trigger UDs likewise use
  direct atomic slot writes from the character jobs; their slot order and
  duplicate UDs are accepted to vary with job completion order.

- `add_xxx()` remains correct, and must NOT be "fixed", on the per-character /
  per-trap nested arrays (`inventory_slots`, `buff_list`, `debuff_list`,
  `bullet_immune_records`, `kinematic_knobs`) because one job owns one
  character/trap at a time. `CopyRdf` itself must not grow any `RenderFrame`
  top-level array: the ring frames are preallocated at creation (`ArenaAllocRdf`,
  plus `preallocateRdfArrays` for the room-capacity `players`), and `CopyRdf`
  copies by the count bookkeeper with plain `to->mutable_xxx(i)` over
  `from->xxx_count()`.

- Touching an `.aseprite` hit/bullet VFX (or its canvas, frames, durations,
  pivot, PPU)? Follow the `aseprite-change-recheck` skill first: the measured
  clip length decides `HitAnimRdfCnt`, and the importer's trimmed rect-center
  pivot plus its canvas-proportional prefab-root offset are what silently make
  a VFX drift, explode in size, or end early.
- **A character standing on another character must not inherit its velocity.**
  `processDelayedBulletSelfVel` adds `currChd.ground_vel_x/y` to the
  self-lock; when `isCharacterGroundUd(currChd.ground_ud())` those must be
  treated as 0. Otherwise a self-locked move that lands on its knocked-back
  victim (e.g. FireDemon LeapSlam's Descending hit) is dragged sideways with
  the victim because its "ground" is a character body, not a moving platform.
  `PseudoKinematicFactor` only scales Jolt contact impulse, not this explicit
  ground-velocity write, so raising it to 1.0 does not prevent the drag.
- **Sentinel-recovery impact skills must hand over their timers.** On
  GroundImpact/WallImpact the recovery is cut from `Skill.recovery_frames` to
  `CooldownFrames`. When the bullet's `active_frames == magic_rdf_cnt_infinite`:
  - if the bullet sets `OmitSoftPushback`, set `frames_to_omit_soft_pushback`
    to the new cooldown (it was armed from `Skill.recovery_frames`, so this
    keeps the omission for the whole post-impact recovery);
  - if `startup_invincible_frames == active_frames` (Wolverine1Summon1's windup
    has both at the sentinel; the field is an int32, not a bool), re-anchor
    `frames_invincible` to the new cooldown instead of subtracting the recovery
    shift: it was armed from `startup_invincible_frames`, so the recovery delta
    would overshoot by StartupFrames + CooldownFrames and end invincibility
    before the cooldown does.

  Finite `active_frames` keep the existing handling. FireDemon LeapSlam sets
  `OmitSoftPushback` on its shared Melee base hit for body-push immunity during
  the leap; the Descending hit still damages and knocks back the victim through
  the separate Bullet-vs-character path. Remaining risk: `grantDodgeFrames`
  takes `max(frames_invincible, frames_to_omit_soft_pushback, configuredDodge)`,
  so a dodge in a skill holding a sentinel timer can propagate the sentinel;
  tracked in `AddictiveDesign/backlog.md`. The `OmitSoftPushback` handover is
  covered by `FrontendTest` `TestCase102` (BladeGirl DiverImpact with
  `OmitSoftPushback` enabled in the in-memory config): it checks
  `fospAtLand == CooldownFrames` and a countdown in lockstep with
  `frames_to_recover`.
- **`reusedBattle->Clear()` must never precede `theAllocator->Reset()`.** Symptom
  of getting it wrong: a full `FrontendTest.exe` run dies partway with
  `debug_heap.cpp(996): Assertion failed: __acrt_first_block == header` (hidden
  behind a Windows Error Reporting dialog — set
  `HKCU\Software\Microsoft\Windows\Windows Error Reporting\DontShowUI=1` and
  redirect the CRT report to stderr to see it), the failing test number drifts
  between runs, every test passes in isolation, and a build that links `joltc`
  as a single module passes 72/72. Roughly 20 bad `Clear()`-then-`Reset()` cycles
  are enough to trigger it, so it only surfaces in a full run: a subset that
  skips the offending tests stays green. Fix the call order, do not chase the
  failing test. This order fix does not make caller-arena protobuf messages safe
  across the DLL boundary with static protobuf/Abseil/CRT: `CopyFrom`/destructor
  code in `joltc.dll` uses the DLL heap, while the caller's `Arena::Reset()`
  frees through its own CRT heap. Keep `joltc_api.h` on serialized bytes,
  scalars and opaque handles; keep such C++ test messages off the test arena
  (TestCase80 uses a local `DownsyncSnapshot snapshot;`).
## Preallocation and the count-vs-size bookkeeper (`xxx_count()` vs `xxx_size()`)

A repeated field on a per-rdf message is "preallocated array + count
bookkeeper": the array's physical capacity is fixed at creation, and the live
element count lives in a separate scalar (`npc_count`, `bullet_count`,
`trigger_count`, `pickable_count`, `dynamic_trap_count` on `RenderFrame`;
`buff_count`, `debuff_count`, `ivs_count`, `bir_count`, `kk_count` on
`CharacterDownsync`; `bir_count` on `Trap`; `aiming_ray_count` /
`fulfilled_triggers_cnt` / `prepared_trigger_uds_cnt` on `StepResult`). Only the entries in `[0, count)` are
authoritative content; the tail `[count, size)` is capacity and may hold stale
content from an earlier rdf / ring wrap.

Rules:

1. **Iterate and read by the count.** Every loop, validation and test read of
   live elements uses `xxx_count()` / `xxx_cnt()` (e.g. `for (int i = 0; i <
   from->buff_count(); ++i)`, `0 < currChd.debuff_count()`, `while (immuneRcdI
   < nextTp->bir_count())`, `i < from->kk_count()`). Never use `xxx_size()` to
   mean "how many exist".
2. **`xxx_size()` is only for capacity / physical slots.** Legitimate uses:
   preallocation and nested growth (`while (size < required) add_xxx()` — 7b
   only), capacity clamps (`min(count, size)`), `i < to->size() ? mutable :
   add_xxx()` (7b nested only), terminator existence writes (`if (aliveI <
   nextNpc->npcs_size()) set_id(terminating)`), `ClearXxx` slot-0 guards,
   physical index bounds (`slotArrIdx >= inventory_slots_size()`,
   `inventory_slots_size()` in `FillInventoryFromConfig`), and
   `mutablePreallocatedSlot`'s slot-existence check.
3. **Copy routines copy by the count into preallocated slots** (`CopyRdf`,
   `CopyChd`, `CopyTrap`, `copyStepResult`), write the terminator at `count`
   when `count < size`, and never grow a `RenderFrame` top-level array. If the
   source count exceeds the destination capacity, call
   `reportPreallocationOverflow("<What>")` and clamp the loop.
4. **Never assert on / read a slot at or beyond the count.** Ring reuse leaves
   the tail holding an earlier wrap's content: TestCase41 read `outerTimerRdf->
   npcs(0)` after the boss had died (`npc_count == 0`) on a wrapped rdf and
   asserted on the stale `Dimmed` slot — gate such asserts on `0 <
   xxx_count()`. Assert the count (`npc_count == 3`), not `xxx_size()`.
5. **Exceptions by design (keep `_size()`):** `InputFrameDownsync.input_list`
   stays on `input_list_size()` + `add_input_list()` — the user's standing
   decision: inputs are tiny, not preallocated and not count-bookkept (do NOT
   preallocate them or switch them to a count-based loop unless the user says
   so; if a feature proposes that, prompt the user first — the decision is
   revisitable); `RenderFrame.players` has no count field (size is the room
   capacity); `*Config` arrays (still clear+add per rdf); `Trap` has no knob
   count (only characters have `kk_count`).
6. **When a new feature adds a repeated field:** add its count field (proto
   next free tag) if the field is preallocated, keep count and size in sync in
   the producers, use the count in every consumer, and for a top-level
   `RenderFrame` array add the factory preallocation + spawner overflow report
   + `CopyRdf` overflow report (7a). If the field is per-character / per-trap
   nested and its only writer is the owner's job, use the 7b pattern
   (ternary/while grow) and do not add a count pair.
7. **The typical failure shapes to catch:** (a) a
   `while (to->xxx_size() < from->xxx_size()) to->add_xxx()` grow loop in
   `CopyRdf` — wrong twice (it grows a frame array and bounds on the source's
   capacity, not its count; the content to copy is `from->xxx_count()` entries);
   (b) a single ternary `i < to->xxx_size() ? mutable : add` kept only for
   "safety" — either the frame array is preallocated (then copy with plain
   `mutable_xxx(i)`) or it is a 7b nested array (then the ternary is correct);
   (c) removing nested growth while provisioning to
   `default_per_character_*_capacity()` (the snapshot constants) — see 7b.

### Review prompt for new features (ask the user to judge)

When reviewing or adding a feature, scan the new/changed code for these
patterns and **prompt the user to judge each candidate** before changing it —
the same analysis that drove the aiming-ray redesign and the count-vs-size
sweep:

- a loop/read over a count-governed field bounded on `xxx_size()` instead of
  `xxx_count()` / `xxx_cnt()` (content vs capacity — a candidate unless it is
  one of the listed capacity uses);
- any `add_xxx()` on a `RenderFrame` top-level array outside a real
  preallocation site (7a) — a hard violation;
- an `add_xxx()` on a character/trap-nested array reachable from another
  entity's job or a shared scope (7b caveat) — an ownership violation;
- a `while (to->xxx_size() < from->xxx_size()) add_xxx()` size-extension loop
  or an `i < to->xxx_size() ? mutable : add()` ternary on a `RenderFrame`
  top-level array — the old pattern; replace with preallocation + count copy;
- a test/assert that reads the slot at or beyond the count (stale tail on ring
  reuse) or asserts `xxx_size()` instead of the count;
- a change to the `InputFrameDownsync.input_list` handling (preallocating it,
  adding a count field, switching `input_list_size()` loops to a count, or
  moving its `add_input_list()` producers to slots) — the user's standing
  decision is "`_size()` + `add_xxx` for inputs"; flag the change and prompt
  the user to judge it rather than doing it;
- a new preallocation capacity not mirrored in both `NewPreallocatedRdf` /
  `ArenaAllocRdf` and the overflow reports, or a per-character nested array
  whose only capacity source is `default_per_character_*_capacity()`;
- any repeated-field SHRINK (`RemoveLast()`, `clear_xxx()`, `Clear()`) on a
  count-bookkept array — the physical `size()` is capacity and the count is
  content. Shrinking makes a ring cell's capacity depend on its own history: a
  cell trimmed by 2 slots that is later rotated back to hold a larger inventory
  forces the next copy to `add_xxx()` (arena allocation) again. Derive the
  count only and keep the cleared tail as capacity (the `inventory_slots`
  `RemoveLast()` trim in `FillInventoryFromConfig` was removed for this reason).
- **"over engineered determinism by sorting"**: also search for `std::sort` and
  hand-written total-order comparators added only to make holder/contact
  traversal reproducible. Before keeping one, identify the gameplay state that
  actually depends on that order rather than assuming canonical ordering is
  required; we are still cataloguing the existing instances case by case.
  Remember: **order is not important if for all aggregating fields only
  commutative operators are used**.

## Per-pair effects in the post-physics jobs (the `udRhs`-dedupe invariant)

`OnContactCommon` stores one record per contact **manifold**, not per body pair, and
Jolt emits one manifold per *sub-shape* pair. A holder can therefore carry several
records with the same peer ud whenever either body is compound — today that is only
the multipart character (GOLEM). Any job that derives a `(udLhs -> udRhs)` effect
from those records must either aggregate all of a peer's records and act once, or act
on the first record and skip the rest.

Where that leaves each job today:

| job | self can be compound | per-pair effects it performs | verdict |
|---|---|---|---|
| `bullet-post-physics-update` | no — a bullet is **never** compound by design | its own flags/pose plus per-victim super-gauge credit (deduped by victim UD over all manifolds), a direct multi-hit follow-up spawn, and at most one staged melee-self-stun request per qualifying bullet | safe: `hitOnCharacter` is an OR, `shouldVanish` is monotonic, vanishing contact points are averaged in holder traversal order, and the gauge is credited once per `(bullet, victim)` after the traversal; the inline post-barrier pass visits each self-stun request once and only raises the target values |
| `dynamic-trap-post-physics-update` | not today (trap shapes are single convex), but **compound traps are anticipated** | `handleLhsTrapCollisionWithRhsBullet` accumulating `newEffDamage`/pushback | duplicates are unreachable *only while* the trap is single-shape; a compound trap whose parts all touch one bullet would apply that bullet's damage and pushback once per part, so this job must aggregate per bullet ud before applying |
| `pk-post-physics-update` | no | `--nextRemainingRecurQuota` once per player UD | safe: `transientSeenPlayerUdsPerPkSlot[i]` dedupes player UDs per pickable slot/rdf |
| character job (`stepSingleChdState`) | **yes — compound characters exist (GOLEM)** | damage/stun/pushback via `blVerdictUds[]` slots; ground/wall collection; trigger fulfilment; deduped pickup effects plus direct pickup spawn; direct hit-VFX spawn | safe: bullet verdicts aggregate per peer; the representative contact follows the winning part (shield overrides; otherwise highest `damage_yield_pct`), not a geometry sort; each unique pickable UD is applied once in holder traversal order and directly spawns its consumed record (slot/ID ordering accepted) |

The pair matrix, i.e. the cases that actually matter (verified against the code, not
assumed):

| pair (self <- peer) | where it is handled | duplicate exposure |
|---|---|---|
| character <- bullet | character job, `blVerdictUds[]` slot table | none: damage/stun/pushback applied per peer once |
| trap <- bullet, `remains_upon_hit` (piercing) | `handleLhsTrapCollisionWithRhsBullet` writes the bullet id into `nextTp->bullet_immune_records` *before* applying damage | none: a repeat record finds its own id in the immunity list and returns early — this is the pattern to copy for compound traps |
| trap <- bullet, one-shot/melee | `outNewDamage += effSingleBlDamage` | none today (single-shape trap); a compound trap would add the same bullet's damage twice, so it needs a per-bullet guard before it lands |
| trap <- anything that is not a bullet | nothing: the trap job filters `if (UDT_BL == udtRhs)` | n/a — trap<-trigger, trap<-pickable and trap<-obstacle are all no-ops there |
| character <- trigger | character job's trigger block, itself gated `if (UDT_PLAYER == udt)` | no-op for NPC/trap selves; for a player the mask clear is idempotent — concurrent job writes are an accepted formal race (see accepted trade-offs below) |
| trap/character <- obstacle | ground/wall collection | order-insensitive aggregation by design, so repeats are harmless |

Pickup is player-only (`UDT_PLAYER == udt` at the character job's `UDT_PICKABLE` branch).
The character job collects each unique pickable UD, applies its HP/MP/inventory effect in
holder traversal order inside the owner job, and calls `addPkConsumedToNextFrame` directly there,
while the pickable job dedupes `UDT_PLAYER` records through
`transientSeenPlayerUdsPerPkSlot`. NPCs never consume pickables, matching the player-only
pickable quota decrement. The remaining compound-trap gap is the bullet-damage
accumulation in the trap job.
Rules for new work in any of these jobs:

1. **Decide the key first**: `udRhs` for pair-scoped effects, `(udRhs, selfSubShapeID)`
   when the effect is per-part (e.g. "this part absorbed the hit").
2. **If the records must combine**, use the slot-table pattern
   (`blVerdictUds[]`, `chGroundVerdictUds[]`): accumulate into a per-peer slot during
   the traversal, apply once afterwards. Never resolve by "first record wins" when the
   result depends on all of them — that is why the ground path keeps the *most
   supporting* normal instead of the first.
3. **If it is a one-shot action**, mark the peer once per pass inside the reader. The
   job owns the holder and runs single-threaded, so the mark can live in the loop's
   own scope — no shared container, no per-rdf lifecycle.
4. **Idempotent writes** (setters, OR-flags) need neither, but treat them as fragile:
   the next line someone adds may accumulate.
5. **Shape invariant: no bullet and no trigger may ever have a compound shape.** That
   is a design guarantee, not an observation about today's assets — neither type is
   compound today and neither is on the roadmap. Everything in the table above leans on
   it: a compound bullet (or trigger) would put several records for one peer into the
   *character's* holder and turn per-bullet verdicts into per-part ones, so the
   character job's safety would have to be re-derived with `(udRhs, selfSubShapeID)`
   keys rather than protected by a dedupe. If such a shape is ever proposed, revisit
   this section before the asset, not after the failure.
6. **Compound shapes do exist and will grow.** Characters are already compound (the
   multipart GOLEM), so the character job's self-compound column is live, not
   hypothetical, and compound traps are anticipated. Write any new trap/pickable-side
   per-pair effect as aggregate-then-apply from the start; "the self is a single shape"
   is a property of today's assets, not of the code.
7. **Non-idempotent cross-character writes from bullet jobs must be staged.** Melee
   self-stun appends one request per qualifying bullet through `pendingMeleeSelfStunCnt.fetch_add`
   into `pendingMeleeSelfStuns` (the `blVerdictUds` array/count style: a reusable member buffer
   resized in `ResetStartRdf` to `default_prealloc_bullet_capacity`); never touch
   `offenderNextChd` directly from the job. Each request stores `offenderUd`, `activeSkillId`,
   `activeSkillHit`, and `stunFrames`. After barrier 2 the single-threaded tail visits each
   request once: proceed only when the offender still has the same active skill id/hit and is not
   in `nonAttackingSet`; only when `stunFrames` exceeds the existing `hit_self_stun_frames` does it
   swap in the value and extend `frames_to_recover` the same way as the original handler.
## Accepted lower-priority trade-offs (do not "fix" without approval)

The project owner reviewed and explicitly accepts these as intentionally
out-of-order per rollback. Do not rework them into staging queues, tie-break
tables, locks, or resized buffers without a new direct request:

- **Aiming-ray order:** post-physics character jobs write `aiming_rays` directly
  through the atomic `mNextRdfAimingRayCount` slot counter, so serialized ray
  order can depend on job completion order.
- **Equal-score / equal-magnitude ties:** equal ground scores and equal-magnitude
  trap/character pushback retain the first-arriving manifold's evidence.
- **Idempotent shared protobuf writes:** trigger-mask clears and spring-trap
  state wakeups are written directly from parallel jobs; the formal C++ races
  on these idempotent setters are accepted.
- **Prepared-trigger UD order, duplicates and slot overflow:** prepared-trigger
  UDs are written directly from parallel character jobs through the atomic
  `mNextRdfPreparedTriggerUdCnt` slot counter. Slot order is scheduler-dependent,
  duplicate UDs are allowed to consume `prepared_trigger_uds` capacity, and at
  capacity overflow which UDs survive is arrival-dependent. No dedupe/staging
  pass is required; this is accepted out-of-order rollback behavior.
- **ID order chaos after rollback chasing:** all top-level `addNewXXX(nextRdf)`,
  VFX, bullet-hit and pickable-consumption spawners run directly in parallel
  jobs; preallocated slots and atomic counters keep writes memory-safe, but job
  completion order can reorder slots and IDs. This is accepted.
- **Vanish-position contact order:** the holder contact points contributing to a
  bullet's vanishing position are averaged in holder traversal order, without
  sorting or a second pass. The owner rejected canonical sorting here as
  over-engineered determinism.
- **Pickup application order:** deduped pickable UDs are applied in holder
  traversal order without sorting. Current pickups commute (nonnegative
  saturating HP/MP adds, and Bomb stacks the same adhoc skill), while the
  consumed-record/VFX slot order is already accepted as nondeterministic.
- **Bullet verdict application order:** `blVerdictUds` entries are handled in
  holder traversal order without sorting. `outNewEffBlownUp` is a monotonic OR
  aggregation, while `attemptedButFailedToBlowUp` uses only the current
  bullet's `effBlownUpByThisBullet`; damage, stun, and pushback accumulation
  are then order-independent apart from the accepted tie cases above.
- **Bullet representative-contact ties:** within a bullet verdict slot, a shield
  hit takes over the representative evidence; otherwise only a strictly higher
  `damage_yield_pct` replaces it. Equal-yield hurtbox hits retain the
  first-arriving record instead of sorting by geometry.

Not a risk: `FrontendBattle`'s snapshot `rdfBuffer` gap padding
(`DryPut()` + `preallocateRdfArrays` + `set_id`) does not need to clear the old
cell contents. Gap ids are created ahead of `timerRdfId`; no reader consumes
them as live frames. `Step()` either simulates forward and overwrites each gap
with `CopyRdf` when it becomes `nextRdf`, or takes the snatched target copied
from `ref_rdf`, while the gap is reused only after a later `DryPut()`.

## Audit recipes

Before calling an engine change done, run the diff complexity/allocation audit and the Release logging audit — see [audit-recipes.md](audit-recipes.md).

## Cross-battle stale state (battle objects are reused)

`BaseBattle` / `FrontendBattle` / `BackendBattle` objects are created **once per scene**
(`SteamOnlineMapController.Start()`), not per battle. Every match reuses the same objects:
`BaseBattle::Clear()` runs at battle stop (`APP_ClearBattle(battle)` in
`AbstractJoltMapController.onBattleStopped()`), and `ResetStartRdf` runs when the next
battle is prepared. The client has a single battle object (the frontend `battle`); `BackendBattle`
lives only in the server's use. A member reset by neither leaks from one match into the next.

Precedent: `inactiveJoinMask` (the C# in-battle "peer is unavailable" bit) was zeroed only in the
`BaseBattle` constructor — not in `Clear()`, not in `ResetStartRdf`. After a previous
battle's in-battle unavailability (`MarkPeerSettled`/`AddDisconnectedRecord` -> native inactive state)
the reused battle kept the bit, so in the next battle:

- `getOrPrefabInputFrameDownsync` prefabbed **0** for a live, holding-down peer
  (`prefabbedInputList[k] = 0` in the `inactiveJoinMask` branch) instead of
  `playerInputFronts[k]`;
- the same mask made `moveForwardLastConsecutivelyAllConfirmedIfdId(..., skippable)` /
  `moveForwardUdpLastConsecutivelyAllConfirmedIfdId` mark those ifds confirmed without the
  peer's packet (`cfd`/`ucfd` advanced without the packet), which also made
  the ifd-lag read 0 and the real arriving packet be dropped as `alreadyUdpConfirmed`;
- the host's rendered view flickered `Idle1 <-> CrouchIdle1` for the whole hold.

Current reset: `ResetPeerInactiveState()` clears both the per-peer `peerInactiveStates[]` and
`inactiveJoinMask` in the constructor, at the top of `BaseBattle::Clear()` (before its early return),
and in `BaseBattle::ResetStartRdf(WsReq*)`. Do **not** replace
the inactive branch's prefab 0 with `playerInputFronts` — a genuinely disconnected peer
must stop being predicted when its last input holds a direction.

Second precedent: `stepResultBuffer` rows are allocated on `pbSemiPermAllocator`, so their
physical messages (and repeated-field capacities) survive `Clear()`. Rewinding only the ring
indices or padding with `DryPut()` would hand the next battle a start cell whose
`aiming_ray_count` / `fulfilled_triggers_cnt` / `prepared_trigger_uds_cnt` still describe the
previous match. `Clear()` must call `ResetStepResult` on all `N` retained physical cells
(not just the active `[StFrameId, EdFrameId)` window) before rewinding. `ResetStartRdf` must
reset each cell it creates/pads to the start rdf, and `FrontendBattle`'s snapshot-rebase
padding loop must reset every cell returned by `stepResultBuffer.DryPut()` through
`refRdfId`, because those gap cells can later be read or borrowed. The semi-perm rows are
not freed by `pbTempAllocator.Reset()`, so checking only for temp-owned rows misses them.

Checklist (run before shipping a change that adds a member or touches `Clear()` /
`ResetStartRdf`): classify every per-battle member into exactly one bucket:

1. reset at battle **start** in `ResetStartRdf`: timers/chaser/self fields, input fronts,
   `allConfirmedMask`, `inactiveJoinMask`;
2. cleared at battle **stop** in `BaseBattle::Clear()` / `FrontendBattle::Clear()` /
   `BackendBattle::Clear()`: collider caches/active queues, non-contact constraints,
   `lcacIfdId`/`udpLcacIfdId`, `ifdBuffer`, transient sets/dicts, drop-option caches,
   `snapshotArena`. This bucket assumes every battle stop runs `OnBattleStopped` ->
   `APP_ClearBattle` on the frontend `battle`;
   `ResetStartRdf` does not clear `ifdBuffer` itself;
3. **per-rdf** scratch cleared inside the step: `transientUdTo*`, offender counters,
   `bodyIDsToAdd`/`bodyIDsToActivate`, cache-key holders;
4. one-time setup (constructor / `allocPhySys`): physics filters, allocators, job system,
   `bi`/`biNoLock`/`narrowPhaseQueryNoLock`, `antiGravityNorm`/`gravityMagnitude` (config
   consts are uploaded once per scene, not per battle).

A written member in none of the buckets is the stale-state suspect. Flags fed from C# are the usual
offenders: peer inactivity now lives natively as an opaque per-peer `uint32_t reason` (0 = active) plus
its derived `inactiveJoinMask`; C# only defines the reason table (`JoltCSharp.PeerInactiveReason`) and
transitions through `APP_TrySetPeerInactive`/`APP_TryClearPeerInactive`. `ResetP2PSession` and
`onLobbyEntered` clear C# suspicion and call `SteamOnlineMapController.ClearAllPeerInactive`
(battle-handle guarded, deliberately not `battleState` gated) so a mid-battle rejoin that uses
`FRONTEND_DirectSnatch` instead of `ResetStartRdf` does not leave bits or reasons behind. For a new
battle the native reset in `ResetStartRdf`/`Clear()` remains mandatory. There are no C# availability
dictionaries and no C# availability lock; native per-peer state and the derived mask are lock-free
atomics with no native mutex and no C# write lock. Three assumptions keep that safe:

1. **Frontend single writer:** all `FrontendBattle` transitions run on the main thread (receive loops
   only enqueue snapshots and the main-thread poll performs the recovery clear; P2P send tasks read
   only the main-thread-published `PeerInactiveSnapshot` and the candidate generation mirror, never
   the battle handle). That snapshot boundary is deliberate: the best-effort 3 s join can be followed
   by battle destruction, while deferring destruction would need a Jolt lifecycle epoch/refcount and
   per-session task isolation. Do not move a clear back into `downsyncSnapshotRecv`/`upsyncSnapshotRecv`
   or call a transition from a background task.
2. **Backend ordering belongs to `Room.cs`:** `inputBufferLock` covers command/step calls and
   `joinerLock` covers join/dismiss lifecycle. `BACKEND_ResetStartRdf` and `APP_ClearBattle` run after
   `joinerLock` is released, so their ordering relies on room state/lifecycle, not on `joinerLock`.
3. **No native transaction:** `peerInactiveStates` and `inactiveJoinMask` are separate atomics updated
   by one writer; a second concurrent writer can leave them transiently disagreeing. Do not add a
   backend or native write lock for this state; keep the single-writer ordering.

Healthy-path sweep/send use the lock-free mask (one atomic load) before probing any per-peer reason.

Audit recipe: list the fields of the three battle classes, then for each member name diff
"mentioned in the class's `ResetStartRdf(WsReq*)`", "mentioned in the class's `Clear()`
(and base `Clear()`)" and the rest; grep the rest for any write in the `.cpp`/inline
headers. Known dead declarations (no stale risk, deletable): `BaseBattle::battleDurationFrames`,
`FrontendBattle::localExtraInputDelayFrames`, `BackendBattle::elongatedBattleDurationFrames`,
`elongatedBattleDurationFramesShortenedOnce`, `lastForceResyncedRdfId`, `nstDelayFrames`.

## Steam P2P battle-clock skew, resync, and peer availability

The full runbook — timer-gap brake, resync-no-ack settlement, owner reference snapshots, rejoin lifecycle, constants, logs, verification, pitfalls, and file map — is in [steam-p2p-clock-skew.md](steam-p2p-clock-skew.md). Read it before touching those paths.

Key invariants: native `BaseBattle` owns an opaque `uint32_t` inactive reason per peer and derives `inactiveJoinMask`; C# defines the reason numbers in `JoltCSharp.PeerInactiveReason` and transitions only through `APP_GetPeerInactiveMask` / `APP_GetPeerInactiveState` / `APP_TrySetPeerInactive` / `APP_TryClearPeerInactive` / `APP_ClearAllPeerInactive`. `TransportDisconnected` gates sends; `ResyncSettled` keeps sends/`AutoRestartBrokenSession` enabled and is the only reason downsync clears; `suspectedDisconnecting` stays C#-only. `ResetP2PSession`/`onLobbyEntered` call `ClearAllPeerInactive`; `BaseBattle::Clear()`/`ResetStartRdf` reset reasons and mask. Background send loops read a main-thread-published `PeerInactiveSnapshot`, not the native battle handle. `SessionFailure` timeouts arm a low-rate recovery probe serialized as a `WsReq` with `UA_RECOVERY_PROBE` and `seq_no` carrying the candidate generation (the generation counter is reset per battle in `ClearSessionFailureRecoveryCandidates`, so it is bounded and cannot overflow; it is only a sender-side optimization because receipt is candidate-gated). It is enqueued into `senderBuffer` and sent on upsync channel 0; the send task `Volatile.Read`s the generation mirror and drops probes whose exact generation no longer matches, and the main-thread upsync poll routes probes before `RemoveDisconnectedRecord`/native parsing. Receipt is candidate-gated and clears only `TransportDisconnected`. Downsync/upsync snapshot bytes and sender queue items reuse `BufferedSnapshot` (pooled 256 KiB/16 KiB slots with the logical length in `BytesCnt`); producers and receivers rent, senders/handlers return, and teardown drains/returns slots before the next battle. The rejoin branch restarts a completed `p2pSessionTask`. The rejoin timeout is a main-thread `rejoinDeadlineAtRealtime` (not a `Timer`): armed on `JoinRequested`, refreshed on `OnLobbyEntered`, expired in `Update` via `OnRejoinFailed` (which CASes `FRONTEND_REJOINING` -> `AWAITING_MANUAL_REJOIN` and clears the deadline), and cleared on DirectSnatch recovery and cancel sites. `OnLobbySelfLeft` leaves a finalizing battle (`localTimerEnded`) in `IN_BATTLE` so the settlement handler stops it, and `AttemptToRejoinBattle` gates on `battle != 0 && csharpTimerRdfId >= 0` (not `localTimerEnded`). A failed `LobbyEnter_t` is ignored when it is an obsolete auto-rejoin of the current lobby after `DirectSnatch` has already restored `IN_BATTLE`; a failure while `FRONTEND_REJOINING` still reaches `OnRejoinFailed`; a late `LobbyEnter_t` (success or failure) after the deadline moved state to `AWAITING_MANUAL_REJOIN` is abandoned/ignored; `AttemptToRejoinBattle` returns an enum so `OnLobbySelfLeft` resumes on `AlreadyInTarget` (no prompt), and both the `AlreadyInTarget` resume and the late-success retirement clear peer availability via `ClearPeerAvailabilityAfterRejoin`; and a failed join to a different lobby still raises `OnLobbyEnterUnavailable`.

## Reflecting Pool wish timing and close-ack latch

The full runbook — the generating-vs-delayed IFD timing, `ReflectingPoolInputTiming.ResolveAppliedRdfId`, `ReflectingPoolCloseAckPolicy`'s trigger-window latch and retries, logs, EditMode assertions, and pitfalls — is in [reflecting-pool-timing.md](reflecting-pool-timing.md). Read it before touching `ReflectingPoolInputTiming.cs`, `BattleInputManager.GetEncodedInput`/`takePendingShopCommandBits`, `AbstractJoltMapController`'s close-ack state, `useArenaReflectingPoolRehearsal`, or the input-encode call sites.

Key invariants: the runtime overrides `InputScaleFrames = 1` while `InputDelayFrames` stays 2. A command encoded at pre-step timer `T` enters the generating IFD `g = T >> 1` and is first consumed at `max(T, (g << 1) + 2)`, producing rendered RDF `t_first + 1`; do not use `(T + delay) >> scale` for that mapping (it targets the delayed IFD consumed later). `preStepTimerRdfId` is the native `timerRdfId` read immediately before `UpsertSelfCmd`/`Step`. `GetEncodedInput(T)` drains the one-shot wish bits once per **forward** cursor; rollback/chase replays natively from `ifdBuffer`, so a rewound rdf is never re-encoded. Keep `useArenaReflectingPoolRehearsal => true` on `OnlineMapController`/`SteamOnlineMapController`; Story has its own paused wallet flow.

## Stale value audit (per-rdf fields, ring reuse, transient caches)

Run this whenever a change adds or touches a scalar field on a per-rdf message, a
`transient*` set/map/vector, or a `Clear()` / `ResetStartRdf()` cache. Ring frames and
battle objects are physically reused, so a value that was correct when written can
still be wrong on a later frame or battle. Check every lifecycle transition:

1. **Producer coverage.** Grep every writer (`set_xxx(`) and every spawn path that can
   produce that kind of entity. A value set in one spawner is complete only if every
   path of that kind goes through it. Confirm the destination slot is fully cleared
   before the write (`nextBl->Clear()` and friends). `ClearXxx()` implementations
   often reset only the terminating id, not every field; do not assume it zeroes a new
   field.
2. **Copy/shift coverage.** A new scalar on `Bullet` / `CharacterDownsync` / etc. must
   survive every copy path: `CopyRdf` (through `CopyBullet` / `CopyChd`),
   `leftShiftDead*` (which uses `CopyBullet` to compact), snapshot copy, and any other
   `CopyXxx`. If a path copies field by field, add the field there; if it uses
   `CopyFrom`, verify that and say so. A missing copy attaches the old slot's value to
   its neighbour after compaction.
3. **Reader bounds.** Every read of the field must be inside a loop governed by the
   count bookkeeper (`i < xxx_count()` / `xxx_cnt()`), or explicitly check the
   terminating id first. Do not use `< xxx_size()`, index at/after `count`, or read the
   tail. `ClearXxx()` usually sets only the terminating id, so tail fields can retain
   values from an earlier ring wrap. Test assertions about the field must be
   count-gated too: assert the count before reading a slot. Parsers and serializers
   may see tail entries; gameplay readers must not.
4. **Rebuild order and early exits.** For a transient set/map rebuilt from `currRdf` in
   `batchPutIntoPhySysFromCache` (for example a bullet-offender dedupe), verify the
   previous `batchRemoveFromPhySysAndCache` cleared it before the rebuild, that parallel
   jobs only read it, and that no early exit in `CalcSingleStep` sits between the
   rebuild and the clear. A stale dedupe key suppresses a spawn silently and produces
   no crash.
5. **Battle-boundary clearing.** For every new transient collection, check both the
   stop and start boundaries: `Clear()` at stop, and — when cheap and safe — clear at
   entry of `ResetStartRdf(WsReq*)` before repopulating. This avoids depending on the
   caller's `Clear()` order. Maps keyed by trap/character ud can retain entries for
   entities missing from the next map; clearing the whole map at start is usually
   simpler than deleting only matching keys. Check conditional population too: if a
   config is skipped on the new battle (for example `provides_damage == 0`), an old
   entry must not survive in its place.
6. **Reuse tests.** Extend a CppTest to exercise at least one ring wrap, a
   `leftShiftDead*` compaction with the new field, and a battle/map reuse where the
   feature is absent or has a different section count. Assert the count, the field
   values, and the absence of duplicate spawned entities; keep the
   `theAllocator->Reset()` before `reusedBattle->Clear()` teardown order.

Worked example: `Bullet.terrain_spike_section_index` is cleared and set by the
TerrainMelee spawner; `CopyBullet` uses `CopyFrom`, so both `CopyRdf` and
`leftShiftDeadBullets` carry it; every reader is inside a `bullet_count` loop. The
associated per-rdf key set is cleared in `batchRemoveFromPhySysAndCache` and
`Clear()`, while the trap shape map is cleared in `Clear()`. Both new collections are
also cleared at the entry of `ResetStartRdf(WsReq*)`, so a reset without a prior
`Clear()` cannot keep old trap shapes or dedupe keys around.

## Comment text encoding (mojibake)

Source comments occasionally arrive double-encoded: UTF-8 read as Windows-1252
and saved again. An em dash becomes `â€”` (the "A with a tilt" people notice),
an en dash `â€“`, a curly apostrophe `â€™`, curly quotes `â€œ` /
`â€`+0x9D, an ellipsis `â€¦`, and a non-breaking space becomes `Â`. These are corruption, not
markup — repair them in place rather than rewording or stripping the comment.

Scan with grep for `â€|Ã|Â|ï»¿|ðŸ` (also covers `Ã©`-style accented text). Fix
by replacing the exact sequence: `â€”` -> `—`, `â€“` -> `–`, `â€™` -> `’`,
`â€œ` -> `“`, `â€`+0x9D -> `”`, `â€¦` -> `…`, `Â ` -> a plain space. Never
blanket-delete non-ASCII; the surrounding prose is usually fine. Save files as
UTF-8. Known hits cleaned up so far: an em dash in
`AbstractJoltMapController.cs` (pickup jingle comment) and
`PbCharactersOverride.cs` (trash-mob gauge comment).
