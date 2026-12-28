# Time-complexity / allocation audit of a diff

Run this before calling any engine change done, and whenever asked "did
something get slower?" or "did HEAD add complexity over the remote tip?".
The question to answer is not "is this line fast?" but **"what does this line
multiply by, per RenderFrame?"**.

1. **Scope the diff against the remote tip of the current branch**, not against
   the previous local commit (that hides stacked local work):

   ```bash
   git fetch origin
   git log --oneline origin/$(git rev-parse --abbrev-ref HEAD)..HEAD
   git diff --stat origin/$(git rev-parse --abbrev-ref HEAD)..HEAD -- JoltDLLMU/JoltBindings/joltc
   git diff origin/$(git rev-parse --abbrev-ref HEAD)..HEAD -- JoltDLLMU/JoltBindings/joltc | grep '^+'
   ```

   Keep the vendored `JoltDLLMU/joltphysics_v5.3.0/` out of the comparison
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
   git diff origin/HEAD..HEAD -- JoltDLLMU/JoltBindings/joltc | grep '^+' | grep -nE \
     'new |malloc|free\(|push_back|emplace|reserve\(|insert\(|erase\(|\.clear\(\)|ClearAndKeepMemory|\
   std::unordered|JPH::Unordered|LockFreeHashMap|std::sort|std::string|ostringstream|\
   find\(|count\(|\.at\(|GetTransformedShape|CollideShape|CastShape|GetWorldSpaceBounds|Debug::Log'
   ```

   - `new`/container growth/**any `std::unordered_*` clear+insert** in a per-rdf
     site is a defect: `std::unordered_set::clear()` frees one node per element
     and each `insert` allocates one, i.e. two heap operations per entry per
     frame. Preallocate (vectors sized in the ctor) or use one contiguous block
     reset without reallocating (for example `JPH::HashTable::ClearAndKeepMemory()`,
     or Abseil `erase(begin(), end())`).
     The per-rdf `transientUdTo*` tables use `ReusableHashMap`/`ReusableHashSet`
     from `joltc/ReusableBattleContainers.h`, thin wrappers over
     `absl::flat_hash_map` / `absl::flat_hash_set`. Their `clear()` uses
     `erase(begin(), end())` because Abseil's plain `clear()` releases the backing
     array at capacity >= 128. Keep them off node-based maps in the frame loop.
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
   `cmakeout/win64/Release/FrontendTest.exe` (Release build directory configured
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

# Release logging audit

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
  example callback, `CppTests`, and generated/build directories are not runtime
  call sites.
- The two precedents that motivated this check: the `[LEDGE TRACE]` block in
  `BaseBattle::stepSingleChdState` (includes `ostringstream`, `Debug::Log`, and
  `GetTransformedShape`) and `BaseBattle::reportPreallocationOverflow` were both
  moved under `#ifndef NDEBUG`. If adding a new diagnostic to either area, keep
  it inside the guard.
