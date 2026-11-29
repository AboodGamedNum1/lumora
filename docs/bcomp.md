# bcomp: ranking of the bounded compositions

Code: `core/bcomp/bcomp.cpp` (contract in `core/bcomp/bcomp.h`, untouched). Tests: `tests/bcomp/bcomp_tests.cpp`. Reference: `tools/bcomp_ref.py`. Evidence label: unit tests only (local, gcc 11.4.0 with `-O1` and ASan + UBSan, one CPU, serial). Nothing in this file is a CI, MSVC, Clang, Windows or Android result.

## Rule

- A composition of n into k parts with each part from 1 to m is a byte array parts[0..k-1]. The ranks are the lexicographic order of the part sequences (parts[0] first). n, k and m are at most 64 and m is at least 1. k = 0 has one composition (the empty one) when n = 0 and none when n is above 0. The count C(n, k, m) is at most C(63, 31) = 916312070471295267, so every count fits a u64.
- Check order for every function: a null pointer (any pointer argument, even when k = 0) is NullArgument; then n above 64, k above 64, m = 0 or m above 64 is BadArgument; then, for a parts array, an invalid array is BadParts (every part from 1 to m and the sum equal to n; k = 0 is valid only for n = 0); then, for unrank, a rank of C(n, k, m) or more is RankTooLarge (every rank when the count is 0); next gives NoNext at the last composition. Nothing is written on a failure, and for next the array is unchanged.
- Pure integer: no floating point, no 128-bit types, no builtins or intrinsics, no allocation, no recursion, no global state, no static or constexpr tables. One per-call local array `u64 t[65][65]` (33800 bytes) is the only table.

## Method

- Table. `build_table` fills `t[j][s]`, the number of compositions of s into j parts with each part from 1 to m, for j up to k and s up to n. Row 0 is 1 at s = 0 and 0 elsewhere. For j >= 1, `t[j][0]` is 0 and `t[j][s]` is the sum of `t[j-1][s-1]` down to `t[j-1][s-min(m,s)]`. It is kept as a sliding window: add `t[j-1][s-1]`, and when s is above m subtract `t[j-1][s-1-m]`. The guard `s > m` keeps the index `s - 1 - m` at 0 or more. A row costs n steps, so a table costs at most 64 * 64 = 4096 steps.
- Count. `bcomp_count` builds the table and returns `t[k][n]`.
- Rank. For each position i the compositions with a smaller part v there come first. Their number is `t[k-i-1][rem-v]` for each v from 1 to part - 1 (rem is the sum still to place), added to the rank; then rem drops by the part.
- Unrank. At each position the value v starts at 1 and is raised while the rank is at least the block `t[k-i-1][rem-v]`; each block passed is subtracted from the rank. The loop is capped at min(m, rem), and the rank check `rank >= t[k][n]` before the walk guarantees it stops at or before that cap.
- Next. `bcomp_next` validates the array and scans from the right with a running sum `after` of the parts to the right of position i. The first position i (from the right) with `parts[i] < m` and `after > q` (q = k - i - 1 is the number of parts to the right) is raised by 1: the parts to the right need the sum `after - 1`, which is at least q. The parts to the right are then refilled with the smallest completion: each is 1, unless the later parts could not hold the rest (each at most m), in which case it is `left - q' * m`. No table and no loop over ranks; the cost is O(k).
- Cost. One table of at most 4096 steps per call for count, rank and unrank (each builds it once), and O(k) for next. The header limit (a few tens of thousands of steps) holds with a factor of about 5 to spare.
- Shared idea. The first-part block counting (the number of compositions that start with a value) is the idea of the library and of the reference unrank. The reference gets the counts from the closed form by inclusion and exclusion (exact Python integers), not from the table. The successor idea (raise the rightmost raisable position, then the smallest completion) is shared by the library `bcomp_next`, the reference odometer and the in-test oracle odometer; they differ in the code: the test oracle tests the sum bounds with explicit inequalities and refills by search, the library uses the running sum and a closed formula.

## Proofs of the bounds

