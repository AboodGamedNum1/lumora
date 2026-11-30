# mahon: ranking of the permutations of n elements with exactly k inversions

Code: `core/mahon/mahon.cpp` (contract in `core/mahon/mahon.h`, untouched). Tests: `tests/mahon/mahon_tests.cpp`. Reference: `tools/mahon_ref.py`. Evidence label: unit tests only. All runs below are local (g++ -O1 with AddressSanitizer and UndefinedBehaviorSanitizer, one core), not CI.

## Layout and order

A permutation of {0, ..., n - 1} with exactly k inversions is a byte array perm[0], ..., perm[n - 1]; an inversion is a pair i < j with perm[i] > perm[j]. n is at most 16 and k at most 120 = 16 * 15 / 2. Ranks follow the lexicographic order of the sequence, ranks 0 to M(n, k) - 1 with no gaps, M(n, k) = 0 for k above n(n - 1) / 2. n = 0 has one permutation, the empty one, with 0 inversions. The check order is the header order: NullArgument (any pointer, even when n = 0), BadArgument (n above 16 or k above 120), BadPerm (not a permutation of 0 to n - 1 or a wrong inversion count; n = 0 valid only for k = 0), RankTooLarge (rank at least M(n, k), so any rank when the count is 0), NoNext at the last permutation. Nothing is written on a failure; for next the array is left unchanged.

## Method

- One per-call table T[m][c] = M(m, c) for 0 <= m <= n and 0 <= c <= k, filled by the recurrence M(m, c) = sum_{j=0..min(m-1,c)} M(m - 1, c - j) with prefix sums over the previous row, one subtraction per cell. Base: T[0][0] = 1, T[0][c > 0] = 0.
- count = T[n][k].
- rank: walk the positions. At position i, placing value v creates as many new inversions as there are still-unused values below v; every smaller unused candidate v adds its completions T[rem][k - inv - below], with rem the positions after i, inv the inversions contributed by earlier positions, below the unused values below v.
- unrank: the inverse walk, the smallest candidate whose completion count exceeds the remaining rank; the remaining inversion budget decreases by below at each choice.
- next: rank, compare rank + 1 with the count, unrank(rank + 1). Computed into a local buffer and copied out only on success, so the array is unchanged on every failure.

## Table bound, fill area, integer rules

- The largest count is M(16, 60) = 738,680,521,142, so every table entry fits a u64. Prefix sums stay inside one row, so they are bounded by the row sum n! <= 16! = 20,922,789,888,000. Rank and unrank accumulations are sums of table entries totalling at most M(n, k) - 1. Every intermediate is below 2^45, far under 2^64 = 18,446,744,073,709,551,616. Nothing wraps.
- The table is 17 * 121 u64 = 16,496 bytes, the only large local array, below 300,000.
- No floating point, no libm, no 128-bit types, no allocation, no recursion, no global state, no static or constexpr tables. The code has no shifts at all beyond array indexing, so no shift by 64 happens. No unsigned difference is compared with zero; every subtraction is guarded (k - inv - below only when inv + below <= k, rem_k - below only when rem_k >= below, prefix[c] - prefix[c - m] only when c >= m).

## Reference and what is shared

