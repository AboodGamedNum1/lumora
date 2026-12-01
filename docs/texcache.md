# texcache

Texture-residency policy for the wallpaper engine: deterministic LRU admission and
replacement, pins, transactional evictions and budget updates, exact u64 accounting, at most
4096 entries. CPU metadata only: no GPU resources, I/O, clocks or threads. The binding
contract is `core/texcache/texcache.h`; this document records what was run and what was seen.

## Implementation

`entries_` is kept oldest-to-newest (LRU first, MRU last); every lookup is a linear scan
(n <= 4096). `admit` and `set_budget` run in two passes: pass 1 counts the minimal LRU-first
eviction set without allocating, so every failing status (`BadSize`, `TooLarge`,
`EntryLimit`, `PinnedPressure`) allocates nothing; pass 2 reserves exact capacity and builds
the new order before committing, so any allocation failure leaves the cache unchanged.
Needed space is computed as `budget - bytes` (never `resident + bytes`), so no intermediate
exceeds u64 range. `touch` moves an entry to MRU with `std::rotate` (allocation-free).
`erase`, `set_pinned` and `clear` do not allocate.

Complexity: `admit`, `set_budget`, `touch`, `erase`, `set_pinned` are O(n) time with
n <= 4096; `clear` is O(n); memory is O(n). All arithmetic is exact u64.

## Reference oracle

`tools/texcache_ref.py` (Python standard library only) is a state machine with a different
structure: recency is stored as per-ID integer stamps in a dict and the LRU order is derived
by sorting stamps; eviction first computes the exact prefix of smallest-stamp unpinned IDs
needed, then applies. The C++ library keeps an explicitly ordered vector and evicts inline.
Self-check: the stamp model was cross-checked against a second, list-based model over 2,000
seeded random operation streams (1 to 60 operations each over IDs including 0 and
UINT64_MAX, costs including 0 and UINT64_MAX, budgets including 0 and UINT64_MAX); final
status, evicted list, budget, resident bytes and complete ordered state matched on every
stream. Goldens (enumeration digests and tallies, trace digests and tallies) are generated
once with `python3 tools/texcache_ref.py --emit-goldens` and pasted into the test file.

## E1: exhaustive short sequences

Alphabet of 29 operations in fixed order: `admit(id, cost)` over IDs {0, 1, UINT64_MAX} and
costs {0, 1, 2, 3} (12); `touch(id)` (3); `set_pinned(id, true/false)` (6); `erase(id)`
(3); `clear()` (1); `set_budget(b)` over {0, 1, 2, 4} (4). Every sequence of length 0 to 4
is replayed from a fresh cache, for each initial budget in {0, 2, 4}.

Exact extents (computed): 732,541 sequences and 2,904,002 operation executions per initial
budget; across all three budgets 2,197,623 sequences and 8,712,006 operations. After every
operation the returned status, the evicted ID list and the complete state (budget, resident
bytes, ordered ID/cost/pin triples) feed an FNV-1a 64 chain; per-depth digests (5 per
budget) and the per-status, per-kind and eviction tallies are asserted against the goldens.
Per-status and per-kind totals per budget are in the golden block of the test file.

In-test invariants independent of the library run on every operation: resident bytes equal
the sum of costs (8,712,006 checks), resident never exceeds budget (8,712,006), IDs are
unique (8,712,006), and every evicted ID was present, unpinned, not the admit target and in
strictly increasing pre-call LRU position (one check per evicted entry, tallies asserted
against the golden eviction counts). All passed.

## E2: seeded long traces

Three seeds: 11400714819323198485, 1442695040888963407, 6364136223846793005. LCG: state =
state * 6364136223846793005 + 1442695040888963407 (mod 2^64); draw = state >> 11; the seed
is not a draw. Every step advances the LCG exactly five times in the order kind, ID, cost,
pin, budget. kind = draw % 20 (0..7 admit, 8..10 touch, 11..13 set_pinned, 14..15 erase,
16..17 set_budget, 18 clear, 19 edge). ID draw % 64: 0 selects ID 0, 1 selects UINT64_MAX,
otherwise draw % 1000. Cost draw % 64: 0 selects cost 0, 1 selects UINT64_MAX, otherwise
1 + draw % 4096. Pin = draw % 2. Budget draw indexes {0, 1, 4096, 65536, 1048576}. Each
trace starts as Cache(65536) with edge cursor 0 and alternating pin flag true. Kind 19 runs
one of seven single calls by cursor: set_budget(UINT64_MAX), set_budget(0),
admit(UINT64_MAX, UINT64_MAX), admit(0, 1), clear(), set_pinned(0, flag) (flag toggles
after this call only), set_budget(current budget). The cursor advances only on kind 19.