- **Table entries.** `t[j][s]` is the number of compositions C(s, j, m) with s and j at most 64, so by the header bound it is at most C(63, 31) = 916312070471295267 < 2^64. The reference self check asserts that the largest count over m = 1, 2, 3, 63 and 64 is C(63, 31) (first reached at (64, 32, m) with m at least 33), and extent A compares every entry of every m with the naive table and the reference digest, so an entry that wrapped would show.
- **Window sum.** After the subtraction the window equals `t[j][s]`, at most C(63, 31). Before the subtraction it holds one more entry, at most 2 * C(63, 31) = 1832624140942590534 < 2^64. The subtraction never wraps: the window holds the term it removes.
- **Rank.** The rank is a sum of table entries that count disjoint sets of compositions below the given one, so it is below C(n, k, m) and fits.
- **Unrank.** The rank given to a position is below the count of the remaining problem (true at the top by the RankTooLarge test and kept by subtracting passed blocks); the blocks of v = 1..min(m, rem) add up to that count, so the loop stops at or before min(m, rem) and the indices `rem - v` stay from 0 to 63.
- **Unsigned differences.** `s - 1u` has s >= 1 and `s - 1u - m` is computed only when s > m. `k - i - 1u` has i < k. `rem - v` has v <= rem (rank: guarded; unrank: the loop cap). `after - 1u` is computed only when after > q >= 0. `q * m` is at most 63 * 64. None of these is compared with zero. The only tests of unsigned values against 0 are `== 0u`.
- **Shifts.** None.
- **Termination.** Every loop has a fixed bound or advances a counter: the table loops run to k and n (at most 64), rank and unrank walk k positions with an inner loop of at most 64 steps, next scans k positions twice.

## Tests

Goldens come from `tools/bcomp_ref.py` (stdlib only; FNV-1a 64 digests, h = (h xor byte) * 0x100000001B3 mod 2^64, offset 0xCBF29CE484222325) and from oracles in the test that use none of the library: a naive-sum count table per m (the first part summed over 1..min(m, s), no window), Pascal's triangle for m = 64, and a plain odometer enumeration with explicit feasibility bounds.

The reference has four parts. (a) Counts by the closed form C(n, k, m) = sum over i of (-1)^i C(k, i) C(n - k - i m + k - 1, k - 1), exact integers (no wrapped or overflowing value anywhere: Python integers; the in-test goldens are digests and tallies computed there). (b) A recursive generator for all compositions in lexicographic order (and a brute force over `itertools.product` in the self check for every n up to 14, k up to 6, m up to 6). (c) Unrank by counting with the closed-form counts and a bisect over cumulative block sizes, and rank by the same counts. (d) A plain odometer for next. The self check also reproduces every header example.

The m values 1 to 64 are cut into 7 groups: 1 to 12, 13 to 22, 23 to 32, 33 to 41, 42 to 50, 51 to 59 and 60 to 64, so each extent is 7 cases. The reference stores one digest per m.

