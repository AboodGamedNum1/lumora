# ipart: ranking of the integer partitions of n into k parts, each at most m

Code: `core/ipart/ipart.cpp` (contract in `core/ipart/ipart.h`, untouched). Tests: `tests/ipart/ipart_tests.cpp`. Reference: `tools/ipart_ref.py`. Evidence label: unit tests only. All runs below are local (g++ -O1 with AddressSanitizer and UndefinedBehaviorSanitizer, one core), not CI.

## Layout and order

A partition of n into exactly k parts, each from 1 to m, is a byte array parts[0], ..., parts[k - 1] with parts[0] >= parts[1] >= ... >= parts[k - 1]. n, k and m are at most 32 and m is at least 1. Ranks follow the lexicographic order of the part sequence, parts[0] dominant, smaller first, ranks 0 to P(n, k, m) - 1 with no gaps. k = 0 has exactly one partition, the empty one, when n = 0, and none when n is above 0. The check order is the header order: NullArgument, BadArgument (n or k or m above 32, or m = 0), BadParts (a part outside 1..m, increasing parts, a wrong sum; k = 0 valid only for n = 0), RankTooLarge (rank at least P(n, k, m), so any rank when the count is 0), NoNext at the last partition. Nothing is written on a failure; for next the array is left unchanged.

## Method

- One per-call table w[kk][mm][nn], a u32 for 0 <= kk, mm, nn <= 32. w[kk][mm][nn] = P(nn, kk, mm), the number of partitions of nn into exactly kk parts of at most mm.
- The fill is the recurrence P(nn, kk, mm) = P(nn, kk, mm - 1) + P(nn - mm, kk - 1, mm) (no part equal to mm, or at least one part equal to mm) with the base w[0][mm][0] = 1. Only reachable cells are filled: kk at least 1, mm at least 1, kk <= nn <= min(n, kk * mm). Each recurrence term is read only when its cell is reachable; an infeasible term is 0. Cells outside the reachable area are never filled and never read.
- count = w[k][m][n], read through a feasibility guard (0 when k = 0 with n above 0, when n is below k or when n is above k * m).
- rank: walk the parts. At position i with rp parts left and remaining sum n, every smaller first part a from ceil(n / rp) to parts[i] - 1 adds its completions w[rp - 1][a][n - a]. The cap min(previous part, m) is tracked; the walk only reads reachable cells.
- unrank: the greedy walk with the same table, the smallest feasible first part whose completion count exceeds the remaining rank.
- next: table-free. The changed position is the rightmost i with parts[i] + 1 at most min(parts[i - 1], m) (m at i = 0) whose shorter tail stays feasible (the tail sum minus 1 between left and left * (parts[i] + 1), left the parts after i). The tail is then refilled lex-smallest by the ceil(remaining / parts left) rule per position. No position gives NoNext.

## Table bound, fill area, integer rules

- Every entry is a partition count with nn, kk, mm at most 32, so it is at most P(32, 8, 32) = 919 (the largest count over the whole space, measured over all triples). A u32 holds every entry. Nothing wraps.
- The table is 33 * 33 * 33 u32 = 35,937 entries = 143,748 bytes, the only local array of the library, below 300,000.
- No floating point, no libm, no 128-bit types, no allocation, no recursion, no global state, no static or constexpr tables. The code has no shifts at all beyond byte indexing, so no shift by 64 happens. No unsigned difference is compared with zero.

## Reference and what is shared

`tools/ipart_ref.py` (stdlib only) enumerates the partitions directly in lexicographic order by first-part recursion (the smallest feasible first part first, the tail capped by the part above). The rank of a partition is its position in the enumeration, unrank is indexing it, count is its length, next is the successor element. This is a different method from the library: no completion sums, no table. Its self check verifies the header examples, the conjugate-partition identity P(n, k, m) - P(n, k, m - 1) == P(n, m, k) - P(n, m, k - 1) for every n, k, m in 1..32, and the population totals. Shared with the library, disclosed: the first-part feasibility bounds ceil(n / k) <= a <= min(m, n - (k - 1)) and the cap by the previous part. The in-test oracles are also enumeration (a separate small generator) plus a validity predicate re-derived from the contract. The digests in the tests were computed once from the reference (FNV-1a 64 over the partition stream per case: for every (n, k, m) in ascending n, k, m, for every partition in order, the bytes n, k, m and then the part bytes) and are fixed goldens. No library count, rank, unrank or next is used inside any oracle.

