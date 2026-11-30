# sparsek: ranking of the k-subsets with every two elements at least g apart

Code: `core/sparsek/sparsek.cpp` (contract in `core/sparsek/sparsek.h`, untouched). Tests: `tests/sparsek/sparsek_tests.cpp`. Reference: `tools/sparsek_ref.py`. Evidence label: unit tests only. All runs below are local (g++ -O1 with AddressSanitizer and UndefinedBehaviorSanitizer, one core), not CI.

## Order

Ranks follow the numeric order of the masks: the highest set bit dominates. The header examples pin it: for n 8, k 3, g 3 the masks in rank order are 0x49, 0x89, 0x91, 0x92. The tests also pin the first mask (elements 0, g, 2g, ...) and the last mask (elements packed against n - 1) of every large triple.

## Method

- Compression: element j of a valid subset (j = 0 the lowest) maps to c_j = e_j - j(g - 1). The valid subsets are exactly the plain k-subsets of {0, ..., t - 1} with t = n - (k - 1)(g - 1), and numeric order is preserved.
- Shape guard: no valid subset exists when n < k + (k - 1)(g - 1). That bound is at most 64 + 63 * 63 = 4033, exact in u32. Otherwise t is at most 64.
- One per-call table `u64 c[65][65]`, rows 0 to t and columns 0 to k, with c[i][0] = 1 and c[i][j] = c[i-1][j-1] + c[i-1][j] (0 for i = 0). Every cell read is written first, and every entry is at most C(64, 32) = 1832624140942590534, so nothing wraps. Only the rows and columns needed are filled, and reads stay inside the triangle.
- count = c[t][k] (1 for k = 0, 0 when the shape guard fails; t can be negative in the header formula, here the guard fires first and no subtraction wraps).
- rank = the sum over the set bits (ascending, counter j) of c[i - j(g - 1)][j + 1].
- unrank: for j from k down to 1, take the largest compressed element e with c[e][j] at most the remaining rank, subtract, and set bit e + (j - 1)(g - 1).
- next: the lowest element that can move up by one (gap to the element above is more than g, or it is the top element and not at n - 1) moves up by one, and the lower elements return to 0, g, 2g, ... None gives NoNext. k = 0 gives NoNext.
- Check order is the header order. Nothing is written to `*out` on a failure.

## No wrap, no shift by 64

- Every shifted position is below n and n is at most 64, so every shift amount is at most 63. `mask >> n` is evaluated only for n below 64.
- The tests check (64, 32, 1), (63, 32, 1), (64, 21, 3), (64, 22, 3), and every n with k 56 to 64 and every g, and every k with g 56 to 64, including k = 64 and g = 64 (count 0, RankTooLarge, BadMask).

## Reference and what is shared

`tools/sparsek_ref.py` counts with a position DP (f[L][r][b], b blocked positions), ranks and unranks most significant position first, and has no successor rule (next is unrank(rank + 1)). It uses Python integers. Shared with the library: the lexicographic block counting idea, and the count formula C(t, k) as a second check of the DP. The in-test Pascal table shares the Pascal recurrence with the library, so the independent count evidence is the reference digest. The digests (FNV-1a style over whole 64-bit values) were computed once, by the reference, and pasted into the tests. They were not changed afterwards.

## Extents

Counts are exact and come from the reference and the tests.

- A: all 270,400 triples (n 0 to 64, k 0 to 64, g 1 to 64). 16,080 positive (4,160 with k = 0 and 11,920 with k at least 1), 254,320 zero (249,883 with t < 0 and 4,437 with 0 <= t < k). 1,011 distinct counts. 337 triples with k at least 1 and count 1. The maximum C(64, 32) occurs only at (64, 32, 1).
- U: n 0 to 12, k 0 to 14, g 1 to 64, every mask below 2^(n + 1): 15,726,720 (mask, triple) cases, in exclusive classes: 15,500 valid, 7,863,360 with a bit at n or above, 7,339,136 with the wrong bit count, 508,724 with a gap violation. 1,756 triples with count at least 1.
- B: n at least 13 and 1 <= count <= 100,000: 11,416 triples, 30,866,553 words walked by a depth-first oracle with exact-fit pruning, no counts, no library rank or unrank. Each word is re-tested with a plain popcount and distance test. Checks: order strictly increasing, popcount, the last word, the library next against the oracle, walk length equal to the count. Round trips (rank and unrank) at index 0, count - 1 and every 64th index: 497,290 distinct (n, k, g, index).
- C: n at least 13 and count above 100,000: 2,908 triples, 16 ranks each (anchors 0, N - 1, 1, N - 2 and 12 xorshift draws, duplicates rejected), 46,528 ranks.
- D: 12 triples (64,32,1), (64,31,1), (64,33,1), (64,30,1), (64,34,1), (64,28,1), (64,36,1), (64,24,1), (64,40,1), (63,32,1), (63,31,1), (62,31,1), 20,000 ranks each, 240,000, disjoint from C. All 232 triples with count above 10^15 have g = 1; D takes the 12 listed.
- E: 1,370,383 carry cases (277,666 with j = 0, 277,666 with j = k - 1, 1,092,717 with j >= 1; the j = 0 and j = k - 1 sets overlap for k = 1). Expected masks come from the carry description in the test, plus validity, larger, and rank(next) = rank(mask) + 1. The j >= 1 cases are the ones where a lower element is rejected for the distance rule while a higher one is accepted. The top position n - 1 never takes the carry (tallied as zero cases). k = 0 and k = 1, g = 1 and the last mask of every triple are covered by extents F and A.
- F: errors and null outputs with n, k, g in {0, 1, 2, 63, 64, 65, 4294967295}, sentinels, k = 0, k = 1, g = 1, k above n, bit n, n = 64, first and last of all 16,080 positive triples, one before last for the triples with count at least 2, RankTooLarge at count, at 2^64 - 1 and at count + 1, all header examples.