- **Extent A, count, exhaustive.** Every (n, k, m) with n and k from 0 to 64 and m from 1 to 64: 270400 triples, of which 125360 have count above 0 and 145040 have count 0. Each count of the library equals the naive table entry, and the digest of the 4225 counts of each m (8 bytes little endian each, in the order k then n) equals the reference digest, with the per-m tallies of positive and zero triples. Classes (exact, reference computed): positive with k = 0: 64; positive with k > 0 (k <= n <= k m): 125296; zero with k = 0 and n > 0: 4096; zero with k > 0 and n < k: 133120; zero with k > 0 and n > k m: 7824. No class is empty.
- **Extent B, complete walks, exhaustive.** Every triple with 1 <= count <= 2000: 24593 triples holding 7306043 compositions. For each, the oracle odometer starts at the oracle first composition (smallest feasible value at each position, by search) and steps until it cannot. Per composition: the array is valid, the library `bcomp_next` agrees with the oracle (result and bytes), the oracle step is strictly increasing in lexicographic order, and at the end the walk length equals the naive count and the last composition equals the oracle largest composition and `bcomp_next` gives NoNext with the array unchanged. At index 0, at count - 1 and at every 32nd index (261533 round trips in total, distinct (n, k, m, index) pairs): `bcomp_unrank` equals the walked composition and `bcomp_rank` gives the index. Digest per m of all walked compositions (with a 3 byte header n, k, m per triple) against the reference, and the histogram of the first changed position of every step (carry length) against the reference for each group; position 63 never changes first, and the histogram counts add up to 7306043 - 24593 steps.
- **Extent C, sampled ranks.** Every triple with count above 2000: 100767 triples (the count of triples with count in 2001..20000 is 6851 and with count above 10^15 is 12070, all inside). Six ranks per triple, 604602 distinct (n, k, m, rank) pairs: 0, count - 1, 1, count - 2 and two xorshift64 draws (seed from n, k, m and a salt, two warm-up steps; a draw equal to an earlier rank of the triple is rejected and redrawn, 16 rejected draws in all, equal to the reference). Per rank: unrank gives a valid array, rank inverts it, next of it equals unrank of rank + 1 (or NoNext at count - 1 with the array unchanged), and the digest of (unrank(r), next or a zero byte) per m equals the reference. Rank 0 and rank count - 1 equal the oracle first and last compositions.
- **Extent D, deep ranks.** Twelve triples with m = 64 and a count above 10^15: (64, 32), (64, 31), (64, 33), (64, 30), (64, 34), (64, 28), (64, 36), (64, 24), (64, 40), (63, 32), (63, 31) and (62, 31) as (n, k), in two cases of six. Each has 20000 xorshift64 ranks (another salt), none equal to one of the six extent C ranks of the same triple or to an earlier rank of its own: 240000 distinct pairs, 0 rejected draws. Same per-rank checks and digest as extent C. D and C use disjoint (triple, rank) pairs, B uses triples that C and D do not use, so the union is 261533 + 604602 + 240000 = 1106135 distinct (n, k, m, rank) pairs, asserted in the bookkeeping case.
- **Header examples.** Every example of the header (count, rank, unrank, next, BadParts, RankTooLarge), including the 20-entry count list and the largest count.
- **Errors, check order, nothing written.** A null pointer with a bad size and k = 0 for every function; n, k, m taken from {0, 1, 2, 63, 64, 65, 4294967295} (m from {0, 1, 2, 64, 65, 4294967295}), 294 combinations, for all four functions: BadArgument versus Ok, BadParts, RankTooLarge or NoNext against the naive table, with sentinel bytes untouched on every failure; BadParts cases (part 0, part above m, sum off by one in both directions, k = 64); RankTooLarge at count, count + 1 and 2^64 - 1 for nine triples including count 0.
- **Boundaries.** k = 0 for every m and every n; m = 1 for every (n, k); m = 64 for every (n, k) against Pascal's triangle (no part can exceed n); k = 1 and k = n for every m; n = k = m = 64; the largest counts (64, 32, 64), (64, 31, 64) and (64, 33, 64), with first, last, one before last and rank 2^64 - 1; the first and the last composition of every walked or sampled triple (extents B and C).
- **Next at every carry position.** For 13 triples and every position p from 0 to k - 2 where it exists: the composition whose rightmost raisable position is p (p ones, a 1 at p, then the largest suffix), tested against the oracle and for the changed position being p: 277 compositions, 31 of them for (64, 32, 64). Position k - 1 cannot be the first changed position. Together with the histograms of extent B this covers every carry length.
- **Bookkeeping.** The sums of the reference tallies equal the literals above, the groups cover 1..64, the histogram identity holds.

## Measured suite times (local)

One CPU, serial, gcc 11.4.0 at `-O1`, Catch2 durations on the final files; not a CI time and not a timing assertion (the tests assert none). The plain column is the library and the test built at `-O1` without sanitizers, linked with the sanitized Catch2 libraries.