Per seed: 200,000 steps; the running FNV digest over every step's status, evicted list and
complete state, the per-kind and per-status tallies, the eviction total and the final
budget, resident bytes and entry count are asserted against the goldens. The same in-test
invariants as E1 run on every step (200,000 sum/bound/uniqueness checks per seed, eviction
checks per evicted entry). All passed.

## E3: directed contract coverage

Both header examples verbatim (budget 10 admission chain evicting [2]; replacement
admit(1, 7) evicting [2]; the pinned variant returning PinnedPressure with no change).
Validation precedence: BadSize before TooLarge (also on budget 0), TooLarge before
EntryLimit, EntryLimit before PinnedPressure including a full 4096-entry cache with every
entry pinned (new ID gets EntryLimit, not PinnedPressure). EntryLimit at exactly 4096 for a
new ID even when byte eviction could free a slot; replacement of an existing ID at cap is
Ok. Boundary: bytes == budget admitted, bytes == budget + 1 rejected. Minimal eviction
(only the needed LRU prefix), eviction skipping pinned entries with order preserved,
ordered multi-eviction, target never evicted, replacement preserves the pin flag and makes
the target MRU even at equal cost, failed admits leave recency untouched. set_budget:
decrease with ordered evictions, increase, same-budget no-op, shrink to 0 on an empty
cache, failing shrink leaving budget, entries and resident unchanged. touch found/missing,
repeated pin and unpin, pin on missing ID, erase NotFound/Pinned/Ok with no touch and no
eviction list, clear with pinned entries retaining the budget. ID extremes 0 and
UINT64_MAX; cost and budget values 0, 1 and UINT64_MAX, including budget UINT64_MAX with a
UINT64_MAX-cost entry followed by further admissions; resident accounting checked against
an independent sum.

## E4: strong exception safety

The test binary replaces every global new/delete variant (plain, array, nothrow, sized and
aligned forms) with a counting allocator that can be armed to throw std::bad_alloc at
allocation N. The injector is armed strictly around the single call under test on a fresh
identically built pre-state, stays armed through result construction and return, and is
disarmed before any observation or assertion. Each scenario sweeps N = 1, 2, ... until the
call completes; every throw must be std::bad_alloc and must leave budget, resident bytes,
ordered entries and pin flags byte-identical to the pre-state. For calls returning Result,
the harness captures the returned status and ordered evicted IDs and, after disarming,
compares them plus the full state against the expected return recorded from an uninjected
run of the same call on the same pre-state; the constructor and clear scenarios are
verified state-only. Harness compatibility was verified before the sweep: a Catch2 test
binary linked against the pinned project's Catch2 with the replacement active passed all 20
probe assertions under ASan and UBSan.

The injector routes aligned allocations through _aligned_malloc/_aligned_free on MSVC and
std::aligned_alloc/free otherwise, with matching nothrow and aligned delete forms; no
header or CMake changes. Replacement-allocator behavior was verified on the actual target:
ordinary and aligned zero-size helper calls return freeable non-null pointers released
with their matching helpers, an over-aligned helper request honors its alignment, a
normal C++ over-aligned object new/delete and new[]/delete[] round trip exercises the
aligned replacement operator pair with no manually invoked delete expression, and an
armed aligned allocation throws std::bad_alloc (an unexpected returned pointer is freed
with the matching helper xfree_al before the failed assertion, so a broken injector
cannot leak). The
MSVC branch was not compiled locally; it is a portability construction on the documented
MSVC allocation contract and no MSVC result is claimed.

Scenario grouping: one scenario is one distinct call on one distinct pre-state. 21
scenarios, actual measured allocation counts (each asserted in the test):

| Scenario | Allocations |
| --- | --- |
| constructor | 0 |
| admit new ID, no eviction | 1 |
| admit new ID, 2 evictions | 3 |
| admit replacement with eviction | 3 |
| admit replacement, no eviction | 1 |
| admit BadSize | 0 |
| admit TooLarge | 0 |
| admit EntryLimit | 0 |
| admit PinnedPressure | 0 |
| set_budget grow | 0 |
| set_budget shrink with 2 evictions | 3 |
| set_budget same (no-op) | 0 |
| set_budget failing shrink (PinnedPressure) | 0 |
| touch found | 0 |
| touch missing | 0 |
| set_pinned found | 0 |
| set_pinned missing | 0 |
| erase found | 0 |
| erase pinned | 0 |
| erase missing | 0 |
| clear with pinned entries | 0 |