## Extents

Counts are exact and come from the code.

- A: all 34,848 testable triples (n 0 to 32, k 0 to 32, m 1 to 32). 15,323 positive, 19,525 with count 0, 1,039,623 partitions in total, the maximum 919 at (32, 8, m) for m 25 to 32. m = 0, m = 33, n = 33, k = 33 and 4294967295 for every argument are rejected as BadArgument with the output untouched.
- U: exhaustive over all 1,039,623 partitions of the 15,323 positive triples. Per partition: unrank gives the exact oracle bytes, rank gives the oracle index, next gives the oracle successor, rank(next) = rank + 1 by a direct call, and NoNext at every last partition. The first, the last and the last-but-one partition of every positive triple are covered because every partition is covered. The extent runs as 8 cases by triple range, the approved time-limit split, not a reduction: n 0 to 20 (71,746 partitions), n 21 to 24 (115,261), n 25 to 27 (178,665), n 28 to 29 (195,341), n 30 (130,369), n 31 (157,651), n 32 with m 1 to 16 (58,777), n 32 with m 17 to 32 (131,813). The ranges are disjoint and a tally case asserts the counts add up to 1,039,623. Each case also recomputes its FNV digest and checks the gold constant.
- BadParts: an exhaustive small grid, n 0 to 12, k 0 to 4, m 1 to 6, every array of k bytes with each value 0 to m + 1 (k = 0 is the empty array): 133,640 arrays, 323 accepted, 133,317 rejected, rank and next both checked against an independent validity predicate, the output and the array untouched on every rejection. Plus a labelled seeded sample over the full grid (n, k 0 to 32, m 1 to 32, bytes 0 to 33, xorshift64 with the pinned seed 0x9E3779B97F4A7C15): 20,000 arrays, 33 accepted, 19,967 rejected. The sample is not exhaustive and is never called exhaustive.
- E: the class of a successor case is the first position whose byte changes under next, an ordered classification, first match wins (the first differing position is unique, so the classes do not overlap; there are no overlapping flags). Exhaustive over all 1,039,623 partitions: 15,323 NoNext (one per positive triple) and 1,024,300 moved. Per class: position 0: 85,579; 1: 213,390; 2: 280,990; 3: 230,147; 4: 131,853; 5: 56,915; 6: 19,281; 7: 5,078; 8: 978; 9: 89. Classes 10 to 31 are EMPTY. A change at position i needs parts[0..i - 1] >= parts[i] + 1 >= 3 and a constant tail of at least one part equal to parts[i] >= 2, so n >= 3i + 4, which is impossible for i >= 10 with n at most 32. A test asserts the per-class counts and that the classes add up to the moved count.
- F: every header example (count, rank, unrank, next, NoNext, BadParts, RankTooLarge), the boundaries (n = 32 with k = m = 32, m = 1, k = 1, k = n, k above n, n = 0, k = 0, m = 0 always BadArgument, 33 and 4294967295 for every argument of every function), null pointers for every function including k = 0, a null pointer winning over BadArgument in every function, and canary bytes asserting the output and the arrays are untouched on every failure path.

## Local run (g++ -O1, ASan and UBSan, serial, one case at a time in declaration order)

14 test cases, 76 assertions, all passed, 31.71 s in total (32.22 s in the first measurement). The limits for this scope are 40 s in total and 10 s per case. Per case: A 0.63; U n 0 to 20 0.85, n 21 to 24 2.25, n 25 to 27 4.52, n 28 to 29 5.94, n 30 4.38, n 31 5.63, n 32 m 1 to 16 1.34, n 32 m 17 to 32 5.94; BadParts grid 0.04, seeded sample 0.03; E 0.60; F 0.02. The per-call fill plus count at (32, 8, 32), the worst box, is 13.4 us (measured in the paired harness below). A single U case over the whole space does not fit the 10 s per-case limit, which is why U runs as the 8 approved cases.

## Mutation report

Harness: single-site mechanical edits of the code part of `ipart.cpp` (operators, constants, result codes, statement removal), 340 mutants, and 38 handwritten mutants (the recurrence, the bases, the feasibility guards, the cap min(previous, m), the ceil refill, the scan direction, the + 1 change, the table bound, the check order, the parts checks, writes on failure). Whole suite per mutant, serial, one core, declaration order. Loops carry a trip counter.

