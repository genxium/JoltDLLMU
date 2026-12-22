---
name: jolt-dllmu
description: Use when planning or modifying C++ core game logic in the JoltDLLMU project, primarily JoltBindings/joltc/BaseBattle.cpp/.h. The dynamics are rollback-netcode-compatible and must respect Jolt job-system barriers in BaseBattle::CalcSingleStep, order-insensitive collision handling inside those jobs, atomic-counter indexing, and the batchPutIntoPhySysFromCache / batchNonContactConstraintsSetupFromCache / batchRemoveFromPhySysAndCache rollback-state cycle plus BaseBattle::Clear() for reuse. Protobuf repeated fields (RenderFrame players/npcs/bullets/pickables) may only be grown by single-threaded code; parallel jobs must write preallocated slots by index. Build with the project scripts and run CppTests, never protoc/cmake directly. Battle objects are reused across matches, so any member reset by neither ResetStartRdf nor Clear() leaks into the next battle (the inactiveJoinMask precedent).
whenToUse: Before planning or making any change to JoltDLLMU C++ game logic, especially BaseBattle.cpp, its threading/barrier structure, collision handling, anything that spawns bullets/NPCs/pickables/traps/triggers into a RenderFrame, the batch cache cycle, Clear(), or when adding/auditing per-battle fields and ResetStartRdf/Clear() reset coverage.
---

# JoltDLLMU core game logic (BaseBattle)

Rollback-netcode-compatible game dynamics. Most C++ core logic lives in
`JoltBindings/joltc/BaseBattle.cpp` and its header
`JoltBindings/joltc/BaseBattle.h`, with derived classes
`FrontendBattle.cpp` / `BackendBattle.cpp` in the same directory.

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
   which is `unordered_map<uint64_t, atomic<int>>`).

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
   `JoltBindings/CppTests/Frontend/Test.cpp`; measured proof: tests 52, 58/59's scenario
   helper, 67 and 68 violated it, and normalising exactly those four sites turned
   a full-suite abort at `TestCase60` into 72/72 passing.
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

## File map

| Purpose | Path |
|---|---|
| Core logic (most changes) | `JoltBindings/joltc/BaseBattle.cpp` |
| Core header | `JoltBindings/joltc/BaseBattle.h` |
| Frontend battle | `JoltBindings/joltc/FrontendBattle.cpp` |
| Backend battle | `JoltBindings/joltc/BackendBattle.cpp` |
| Collision filter base | `JoltBindings/joltc/BaseBattleCollisionFilter.h` |
| Clean script | `clean_all_build_install.sh` |
| Build+install script | `build_and_install_all.sh` |
| Tests | `JoltBindings/CppTests/` (major binary under `JoltBindings/cmakeout/win64/FrontendTest.dir/`) |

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
2. Build+install: `./build_and_install_all.sh Debug` (use `Release` only when
   explicitly asked; the script takes exactly one build-type argument).
3. Default test cases live in `JoltBindings/CppTests/`; the major one
   is the Frontend test under `JoltBindings/cmakeout/win64/FrontendTest.dir/`.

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

- `JPH::Character` is used instead of `JPH::CharacterVirtual` deliberately:
  efficient Constraint & ContactConstraint calculation in `PhysicsSystem` with
  a `CollisionUdHolder_ThreadSafe` collector in `OnContactCommon`, then per-
  character state transitions from the collected holder.

- Shared shapes across bodies are intentionally dropped; each `JPH::Body`
  manages its own `JPH::Shape` memory via the cache approach.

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
  `addPkConsumedToNextFrame`). When a spawn also needs a deterministic ORDER
  across peers, do not record requests from the job at all: derive them
  single-threaded instead. Pickable kill-drops work that way — the job only
  leaves the rdf evidence behind, and the loop right after
  `postPhysicsUpdateMTBarrier1` re-derives "who entered `Dying`" from the
  `currRdf`/`nextRdf` pair and spawns the drop from the species drop tables
  (`calcDeterministicExhaustedDropPkt`, fed by `ensureResolvedDropOptions`).
  That gives the same order on every peer with no buffer, no mutex and no sort.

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
  failing test.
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
| `bullet-post-physics-update` | no — a bullet is **never** compound by design | none: only its own flags/pose; `shouldVanish` annihilation and the multi-hit follow-up spawn are both decided *after* the traversal | immune by design — it only annihilates itself |
| `dynamic-trap-post-physics-update` | not today (trap shapes are single convex), but **compound traps are anticipated** | `handleLhsTrapCollisionWithRhsBullet` accumulating `newEffDamage`/pushback | duplicates are unreachable *only while* the trap is single-shape; a compound trap whose parts all touch one bullet would apply that bullet's damage and pushback once per part, so this job must aggregate per bullet ud before applying |
| `pk-post-physics-update` | no | `--nextRemainingRecurQuota` per `UDT_PLAYER` record | duplicates unreachable until a multipart **player** exists; then dedupe on the player ud |
| character job (`stepSingleChdState`) | **yes — compound characters exist (GOLEM)** | damage/stun/pushback via `blVerdictUds[]` slots; ground/wall collection; trigger fulfilment; pickup (`addPkConsumedToNextFrame` + heal/MP/grant) | damage, ground and trigger are safe by construction (aggregate-then-apply, order-insensitive, or idempotent); **pickup is the one non-idempotent action** and is the accepted gap, slated to be restricted to a dedicated part (BACKLOG item 15) |