| case | fully sanitized (ASan + UBSan) | plain library and test |
| --- | --- | --- |
| bcomp deep ranks triples 7 to 12 | 2.02 s | 0.45 s |
| bcomp deep ranks triples 1 to 6 | 1.98 s | 0.45 s |
| bcomp sampled ranks m 1 to 12 | 1.40 s | 0.29 s |
| bcomp sampled ranks m 13 to 22 | 1.31 s | 0.26 s |
| bcomp sampled ranks m 23 to 32 | 1.23 s | 0.22 s |
| bcomp sampled ranks m 33 to 41 | 1.04 s | 0.20 s |
| bcomp sampled ranks m 42 to 50 | 0.97 s | 0.21 s |
| bcomp sampled ranks m 51 to 59 | 0.93 s | 0.20 s |
| bcomp walks exhaustive m 1 to 12 | 0.61 s | 0.20 s |
| bcomp walks exhaustive m 13 to 22 | 0.53 s | 0.17 s |
| bcomp walks exhaustive m 23 to 32 | 0.52 s | 0.16 s |
| bcomp sampled ranks m 60 to 64 | 0.50 s | 0.11 s |
| bcomp walks exhaustive m 33 to 41 | 0.46 s | 0.15 s |
| bcomp walks exhaustive m 42 to 50 | 0.45 s | 0.16 s |
| bcomp walks exhaustive m 51 to 59 | 0.45 s | 0.16 s |
| bcomp walks exhaustive m 60 to 64 | 0.25 s | 0.09 s |
| bcomp count exhaustive m 1 to 12 | 0.18 s | 0.04 s |
| bcomp count exhaustive m 13 to 22 | 0.14 s | 0.03 s |
| bcomp count exhaustive m 23 to 32 | 0.14 s | 0.02 s |
| bcomp count exhaustive m 33 to 41 | 0.11 s | 0.02 s |
| bcomp count exhaustive m 42 to 50 | 0.11 s | 0.02 s |
| bcomp count exhaustive m 51 to 59 | 0.10 s | 0.02 s |
| bcomp count exhaustive m 60 to 64 | 0.06 s | 0.01 s |
| bcomp boundary k = 1 and k = n | 0.04 s | 0.01 s |
| bcomp boundary m = 1 rows | 0.02 s | 0.00 s |
| bcomp boundary m = 64 rows | 0.01 s | 0.00 s |
| bcomp errors, check order and nothing written on failure | 0.00 s | 0.00 s |
| bcomp boundary k = 0 | 0.00 s | 0.00 s |
| bcomp header examples | 0.00 s | 0.00 s |
| bcomp extent bookkeeping | 0.00 s | 0.00 s |
| bcomp next at every carry position | 0.00 s | 0.00 s |
| bcomp limits n = k = m = 64 and the largest counts | 0.00 s | 0.00 s |
| whole suite, 32 cases (sum of the case times) | 15.5 s | 3.6 s |

The cap from the peer is 60 s for the whole sanitized suite and about 15 s for every case. Measured: the longest case is 2.02 s and the sum is 15.5 s. Wall time of the whole sanitized run: rc=0 wall=15.6; plain: rc=0 wall=3.7.

## Mutation testing (local)

Files: `core/bcomp/bcomp.cpp` md5 `519e4ccbf908a2543482b471ea9b6b6b`, `tests/bcomp/bcomp_tests.cpp` md5 `28fe53339671b74c112c86f78e90b753`, `tools/bcomp_ref.py` md5 `4ade9c4fdbf7c484c5a52789921ff591`. Each mutant is a copy of the library with one change, compiled at `-O1` with ASan + UBSan (`-fno-sanitize-recover=all`), every loop instrumented with a step limit of 3000000 iterations, and linked with the test object. Every mutant ran the WHOLE suite (all 32 cases, 60 s limit, run serial, stopped at the first failing assertion); there was no screening run, so there is no mutant that only a screen killed and none that only the full suite killed.

Each mutant is in exactly one class. Timeouts are not counted as kills, and none occurred (0 timeouts). A mutant whose loop reaches the step limit is reported as "step-limited, non-termination not proven". Cost mutants (same result, more work) are a separate class and are measured paired.