- Mechanical: 42 do not compile, 20 crash under the sanitizers, 5 abort on the harness loop counter (3,000,000 iterations of one loop; an instrumentation abort, not a proof of non-termination), 243 killed by a failed check, 1 timeout, 29 survived.
- Handwritten: 1 crashed (the table bound 33 -> 32 trips AddressSanitizer), 29 killed, 8 survived.

The timeout mutant (a 60 s wall-clock timeout in the timeout class, not a kill) widens the fill bound from min(n, kk * mm) to kk * mm when kk + mm <= n. Rerun solo at a 115 s limit it passed the whole suite. It is equivalent but slower: the extra cells it writes are overwritten before any read or never read, and every cell the algorithms read holds the same value (fill order argument; the indices stay inside the array).

The handwritten set found one real test gap: no case combined a null pointer with a bad argument, so a check-order mutant in count survived. The F extent now checks that a null pointer wins over BadArgument in all four functions, the full suite was rerun after that test edit (all passed), and the 9 mutants that had survived so far were rerun solo on the new suite: the check-order mutant is killed, the other 8 survived again. The whole handwritten set was then rerun, whole suite serial per mutant, on the final test file with identical outcomes (29 killed, 1 crashed, 8 survived), so every handwritten mutant ran on the final tests. The whole mechanical set ran after the test edit, so every mechanical mutant also ran on the final tests.

All 37 survivors were rerun solo on the whole suite and survived again, deterministically. Each survivor is in exactly one class: 36 equivalent, 1 cost, 0 unchecked-extent. No survivor differs from the library only outside the checked sets, so there is no unchecked-extent survivor and no witness array.

Equivalence arguments:

- `== 0` replaced by `<= 0` on unsigned k, n, tail and ii: the same predicate.
- Table bound 33 -> 34 and the index term `+ nn` -> `- nn`: the table is larger than needed in the first, and the second is still injective over the used cells (each row occupies a disjoint index window), so both are bijective relayouts with identical values.
- The rank cap (`if (parts[i] < cap)` and the `a <= cap` loop bound): parts are not increasing, so a < parts[i] <= cap always; the guard is always true and the tracked cap is provably redundant. Any change to it, including `cap += parts[i]`, is equivalent.
- The unrank upper bound and cap (hi from min(cap, n - (rp - 1)) and the `a < cap` update): the greedy walk always selects at or before the true first part, which lies inside the feasible bounds, so a wider bound never reaches an extra cell and a changed cap only widens later bounds. Includes the boundary-shifted comparison mutants on the same line.
- `tail == 0` dropped or rewritten: the tail is 0 only at the last position, where left = 0 makes the s guard reject; `tail == 1` continues anyway because s = 0 < left = 1. `s > left * (parts[i] + 1)` rewritten with + 0, + 2 or >=: the tail parts are at most parts[i], so s <= left * parts[i] - 1 and the clause is never true; equality with left * (parts[i] + 1) is unreachable.
- The refill clamps (`if (a > c2) a = c2;` and `if (a < c2) c2 = a;`): ceil(rem / l) <= c2 holds by the refill invariant, so the first clamp never binds and the second always fires with the same value; changes inside them, including `a += c2` and `c2 += a`, are dead.

Cost mutant, measured paired back-to-back against the baseline built the same way (ASan and UBSan, -O1), ipart_count(32, 8, 32), 20,000 calls, best of 7, alternating: baseline 13,351 to 13,458 ns per call, the fill-bound-widening mutant fill_hi_n_cost 16,127 to 16,960 ns per call, about 21 to 26 percent slower, identical results (the accumulator matches). The suite would still fit the limits with this mutant; the library keeps the tighter bound.

## Frozen files (md5)

- core/ipart/ipart.cpp 9318faf2164a5d1490e2224cdcb420c3
- tests/ipart/ipart_tests.cpp 0f163f743ec80f2543621932cbc528d1
- tools/ipart_ref.py 22cd3a642d3fe7b6a9d25b734a4daee4

## Not run

CI (13 checks), MSVC, Clang, Windows, Android, a release-mode (-O2) local run of the suite, a memory sanitizer run, and non-sanitized timings. The mutation harness and the paired cost harness are not committed.