The pair matrix, i.e. the cases that actually matter (verified against the code, not
assumed):

| pair (self <- peer) | where it is handled | duplicate exposure |
|---|---|---|
| character <- bullet | character job, `blVerdictUds[]` slot table | none: damage/stun/pushback applied per peer once |
| trap <- bullet, `remains_upon_hit` (piercing) | `handleLhsTrapCollisionWithRhsBullet` writes the bullet id into `nextTp->bullet_immune_records` *before* applying damage | none: a repeat record finds its own id in the immunity list and returns early — this is the pattern to copy for compound traps |
| trap <- bullet, one-shot/melee | `outNewDamage += effSingleBlDamage` | none today (single-shape trap); a compound trap would add the same bullet's damage twice, so it needs a per-bullet guard before it lands |
| trap <- anything that is not a bullet | nothing: the trap job filters `if (UDT_BL == udtRhs)` | n/a — trap<-trigger, trap<-pickable and trap<-obstacle are all no-ops there |
| character <- trigger | character job's trigger block, itself gated `if (UDT_PLAYER == udt)` | no-op for NPC/trap selves; for a player it is idempotent (mask=0, set insert) |
| trap/character <- obstacle | ground/wall collection | order-insensitive aggregation by design, so repeats are harmless |

**After this triage only one pair of concern remains: `character <- pickable`** — the
`UDT_PICKABLE` branch in the character job (`BaseBattle.cpp:8384`) is not gated on
`udt == UDT_PLAYER`, so a multipart body (the GOLEM NPC, today) overlapping one pickable
with several parts consumes it several times: N consumed records, up to N× HP/MP (clamped)
and N× `grantAdhocSkillToInventory` (unbounded). Its mirror side is the pickable job's
`--nextRemainingRecurQuota` per `UDT_PLAYER` record, which becomes live the day a multipart
*player* exists. Everything else in this section is either pair-deduped, idempotent or
filtered out by the job itself.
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
## Time-complexity / allocation audit of a diff

Run this before calling any engine change done, and whenever asked "did
something get slower?" or "did HEAD add complexity over the remote tip?".
The question to answer is not "is this line fast?" but **"what does this line
multiply by, per RenderFrame?"**.

1. **Scope the diff against the remote tip of the current branch**, not against
   the previous local commit (that hides stacked local work):

   ```bash
   git fetch origin
   git log --oneline origin/$(git rev-parse --abbrev-ref HEAD)..HEAD
   git diff --stat origin/$(git rev-parse --abbrev-ref HEAD)..HEAD -- JoltBindings/joltc
   git diff origin/$(git rev-parse --abbrev-ref HEAD)..HEAD -- JoltBindings/joltc | grep '^+'
   ```

   Keep the vendored `joltphysics_v5.3.0/` out of the comparison
   unless a Jolt patch was intentional; a diff there is almost always a
   re-extraction, not a change.

2. **Classify every added hunk by its execution site.** This is the whole
   audit; a line's cost is its own cost times its site's multiplicity:

   | site | multiplicity | typical budget |
   |---|---|---|
   | `BaseBattle::CalcSingleStep` body, `BaseBattle::Clear` | per rdf | tens of ns |
   | `stepSingleChdState`, `postStepSingleChdStateCorrection` (barrier-1 jobs) | per character per rdf | a few ns |
   | holder traversal / `CharacterContactPushbackCollector::AddHit` | per contact entry per character per rdf | single-digit ns |
   | `BaseBattle::OnContactCommon` | per body-pair manifold per rdf (multi-threaded) | single-digit ns, no locks |
   | `batchPut/NonContactSetup/RemoveFromPhySysAndCache` | per rdf, single-threaded | hundreds of ns |