### Mechanical mutants: 258

Operator, boundary, constant, result-code and statement mutations of every code line of `bcomp.cpp` (the name is `L<line>_<column>_<new text>`):

- 35 failed to compile.
- 40 abnormal ends (sanitizer abort), each diagnosed below.
- 173 killed by an assertion failure.
- 2 step-limited, non-termination not proven (`L76_6_x_2`, `L92_4_x_2`).
- 8 survived the whole suite; the arguments are below.
- 35 + 40 + 173 + 2 + 8 = 258.

Killed by an assertion failure (173): `L14_30_x`, `L14_54_x`, `L14_36_x`, `L14_30_x_2`, `L14_48_x`, `L14_57_1u`, `L14_63_0u`, `L14_63_2u`, `L14_68_1u`, `L15_30_x`, `L18_32_x`, `L18_32_x_2`, `L19_22_0u`, `L19_30_0u`, `L19_6_x`, `L20_30_x`, `L20_38_x`, `L20_33_0u`, `L20_41_0u`, `L25_76_x`, `L25_89_x`, `L25_113_x`, `L25_102_x`, `L25_108_x`, `L25_105_1u`, `L29_35_x`, `L31_21_x`, `L31_10_x`, `L31_16_x`, `L31_13_1u`, `L32_7_x`, `L32_4_x`, `L34_13_x`, `L34_12_x`, `L38_10_x`, `L38_39_Ok`, `L38_39_BadArgument`, `L38_39_BadParts`, `L38_39_RankTooLarge`, `L38_39_NoNext`, `L39_42_Ok`, `L39_42_NullArgument`, `L39_42_BadParts`, `L39_42_RankTooLarge`, `L39_42_NoNext`, `L42_6_x`, `L43_19_NullArgument`, `L43_19_BadArgument`, `L43_19_BadParts`, `L43_19_RankTooLarge`, `L43_19_NoNext`, `L46_12_x`, `L46_30_x`, `L46_59_Ok`, `L46_59_BadArgument`, `L46_59_BadParts`, `L46_59_RankTooLarge`, `L46_59_NoNext`, `L47_42_Ok`, `L47_42_NullArgument`, `L47_42_BadParts`, `L47_42_RankTooLarge`, `L47_42_NoNext`, `L48_53_Ok`, `L48_53_NullArgument`, `L48_53_BadArgument`, `L48_53_RankTooLarge`, `L48_53_NoNext`, `L54_35_x`, `L56_32_x`, `L56_37_x`, `L57_31_x`, `L57_35_x`, `L57_45_x`, `L57_12_x_2`, `L57_24_x`, `L57_38_0u`, `L59_4_x`, `L61_6_x`, `L62_19_NullArgument`, `L62_19_BadArgument`, `L62_19_BadParts`, `L62_19_RankTooLarge`, `L62_19_NoNext`, `L65_12_x`, `L65_41_Ok`, `L65_41_BadArgument`, `L65_41_BadParts`, `L65_41_RankTooLarge`, `L65_41_NoNext`, `L66_42_Ok`, `L66_42_NullArgument`, `L66_42_BadParts`, `L66_42_RankTooLarge`, `L66_42_NoNext`, `L69_11_x`, `L69_11_x_2`, `L69_40_Ok`, `L69_40_NullArgument`, `L69_40_BadArgument`, `L69_40_BadParts`, `L69_40_NoNext`, `L71_30_x`, `L71_35_x`, `L74_36_x`, `L74_36_x_2`, `L78_12_x`, `L79_4_x`, `L81_19_NullArgument`, `L81_19_BadArgument`, `L81_19_BadParts`, `L81_19_RankTooLarge`, `L81_19_NoNext`, `L84_12_x`, `L84_41_Ok`, `L84_41_BadArgument`, `L84_41_BadParts`, `L84_41_RankTooLarge`, `L84_41_NoNext`, `L85_42_Ok`, `L85_42_NullArgument`, `L85_42_BadParts`, `L85_42_RankTooLarge`, `L85_42_NoNext`, `L86_53_Ok`, `L86_53_NullArgument`, `L86_53_BadArgument`, `L86_53_RankTooLarge`, `L86_53_NoNext`, `L91_11_x`, `L91_13_1u`, `L93_29_x`, `L93_33_x`, `L93_36_0u`, `L93_36_2u`, `L94_17_x`, `L94_30_x`, `L94_21_x`, `L95_6_x`, `L96_6_x`, `L98_9_x`, `L98_4_x`, `L100_31_Ok`, `L100_31_NullArgument`, `L100_31_BadArgument`, `L100_31_BadParts`, `L100_31_RankTooLarge`, `L101_2_x`, `L102_28_x`, `L102_31_0u`, `L102_31_2u`, `L103_21_x`, `L103_25_x`, `L103_28_0u`, `L103_28_2u`, `L105_26_x`, `L105_40_x`, `L105_29_0u`, `L105_29_2u`, `L106_4_x`, `L106_4_x_2`, `L107_32_x`, `L108_34_x`, `L108_49_x`, `L108_60_0u`, `L108_60_2u`, `L109_12_x`, `L110_4_x`, `L112_19_NullArgument`, `L112_19_BadArgument`, `L112_19_BadParts`, `L112_19_RankTooLarge`, `L112_19_NoNext`.