`tools/mahon_ref.py` (stdlib only) uses three methods, each different from the library's prefix-sum recurrence: (a) counts by polynomial multiplication of (1 + x + ... + x^(i-1)) with exact Python integers; (b) direct itertools enumeration with inversion counts by definition for n <= 9, ranks by enumeration order; (c) greedy constructions with no counting at all: first and last word of a cell by feasibility, and the successor by rightmost-bump plus greedy refill, using that cross inversions between a fixed prefix and the suffix multiset depend only on the multiset. The reference rank and unrank walk positions with the polynomial counts. The self check validates every word at n 0 to 9 (409,114 words: rank, unrank, next, first, last against enumeration), the sampled-rank cross-checks at n 10 to 16, and the walk cells' first and last words. Shared with the library, disclosed: the positional-walk idea (a candidate's new inversions are the unused values below it) and the recurrence semantics of M(n, k); no code is shared. The E6 constructed arrays are built by the greedy construction and cross-checked against the counting unrank inside the reference. The digests and tables in the tests were computed once from the reference (`--emit-goldens`) and are fixed goldens: the full count table, the census for n 0 to 9, the walk digests (FNV-1a 64 over the word bytes in walk order per cell), the sampled words with their successors, and the constructed next arrays. No library count, rank, unrank or next is used inside any oracle.

## Extents

Counts are exact and come from the code and the reference.

- Counts: all 2,057 cells (n 0 to 16, k 0 to 120) checked against the reference table; k = 121, n = 17 and n = 4294967295 rejected as BadArgument with the output untouched. The count table is anchored independently: enumeration for n <= 9, polynomial multiplication for n 10 to 16.
- Exhaustive sweeps, every permutation of n 0 to 9, split by n range under the approved time-limit split, not a reduction: n 0 to 8 (46,234 words) and n 9 (362,880 words), tallies asserted. Per word: rank equals the word's index inside its (n, k) cell in lexicographic order, unrank inverts it, next of the previous word of the cell yields it, and the last word of every cell gives NoNext with the array unchanged. Per-cell word counts equal the golden table.
- n 10 to 16, where M(16, 60) = 738,680,521,142 rules out enumeration: 567 cells = 140 walk cells with 0 < M(n, k) <= 100,000 plus 427 sampled cells with M(n, k) > 100,000. Walk cells: all 2,031,488 words walked end to end from unrank(0) by next, one FNV-1a 64 digest per cell against the greedy successor walk of the reference, word count equal to M(n, k), NoNext at the end. Per n: 10: 30 cells, 565,156 words; 11: 24, 396,994; 12: 20, 238,966; 13: 18, 198,824; 14: 18, 330,850; 15: 16, 201,826; 16: 14, 98,872. Sampled cells: ranks {0, M - 1} plus 3 draws from a 64-bit LCG (state = 6364136223846793005 * state + 1442695040888963407 mod 2^64, seed 0x9E3779B97F4A7C15, one output per draw, rank = output mod M, cells in ascending n then k), duplicates and hits of 0 or M - 1 dropped (none occurred): 427 cells, 2,135 ranks, 5 per cell. Per rank: unrank against the reference word, rank round trip, and next against the reference successor word (1,708 rows) or NoNext (427 rows, one per cell, array unchanged).
- Errors and boundaries: every header example verbatim; null pointers for every pointer argument of every function, including n = 0, and null winning over BadArgument; n = 17, k = 121, n = 4294967295; BadPerm for a value twice, a value at least n (including 16 at n = 16), a wrong inversion count, n = 0 with k = 1, and duplicated values with a matching inversion count; RankTooLarge at exactly M(n, k), at M(n, k) + 1 and at any rank when the count is 0; NoNext at the last word; sentinel bytes asserting nothing is written on every failure path; unrank run over 0x00-filled and 0xFF-filled output buffers giving identical results (unrank never reads the output array); mahon_count called with a nonzero preset in the output slot.
- E6, the changed-position census of next: the class of a transition is the first position whose byte changes. Exhaustive for every positive cell n 0 to 9: per-position counts against the golden census from enumeration, each cell's census summing to M(n, k) - 1, positions n - 2 and n - 1 asserted zero in every cell (a 2-element suffix has only its swap, which changes the inversion count by exactly 1, so no k-preserving successor starts there; a 1-element suffix is forced). Example cell (5, 4): position 0: 4, 1: 8, 2: 7, summing to 19 = 20 - 1. At n 10 to 16: 231 constructed arrays, one per nonempty position at k = 1, k = floor(n(n - 1) / 4) and k = n(n - 1) / 2 - 1 (the nonempty positions are exactly 0 to n - 3 at all three k, 3 * (n - 2) per n, summed over the 7 values of n), each built by the reference's greedy construction, cross-checked against the counting unrank, checked against mahon_next, and its changed position asserted.

## Local run (g++ -O1, ASan and UBSan, serial, one case at a time in declaration order)

14 test cases, 4,505,696 assertions, all passed, 16.63 s in total (16.70 s in a repeat). The limits for this scope are 40 s in total and 10 s per case. Per case: sweep n 0 to 8: 0.33; sweep n 9: 3.33; walks n 10: 2.20, n 11: 1.90, n 12: 1.39, n 13: 1.42, n 14: 2.83, n 15: 2.07, n 16: 1.20; sampled ranks: 0.06; counts: 0.01; header examples, errors, constructed next: under 0.01 each. The E3 walk over all 140 cells in one case measured 12.92 s, above the per-case limit, which is why the walk runs as 7 cases by n; the walk cells' tally (140 cells, 2,031,488 words) is asserted per case.

## Mutation report

Harness: single-site mechanical edits of the code part of `mahon.cpp` (operators, constants, result codes, statement removal), 239 mutants, and 40 handwritten mutants (the recurrence window and prefix off-by-ones, the table bounds shrunk by one, the base row, the rank and unrank walks, the validity checks, the null order, the rank + 1 step of next, the NoNext boundary, writes on failure). Whole suite per mutant, serial, one core, declaration order. Loops carry a trip counter.

- Mechanical: 35 do not compile, 12 crash under the sanitizers, 179 killed by a failed check, 13 survived. 0 harness-loop aborts, 0 timeouts.
- Handwritten: 38 killed, 2 survived. 0 crashes, 0 aborts, 0 timeouts.

The sets found two real test gaps, both closed before the final runs: no case preset a nonzero value in the count output slot (a mechanical `*out =` to `*out +=` mutant survived), and no BadPerm case had duplicated values with a matching inversion count (a handwritten duplicate-accepting mutant survived). After the test edits the full suite was rerun (all passed) and BOTH sets were rerun whole-suite serial per mutant on the final test file; the figures above are the final-test runs, and the two gap mutants are killed. Every mutant of both sets ran on the final tests.

All 15 survivors were rerun solo on the whole final suite and survived again, deterministically. Each survivor is in exactly one class: 15 equivalent, 0 cost, 0 unchecked-extent.

Equivalence arguments:

- Table one column or one row larger than needed (kMaxK + 2, kMaxN + 2): dead space; loops and indices stay within k <= 120 columns and n <= 16 rows.
- `(c == 0u)` to `(c <= 0u)`: the same predicate on unsigned c.
- `used[x] = true` to `used[x] += true` (three sites): every slot is written at most once before any read of it; the duplicate check in valid_perm reads the slot before a second write could happen, and rank and unrank mark each value at its single choice.
- Outer inversion loop `i < n` to `i <= n`: the extra iteration's inner loop starts at n + 1 and never executes; perm[n] is never read.
- Inner inversion loop from `j = i + 1` to `j = i`: the added pair (i, i) compares perm[i] > perm[i], always false.
- `perm[i] > perm[j]` to `>=`: the first loop of valid_perm has already rejected duplicate values before the inversion loops run, so i != j implies distinct values and the two predicates agree.
- The rank guard `if (inv + below <= k)`, narrowed to `< k` (mechanical) or dropped (handwritten): for a validated permutation with k inversions, every scanned candidate v < perm[i] has below(v) < below(perm[i]), since v itself is unused and below perm[i]; so inv + below(v) <= inv + below(perm[i]) - 1 <= k - 1 and the guard is always true. rank_of runs only after validation.
- unrank outer loop `i < n` to `i <= n`: at i = n all n values are used, every candidate is skipped, the table is never indexed.
- unrank candidate loop `v < n` to `v <= n`: the scan always breaks at an unused candidate below n (rank below the total count guarantees a choice), so v = n is never reached and used[n] is never read, including at n = 16.
- unrank ternary else value 0 to 1: the else branch (rem_k < below) is never executed. Scanned candidates are examined in ascending v with nondecreasing below; every candidate examined before the choice is smaller than the choice, so its below is below the choice's below, which is at most rem_k; the choice itself has rem_k >= below, or its count would be 0 and it could not be chosen. A value the else branch would produce is never produced.
- Table build moved before the BadPerm check in mahon_rank (handwritten): the build is a pure local computation with no side effects and the observable check order NullArgument, BadArgument, BadPerm is unchanged.

## Frozen files (md5)

- core/mahon/mahon.cpp f6559e00c6af41ba44aa5820639134f5
- tests/mahon/mahon_tests.cpp 2eb14457ba81b92617bd4d15377fa7c5
- tools/mahon_ref.py 2b318ddcec6ef234b9942d8f4f8dee3e

## Not run

CI (13 checks), MSVC, Clang, Windows, Android, a release-mode (-O2) local run of the suite, a memory sanitizer run, and non-sanitized timings. The mutation harness is not committed.