3. **Grep the added lines for the red flags**, then judge each hit against the
   table above:

   ```bash
   git diff origin/HEAD..HEAD -- JoltBindings/joltc | grep '^+' | grep -nE \
     'new |malloc|free\(|push_back|emplace|reserve\(|insert\(|erase\(|\.clear\(\)|ClearAndKeepMemory|\
   std::unordered|JPH::Unordered|LockFreeHashMap|std::sort|std::string|ostringstream|\
   find\(|count\(|\.at\(|GetTransformedShape|CollideShape|CastShape|GetWorldSpaceBounds|Debug::Log'
   ```

   - `new`/container growth/**any `std::unordered_*` clear+insert** in a per-rdf
     site is a defect: `std::unordered_set::clear()` frees one node per element
     and each `insert` allocates one, i.e. two heap operations per entry per
     frame. Preallocate (vectors sized in the ctor) or use one contiguous block
     reset with `JPH::HashTable::ClearAndKeepMemory()` (`Jolt/Core/HashTable.h:524`;
     plain `clear()` at `:497` frees the block).
   - a **narrow-phase query** (`GetTransformedShape`, `CollideShape`,
     `sCollideShapeVsShape`, `CastShape`) in a per-character per-rdf path costs
     microseconds, not nanoseconds; adding one needs a behavioural justification,
     and two per rdf for the same character is a smell.
   - a **map probe chain** (`find` then `at`, or `count` then `at`) per contact
     entry: ~2 ns each in Release, but multiplied by entries × characters × rdf.
     Prefer the find-based accessor and hoist it to the caller that already has
     the data.
   - `ostringstream`/`Debug::Log`/`string` in a per-rdf path is a hidden
     allocation storm; keep it behind `#ifndef NDEBUG` **and** behind a runtime
     env guard, because NDEBUG is inert in this project's Debug build (see
     below).
   - a `string` **field on a snapshot message** is worse than one in a hot function:
     `CopyChd` copies it and the serializer re-emits it on every rdf, for a value that
     changes once a battle or once per pickup (see hard constraint 9).

4. **Second traversal is a design smell.** If the diff walks
   `transientUdToCollisionUdHolder` (or any per-character collection) a second
   time in the same rdf, fold the new work into the existing pass — that is how
   `1ddd2bde` avoided N extra probes. Two passes are only acceptable when the
   second one is over a handful of entries and the first cannot produce the
   value.

5. **Allocation verdict rules.**
   - per-battle / per-`resetStartRdf` allocation: fine.
   - per-rdf allocation: must be removed or preallocated.
   - "one allocation instead of N": still a win, but say which N.
   - new members: state the bytes per object × object count (holders, characters,
     bodies) rather than "negligible".

6. **Measure only when the arithmetic says it matters.** This suite is
   4.3–4.7 s Release (±0.3 s run to run), so anything below ~1 µs/frame cannot be
   resolved by it; a change needs 5× medians on
   `JoltBindings/cmakeout/win64/Release/FrontendTest.exe` (Release build directory configured
   against `Protobuf-31.1-Release`) before quoting a number. For allocation
   claims, count heap operations with a temporary probe instead of timing.
   `NDEBUG` and `JPH_NO_DEBUG` are defined only for the **non-Debug**
   configurations (`JoltBindings/CMakeLists.txt:114-145`). A **Debug** build keeps
   `JPH_ASSERT` live, so the tests' own asserts (e.g. `TestCase71`'s
   `rayRdfCnt`) can abort the run with exit `0x80000003` while Release
   passes green: use Release for timing numbers, but treat a Debug run as a real
   assert pass and always run it before shipping.

7. **Worked example (rejected by behaviour, not by complexity).** A draft added
   `std::vector<float> penetrationsPerUd` to `CollisionUdHolder_ThreadSafe`, one
   `float` store per manifold in `OnContactCommon`, and a `float` local in
   `stepSingleChdState`, to skip the step-C `sCollideShapeVsShape` whenever the
   collected manifold looked penetrating. Audit: no per-rdf allocation, all O(1)
   extras (a few ns/character/rdf), one `float` per holder slot — i.e. clean by
   this procedure. It was still rejected: the value is narrow-phase
   (pre-solver), so it cannot predict the post-solver gap the query exists to
   measure, and skipping the correction reintroduced state jitter (4 flaps in
   `runTestCase69`) and, in one case, a crash. Complexity audits never authorize
   a behaviour change on their own.

## Release logging audit

Before shipping a JoltDLLMU change, check that diagnostic logging is compiled out
of Release even when its runtime condition never fired during tests. `NDEBUG` is
defined for the non-Debug CMake configuration (Release), not the Debug
configuration, so `#ifndef NDEBUG` removes diagnostics from Release while Debug
keeps them behind their runtime cap/gate.

- Wrap the whole diagnostic, including `std::ostringstream` and message
  construction, not only the `Debug::Log(...)` line. An unguarded `ostringstream`
  is still a per-rdf allocation in Release even if the callback is silent.
- Current intentional Release output in `joltc` is only the unconditional
  `std::fprintf(stderr, ...)` in `reportJobException`, which reports a job
  exception escaping the guarded job lambda. Do not silence that one.
- `reportPreallocationOverflow` is debug-only in both the logging and assert
  sense: in Release it is a no-op (apart from `(void)what;`). Do not rely on it
  producing a Release log.
- Audit recipe: search non-test `joltc` sources for
  `Debug::Log|std::cout|std::cerr|printf|fprintf|puts`, then check each hit's
  preprocessor stack rather than grepping only for `#ifndef NDEBUG` on the same
  line. Comments, `DebugLog.cpp` itself, `JoltCSharpBindings.cs`'s commented
  example callback, `JoltBindings/CppTests`, and generated/build directories are not runtime
  call sites.
- The two precedents that motivated this check: the `[LEDGE TRACE]` block in
  `BaseBattle::stepSingleChdState` (includes `ostringstream`, `Debug::Log`, and
  `GetTransformedShape`) and `BaseBattle::reportPreallocationOverflow` were both
  moved under `#ifndef NDEBUG`. If adding a new diagnostic to either area, keep
  it inside the guard.

## Cross-battle stale state (battle objects are reused)

`BaseBattle` / `FrontendBattle` / `BackendBattle` objects are created **once per scene**
(`SteamOnlineMapController.Start()`), not per battle. Every match reuses the same objects:
`BaseBattle::Clear()` runs at battle stop (`APP_ClearBattle(battle)` in
`AbstractJoltMapController.onBattleStopped()`), and `ResetStartRdf` runs when the next
battle is prepared. The client has a single battle object (the frontend `battle`); `BackendBattle`
lives only in the server's use. A member reset by neither leaks from one match into the next.

Precedent: `inactiveJoinMask` (the C# "peer is disconnected" bit) was zeroed only in the
`BaseBattle` constructor — not in `Clear()`, not in `ResetStartRdf`. After a previous
battle's disconnect (`AddDisconnectedRecord` -> `AddInactiveJoinIndexMask`) the reused
battle kept the bit, so in the next battle:

- `getOrPrefabInputFrameDownsync` prefabbed **0** for a live, holding-down peer
  (`prefabbedInputList[k] = 0` in the `inactiveJoinMask` branch) instead of
  `playerInputFronts[k]`;
- the same mask made `moveForwardLastConsecutivelyAllConfirmedIfdId(..., skippable)` /
  `moveForwardUdpLastConsecutivelyAllConfirmedIfdId` mark those ifds confirmed without the
  peer's packet (`cfd`/`ucfd` advanced without the packet), which also made
  the ifd-lag read 0 and the real arriving packet be dropped as `alreadyUdpConfirmed`;
- the host's rendered view flickered `Idle1 <-> CrouchIdle1` for the whole hold.

Fix: `inactiveJoinMask = 0u` in `BaseBattle::ResetStartRdf(WsReq*)`. Do **not** replace
the inactive branch's prefab 0 with `playerInputFronts` — a genuinely disconnected peer
must stop being predicted when its last input holds a direction.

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

A written member in none of the buckets is the stale-state suspect. Flags fed from C# are
the usual offenders: `SteamP2PSessionManager`'s `disconnectedPeerJoinIndices.Clear()` /
`ResetP2PSession` / `onLobbyEntered` clear the managed set only, never the native
`inactiveJoinMask`; any native flag fed from C# also needs a battle reset (the native
reset in `ResetStartRdf` is the reliable place — `RemoveInactiveJoinIndexMask` no-ops
outside `ROOM_STATE_IN_BATTLE`).

Audit recipe: list the fields of the three battle classes, then for each member name diff
"mentioned in the class's `ResetStartRdf(WsReq*)`", "mentioned in the class's `Clear()`
(and base `Clear()`)" and the rest; grep the rest for any write in the `.cpp`/inline
headers. Known dead declarations (no stale risk, deletable): `BaseBattle::battleDurationFrames`,
`FrontendBattle::localExtraInputDelayFrames`, `BackendBattle::elongatedBattleDurationFrames`,
`elongatedBattleDurationFramesShortenedOnce`, `lastForceResyncedRdfId`, `nstDelayFrames`.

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