Failed to compile (35): `L10_28_x`, `L11_11_x`, `L14_22_x`, `L15_22_x`, `L17_24_x`, `L18_24_x`, `L28_19_x`, `L29_22_x`, `L30_25_x`, `L38_9_x`, `L46_11_x`, `L46_29_x`, `L52_20_x`, `L53_19_x`, `L54_22_x`, `L55_25_x`, `L56_24_x`, `L65_11_x`, `L70_19_x`, `L71_22_x`, `L72_19_x`, `L78_26_x`, `L78_39_x`, `L84_11_x`, `L88_21_x`, `L89_17_x`, `L90_12_x`, `L93_25_x`, `L102_20_x`, `L103_17_x`, `L105_22_x`, `L107_28_x`, `L108_25_x`, `L109_26_x`, `L109_39_x`.

Abnormal ends (diagnosis, count, names):

- 35: index past the end of a local array (UBSan): `L10_36_x`, `L10_39_0u`, `L15_36_x`, `L15_30_x_2`, `L16_11_x`, `L16_14_1u`, `L17_27_1u`, `L18_38_x`, `L19_19_x`, `L19_27_x`, `L19_12_x`, `L19_22_2u`, `L19_30_2u`, `L20_12_x`, `L20_43_x`, `L20_33_2u`, `L20_41_2u`, `L21_13_x`, `L25_84_x`, `L25_97_x`, `L57_38_2u`, `L74_17_x`, `L74_28_x`, `L74_42_x`, `L74_46_x`, `L74_56_x`, `L74_49_0u`, `L74_49_2u`, `L75_17_x`, `L75_21_x`, `L75_31_x`, `L75_24_0u`, `L75_24_2u`, `L75_6_x`, `L76_6_x`
- 4: memory error caught by AddressSanitizer (heap-buffer-overflow): `L29_30_x`, `L54_30_x`, `L92_4_x`, `L105_35_x`
- 1: null pointer use (UBSan): `L46_23_x`

All abnormal ends are an index, a shift or a store the sanitizers caught in the mutated code, where the original code is well defined; none is a test failure and none is counted as a kill.

Survivors:

| mutant | mutation | why it cannot change a result |
| --- | --- | --- |
| `L10_39_2u` | line 10: `kDim = kMaxN + 1u` becomes `+ 2u` | Only the array dimension grows from 65 to 66. Every index used is at most 64, so the extra row and column are never read or written. Equivalent. |
| `L14_53_x` | line 14 (`build_table`): `s == 0u` becomes `s <= 0u` | Unsigned: `s <= 0u` and `s == 0u` are the same test. |
| `L25_101_x` | line 25 (`bad_args`): `m == 0u` becomes `m <= 0u` | Unsigned: the same test. |
| `L31_9_x` | line 31 (`valid_parts`): `p == 0u` becomes `p <= 0u` | Unsigned: the same test. |
| `L57_12_x` | line 57 (`bcomp_rank`): `v <= rem` becomes `v < rem` | The loop runs v from 1 to p - 1 and p is at most rem for a valid array (the part p plus the later parts, each at least 1, sum to rem). So v < p <= rem and both guards are always true. The guard is defensive only. |
| `L74_13_x` | line 74 (`bcomp_unrank`): `v < m` becomes `v <= m` | At v = m the block of compositions that start with m has the whole remaining count above the rank (the blocks of v = 1..min(m, rem) add up to the remaining count, and the rank is below it), so `rank >= block` is false there and the loop stops at v = m either way. |
| `L74_22_x` | line 74 (`bcomp_unrank`): `v < rem` becomes `v <= rem` | Same argument: the loop stops at or before v = min(m, rem) because the blocks of v = 1..min(m, rem) add up to the remaining count, which is above the rank. At v = rem with more than one position left the block is 0 and the loop would not be reached. |
| `L95_11_x` | line 95 (`bcomp_next`): `found = true` becomes `found += true` | `found` is false (0) on that line, so adding true stores true. |

### Hand-written mutants: 69

63 behavioural mutants for the window index guard, the table start, the validity checks, the size boundaries, the null checks, the check order, the RankTooLarge test, the rank and unrank walks, and every part of next (the raise test, the sum, the refill, the NoNext result): 48 killed, 9 abnormal ends, 0 step-limited, 6 survived (all value-equivalent). Plus 6 cost mutants, which are reported in their own class.

| mutant | what it changes | result |
| --- | --- | --- |
| `guard_ge` | window guard | abnormal end: index past the end of a local array (UBSan) |
| `guard_plus1` | window guard | killed |
| `guard_removed` | window guard | abnormal end: index past the end of a local array (UBSan) |
| `window_term_off` | window guard | killed |
| `window_never_subtract` | window guard | killed |
| `window_add_instead` | window guard | killed |
| `window_start_one` | table | abnormal end: index past the end of a local array (UBSan) |
| `row0_all_one` | table | killed |
| `col0_one` | table | abnormal end: index past the end of a local array (UBSan) |
| `window_prev_same_row` | table | killed |
| `bad_n_ge` | bad_args | killed |
| `bad_k_ge` | bad_args | killed |
| `bad_m0_removed` | bad_args | killed |
| `bad_mhigh_removed` | bad_args | killed |
| `bad_m_ge` | bad_args | killed |
| `parts_zero_allowed` | valid_parts | killed |
| `parts_m_ge` | valid_parts | killed |
| `parts_over_allowed` | valid_parts | killed |
| `parts_sum_le` | valid_parts | killed |
| `parts_sum_ge` | valid_parts | killed |
| `parts_k0_any` | valid_parts | killed |
| `null_out_count_removed` | null | abnormal end: null pointer use (UBSan) |
| `null_rank_out_removed` | null | abnormal end: null pointer use (UBSan) |
| `null_rank_parts_removed` | null | killed |
| `null_after_args_rank` | check order | killed |
| `parts_before_args_next` | check order | killed |
| `args_after_parts_rank` | check order | killed |
| `unrank_null_removed` | null | killed |
| `rank_limit_gt` | rank limit | killed |
| `rank_limit_removed` | rank limit | killed |
| `rank_limit_wrong_code` | rank limit | killed |
| `rank_guard_removed` | rank | survived (equivalent): Same as `L57_12_x`: v < p <= rem, so the guard `v <= rem` is always true and removing it changes nothing for a valid array. |
| `rank_guard_lt` | rank | survived (equivalent): Same as `L57_12_x`: v < p <= rem. |
| `rank_v_le_p` | rank | killed |
| `rank_row_off` | rank | killed |
| `rank_rem_not_updated` | rank | killed |
| `rank_start_v0` | rank | killed |
| `unrank_v_cap_m_removed` | unrank | survived (equivalent): The loop stops at a value v <= min(m, rem) because the blocks of v = 1..min(m, rem) add up to the remaining count, which is above the rank. The cap `v < m` is never what stops the loop. |
| `unrank_v_cap_rem_removed` | unrank | survived (equivalent): Same: the stop comes at v <= min(m, rem) from the rank, never from the cap `v < rem`. |
| `unrank_cap_m_le` | unrank | survived (equivalent): Same as `L74_13_x`. |
| `unrank_cap_rem_le` | unrank | survived (equivalent): Same as `L74_22_x`. |
| `unrank_cmp_gt` | unrank | killed |
| `unrank_no_subtract` | unrank | abnormal end: index past the end of a local array (UBSan) |
| `unrank_row_off` | unrank | abnormal end: index past the end of a local array (UBSan) |
| `unrank_v_start0` | unrank | killed |
| `unrank_rem_not_updated` | unrank | killed |
| `next_after_ge` | next | killed |
| `next_after_gt_q1` | next | killed |
| `next_part_le_m` | next | killed |
| `next_part_cap_removed` | next | killed |
| `next_after_cond_removed` | next | killed |
| `next_after_not_summed` | next | killed |
| `next_noNext_code` | next | killed |
| `next_noNext_ok` | next | killed |
| `next_left_not_reduced` | next | killed |
| `next_left_minus2` | next | killed |
| `next_no_increment` | next | killed |
| `next_fill_ge` | next | killed |
| `next_room_m1` | next | killed |
| `next_fill_always1` | next | killed |
| `next_left_not_updated` | next | killed |
| `next_q_not_decremented` | next | killed |
| `next_leftmost` | next | abnormal end: memory error caught by AddressSanitizer (heap-buffer-overflow) |