Totals: 21 scenarios, 16 measured allocation-free, 5 allocating (2 with one allocation,
3 with three). The zero counts are measurements, not assumptions: the failing paths are
two-pass and allocate nothing, and touch, set_pinned, erase, clear and the budget fast
paths perform no allocation by construction; the sweep confirmed both.

## Mutation testing

Both sets ran the whole suite serially per mutant against the final tests above (10 cases,
12,722 assertions), built at -O1 with ASan and UBSan; 60 s wall-clock limit per mutant.

Mechanical set (operator, constant, status-code and statement-removal mutations of
texcache.cpp): 228 mutants = 39 do not compile + 16 crash (ASan or UBSan diagnostics) +
164 killed + 9 survived. 0 timeouts, 0 trip-limit aborts, 0 cost mutants.

Hand-written set (23 mutants): precedence swaps (EntryLimit vs PinnedPressure, BadSize vs
TooLarge), boundary shifts (TooLarge on >=, cap at > 4096), EntryLimit applied to
replacement, evict-one-extra, evict-target, evict-pinned, overflow-prone accounting,
failure-path recency touch, reversed eviction order, budget assigned on failed set_budget,
pin flag lost on replacement, admit not making MRU, touch not moving, erase ignoring pin,
erase adding bytes, clear resetting budget, evict-all instead of minimal, stale resident
after set_budget, pin toggling. Result: 20 killed + 3 survived. 0 crashes, 0 timeouts, 0
cost mutants.

All 12 survivors (9 mechanical + 3 hand) were rerun solo on the final suite and survived
again. 10 are equivalent and 2 carry a labelled memory-cost effect, with written
arguments:

- L55, L56, L57 (`e.id += id`, `e.bytes += bytes`, `e.pinned += ...`): the local Entry is
  value-initialized by the header's default member initializers (id 0, bytes 0, pinned
  false), so += assigns the same value as =.
- L39 (`n_evict > 0` to `>= 0`): the guarded loop also exits immediately when n_evict is 0
  (`evicted.size() < n_evict` is false), so the guard is redundant.
- L40 and L85 (`i < entries_.size()` to `<=`): the second condition `evicted.size() <
  n_evict` becomes false at the latest when the last reclaimable entry is collected, which
  happens at index size - 1 or earlier, so the widened bound is never reached.
- L47 and L91 (`- n_evict` to `+ n_evict` in `next.reserve`): all returned values and
  observable behavior are preserved, but the mutant reserves excess capacity, so the
  effect is a memory cost, not unqualified equivalence. These two are labelled
  memory-cost survivors.
- L106 (`i + 1 <` to `<=` in touch): when the entry is already last, `std::rotate` with an
  empty suffix is a no-op, so the call is equivalent.
- hm_prec_size_large (BadSize and TooLarge swapped): bytes == 0 can never exceed any u64
  budget, so both orders return BadSize for 0 and TooLarge for over-budget costs.
- hm_oflow, hm_oflow_live: the added expression is either an unused variable or the
  algebraically identical `x + bytes - bytes` (u64 wraparound preserves equality).

No survivor indicates an unchecked extent.

## Suite and timing

10 test cases, 12,722 assertions, all passed. Measured on the sanitizer build (g++ 11.4,
-O1, ASan and UBSan, serial): total 2.90 s, worst case 0.82 s (limits: 10 s total, 5 s per
case). Per-case times: E1 budget 0: 0.33 s; E1 budget 2: 0.67 s; E1 budget 4: 0.82 s;
traces (per seed): 0.12 to 0.13 s; allocation failure safety: 0.60 s; header examples and
precedence: 0.42 s; admission policy: 0.02 s; budget/pins/erase/clear/extremes: 0.02 s.
A Release (-O2) ASan and UBSan configuration of the same suite measured 2.64 s total.

Frozen files (md5):

- core/texcache/texcache.cpp 38999303e28af4c02b6e316f227ebd6e
- tests/texcache/texcache_tests.cpp 2f0b13aa09da270a2b31b8010da58034
- tools/texcache_ref.py 57d529d470acac5934530d67a655e059

## Not run

CI, MSVC, Clang, Windows and Android were not run locally; nothing is claimed for them.
All evidence above is local CPU policy unit-test software evidence (g++, ASan and UBSan),
not GPU or hardware evidence. Release-mode timings beyond the single -O2 measurement above
were not taken. The mutation sets ran on the final tests only; both sets ran serially.