Every Pascal entry is at most C(64, 32), checked in a test.

## Local run (g++ -O1, ASan and UBSan, serial)

34 test cases, 1,244,439 assertions, all passed, about 15.7 s in total. The slowest case is extent E with g = 1 (4.4 s). The limits are 60 s total and 15 s per case.

## Mutation report

Harness: single-site mechanical edits of the code part of `sparsek.cpp` (operators, constants, result codes, statement removal), 353 mutants, and 64 handwritten mutants (need guard, negative t, k = 0 and k = 1 paths, g = 1, order direction, n = 64 top-bit test, Pascal recurrence and rows, the c_j shift, unrank direction, next rule and reset, check order, write on failure, and two cost variants). Whole suite per mutant, serial, one core. A mutant is exclusive in one class:

- Mechanical: 30 do not compile, 60 crash under the sanitizers or abort a test run, 250 killed by a failed check, 1 step-limited (loop counter limit, non-termination not proven: removal of `++j` in next), 12 survived.
- Handwritten: 47 killed, 8 crashed, 9 survived (7 equivalent, 2 cost variants).

All 21 survivors were rerun solo on the whole suite and survived again. The step-limited mutant was rerun and tripped again.

Equivalence arguments:

- `!= 0` replaced by `> 0` and `== 0` replaced by `<= 0` on unsigned values (L32, L35, L48, L67, L77, L89, L90, L116, L120: nine mechanical survivors) are the same predicate for unsigned operands.
- L18 `*t += n - span`: `t` is initialised to 0 by every caller, so `+=` equals `=`.
- L26 `i <= 0u` instead of `i == 0u`: unsigned, same predicate.
- L106 removal of `cc = e` in unrank: after the subtraction the remaining rank is below C(e, j - 1), so the next greedy search starts above its answer and the loop lands on the same element.
- need guard `n + 1 < k + span` and `n < span` (handwritten): for n in the gap the table is built with t below k and c[t][k] is 0, so count is 0, unrank is RankTooLarge, and no valid mask exists for rank or next. Only n below span would wrap, and both variants still return there. The reordered guard (t_signed_wrap) has the same effect.
- `count` with `k == 1 ? n : c[t][k]`: for k = 1, t = n and c[n][1] = n.
- Pascal c[64][0] set to 2: that cell is never read (row 65 does not exist).
- next with a k = 1 shortcut: the general rule gives the same mask.
- `*out = 0` before the final success in rank: every failure path is already behind it.

Cost variants (own class, not counted as killed or equivalent): filling the whole 65 x 65 table in count, and a restart of the unrank search from t on each step. Neither changes any result, and the tests have no timing assertion, so both survive. Paired back-to-back timing of the extent D cases (two rounds): baseline 3.39 s and 3.41 s, full table in count 2.87 s and 2.89 s, linear restart 3.43 s and 3.44 s. The full-table variant only changes `sparsek_count`, which extent D calls once per triple, so the 0.5 s gap is binary layout noise, not the variant. The linear restart is within 1 percent.

## Frozen files (md5)

- core/sparsek/sparsek.cpp 2d24ce2182f0ce2db0209df16e6a5e44
- tests/sparsek/sparsek_tests.cpp 0463657ab85a86d28127b81739473b5d
- tools/sparsek_ref.py 973c635cba532f98db317475af9debd7

## Not run

CI (13 checks), MSVC, Clang, Windows, Android, a release-mode (-O2) local run, and non-sanitized timings. The mutation harness script is not committed.