### Cost mutants: 6

Each of these keeps every result and only adds work (`count_twice`, `rank_twice` and `unrank_twice` build the table a second time, `table_all_rows` and `table_all_cols` fill the table to 64 instead of k or n, `next_validate_twice` validates twice). The tests assert results, not time, so all 6 survive the whole suite, as expected; they are not equivalent in cost. The paired measurement ran the same case (`bcomp deep ranks triples 1 to 6`, which calls unrank, rank and next and never count) back to back for the unmutated instrumented build and the mutant, 5 rounds, mean seconds:

| mutant | unmutated | mutant | ratio |
| --- | --- | --- | --- |
| `cost_count_twice` | 1.68 s | 1.68 s | 1.00 |
| `cost_rank_twice` | 1.68 s | 2.17 s | 1.29 |
| `cost_unrank_twice` | 1.68 s | 2.68 s | 1.60 |
| `cost_table_all_rows` | 1.69 s | 3.14 s | 1.86 |
| `cost_table_all_cols` | 1.68 s | 1.77 s | 1.05 |
| `cost_next_validate_twice` | 1.69 s | 1.70 s | 1.01 |

The case does not call count, and `next` is a small part of its time, so `count_twice` and `next_validate_twice` show no difference in it (the mutants do the extra work in count and next only), and `table_all_cols` costs little because the columns above n are cheap. Cost is not covered by any test here and is stated as such.

## Not run

- No MSVC, Clang, Windows or Android build and no run of the test outside the gcc 11.4.0 `-O1` runs above. CI is the evidence for those, after the PR.
- No `-O2` or `-O3` sanitized runs of the tests. A warning-only compile of the library and the tests at `-O2` with `-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wsign-conversion` gave no warning.
- No timing assertion and no step counting of the library calls: the cost claim is the step bound in the method text.
- The count extent covers every (n, k, m) in range; the ranks of extents C and D are sampled (604602 and 240000), not exhaustive; extent B covers the walks of the triples with count 2000 or less only. The triples with count above 2000 are not walked.
- The reference digests were computed once by `tools/bcomp_ref.py gold` (stdlib Python 3, one CPU); a second independent implementation of the reference does not exist beyond the in-test oracles above.
- Serial runs only: nothing here was run in parallel with the suite.
