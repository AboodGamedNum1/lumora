# derange: ranking of derangements (permutations with no fixed point)

Code: `core/derange/derange.cpp` (contract in `core/derange/derange.h`, untouched). Tests: `tests/derange/derange_tests.cpp`. Reference: `tools/derange_ref.py`. Evidence label: unit tests only (local, gcc 11.4.0 with `-O1` and ASan + UBSan, one CPU, serial). Nothing in this file is a CI, MSVC, Clang, Windows or Android result.

## Rule

- A derangement of n elements (n at most 16) is a permutation p of 0 to n - 1 with p(i) different from i for every i. It is stored as a u64 mask with four bits per value, p(0) in the most significant used nibble and p(n - 1) in bits 3 to 0. The ranks are the lexicographic order of p(0), p(1), ..., which is the numeric order of the masks, from 0 to D_n - 1 with no gaps.
- `derange_count` also works for n up to 20 (D_20 = 895014631192902121 is the largest derangement number below 2^64). n above 20 gives TooLarge.
- Check order for every function: a null output pointer (NullArgument, even when n is bad); then the size limit (count: n above 20 is TooLarge; the others: n above 16 is BadArgument); then, for a mask, an invalid mask (BadMask); then, for unrank, a rank of D_n or more (RankTooLarge); next gives NoNext at the last derangement. Nothing is written to `*out` on a failure.
- A mask is valid when it has no bit at position 4n or above (nothing is tested for n = 16), every value is below n, the values are all different, and no value p(i) equals i. n = 0 has one derangement, the empty mask 0. n = 1 has none: every mask is BadMask for rank and next (including mask 0, a fixed point) and every rank is RankTooLarge for unrank.
- Pure integer. No heap, recursion, mutable statics, static or constexpr tables, 128-bit types, builtins or intrinsics. One per-call local table of 17 x 17 u64 and local digit arrays of 16. No unsigned difference is compared with zero: the differences in the code (`c1 - 1u`, `n - i - 1u`) are used as table indexes and values only, and the tests use parity (`i % 2u == 0u`) and equality.

## Method

- `derange_count`: D_0 = 1, D_1 = 0, D_n = (n - 1) (D_{n-1} + D_{n-2}), iterated from n = 2.
- A local table t[m][k] is the number of permutations of m items in which k given items each have one forbidden position (all different). t[m][0] = m! and t[m][k] = t[m][k - 1] - t[m - 1][k - 1], and t[n][n] = D_n.
- `derange_rank` and `derange_unrank` walk the positions i = 0 to n - 1. With the used set known, the words that put value v at position i (v unused, v different from i) number t[n - i - 1][k'], where k' is the number of unused values above i, minus one when v is itself above i. Rank adds that number for every smaller candidate; unrank subtracts it until the rank falls inside a candidate. Only additions are made on ranks.
- `derange_next`: scan the pivot position p from the right; at p take the smallest value above d[p] that is unused by the prefix, is not p, and leaves a completable suffix (table entry not zero); then fill the suffix with the smallest value at every position that is unused, not the position, and completable. No rank round trip.
- The completability test at the pivot level never rejects (several mutants of it survive, argued below); it is kept because the same test is needed, and is not vacuous, in the completion loop.
- Cost: at most n positions, each with at most 16 candidates and one count of at most 16 values, after a table build of at most 136 subtractions: a few thousand elementary steps per call, no loop over ranks or words.

## Proofs of the bounds

- **Count.** For n at most 20, (n - 1) (D_{n-1} + D_{n-2}) is D_n itself, at most D_20 = 895014631192902121, below 2^64 (checked with exact integers). n = 21 is rejected by the size check before any arithmetic, so D_21 = 18795307255050944540 (which does not fit) is never formed.
- **Table.** Every entry is a count of permutations of at most 16 items, so at most 16! = 20922789888000. The subtraction t[m][k - 1] - t[m - 1][k - 1] equals t[m][k], a count, so it never goes below zero. The table is built only for m up to n, and only k at most m is used (k' is at most the number of positions left).
- **Ranks.** A rank is a sum of counts of disjoint sets of derangements, at most D_n, at most D_16 = 7697064251745.
- **Shifts.** The mask shifts are by 4n (n at most 15 in the test, since the test is skipped for n = 16), by 4(n - 1 - i) (at most 60) when reading a digit, and by 4 when packing. No shift is by 64 or more. The set shifts `1u << v` have v at most 15.
- **Termination.** Every loop has a fixed bound (n, 16 or 17).

## Tests

Expected values come from `tools/derange_ref.py` (stdlib only; word-wise FNV-1a 64 digests, h = (h xor x) * 0x100000001B3 mod 2^64, offset 0xCBF29CE484222325) and from in-test oracles that use other methods: an iterative depth-first enumeration with no counting, a table-free successor and greedy completion based on the closed rule "a suffix of m positions can be completed unless m = 1 and the value left is n - 1", the parity recurrence D_n = n D_{n-1} + (-1)^n, and round trips (rank of unrank, rank of next is rank plus one). The reference uses a depth-first search for enumeration, inclusion-exclusion for D_n, a memoised subset DP for rank and unrank (a different recurrence from the table), and the closed rule for successors. No digest or count is copied from the library.

- **Header examples and arguments.** Every example of the header (count, rank, unrank, next, invalid masks), null pointers for all four functions with good and bad n, n 17, 18, 20, 21, 100 and 4294967295, RankTooLarge at D_n and at 2^64 - 1, n = 0 and n = 1, and that `*out` is untouched on every failure.
- **Count.** n = 0 to 20 against the parity recurrence: digest `0x285E7B430892ACAA`, maximum 895014631192902121.
- **E1.** All derangements for n = 0 to 10: 1485466 words (the sum of D_0 to D_10). Every word: unrank at its rank, rank, and next against the following word; the last word gives NoNext. Digest `0x6E11D4179B052285`.
- **E2.** n = 11 exhaustive, 14684570 words, in two cases split by the first value (a derangement of 11 has each first value from 1 to 10 equally often, 1468457 times): E2a is first value 1 to 5, ranks 0 to 7342284, 7342285 words, digest `0x751DE9211BB176AE`; E2b is first value 6 to 10, ranks 7342285 to 14684569, 7342285 words, digest `0x12AA2F5D367376AB`. The last word of E2a must have the first word of E2b as its successor; the last word of E2b gives NoNext.
- **E3.** n = 12 to 16 sampled: per n 50006 ranks (0, 1, 2, D - 3, D - 2, D - 1, then 30000 evenly strided ranks j * floor(D / 30000), then 20000 seeded ranks from a xorshift64 stream), each with unrank, a rank round trip, and up to 30 successors, each also ranked and checked to be the rank plus one. E3a is n = 12 to 14 (150018 ranks, 4500279 successors, digest `0xB871655CD4F2562E`); E3b is n = 15 and 16 (100012 ranks, 3000186 successors, digest `0x1B50DF3C4DB181EC`). The successor count is below 30 per rank only at the end of the range.
- **E4 chains.** n = 12, 14 and 16, from rank 0, a seeded middle rank and rank D - 100001, 100000 successor steps each (900000 steps in all), and the rank of the end word must be the start rank plus 100000. Digest `0x87E361444D5014C4`.
- **Exhaustive masks for n = 0 to 5.** Every one of the 16^n masks (1118481 masks): 57 are valid (1 + 0 + 1 + 2 + 9 + 44), 1118424 are invalid and give BadMask for rank and next with the output untouched. The k-th valid mask in numeric order has rank k, which is also checked with unrank and next. Digest `0xAF45A4655EE96868`. In the same case the first valid word of each n with each bit from 4n to 63 set is BadMask.
- **High bits on valid words, n = 0 to 15.** For every n except 1: the first, the last and the second derangement (the last two from the greedy rule and the successor oracle), each with every single bit from 4n to 63 set and with all of them set, must be BadMask, while the low part alone is valid. This case was added after a mutant (the 4n bit test skipped at n = 15) survived because the generated class A masks have a random low part that is already invalid; the whole mutant set was then rerun.
- **Invalid mask classes for n = 6 to 16.** Each mask is classified by its first failing property, in this order: A a bit at 4n or above, B a value at or above n, C a repeated value, D a fixed point (all values distinct and below n). 400 attempts per class and n from a seeded xorshift64 generator that is the same in the reference and the test; the test classifies every mask itself and rejects any that is not of the intended class. Class A and B do not exist for n = 16 (there is no bit at 4n or above, and every 4-bit value is below 16), so they have 0 attempts and 0 distinct there: these are the only unattainable counts. All other (n, class) pairs have at least 271 distinct masks (the minimum, class D at n = 6, where only 455 permutations with a fixed point exist). Digest `0xF1631FD756396EA1`. Attempts / distinct per n:

```
  n   A         B         C         D
  6   400/400   400/400   400/397   400/271
  7   400/400   400/400   400/400   400/370
  8   400/400   400/400   400/400   400/398
  9 to 15  400/400 in every class
 16   0/0 empty 0/0 empty 400/400   400/400
 totals  A 4000/4000   B 4000/4000   C 4400/4397   D 4400/4239
```

- **Boundary words for next, n = 2 to 16.** 178 words: for every n the first derangement, its successor, the second last derangement, the last (NoNext), and for every pivot position p from 0 to n - 2 the word made of the first derangement up to p and the largest completion. The reference confirms that the successor pivot position takes every value from 0 to n - 2 for each n from 4 to 16 (n = 3 has pivot 0 only, n = 2 has none). Each word is checked against the table-free successor oracle, the rank plus one, and the digest `0x942FB34E98579FA6`. The words include the n = 16 words whose values reach 15 (nibble F).

### Independence of the reference

The reference never uses the library's table. Its enumeration, D_n and the successor rule are separate from the library's recurrences, and its rank and unrank use a subset DP. The digests of the library and the reference agree on every extent above, and the test also checks rank and unrank against the in-test depth-first enumeration (E1, E2) without any reference value.

## Measured suite times (local)

One CPU, serial, gcc 11.4.0 at `-O1`, all measured with Catch2 durations; this is not a CI time and not a timing assertion (the tests assert none).

| case | fully sanitized (ASan + UBSan) | plain objects, sanitized Catch2 |
| --- | --- | --- |
| E2a (n = 11, first value 1 to 5) | 13.81 s | 4.47 s |
| E2b (n = 11, first value 6 to 10) | 13.88 s | 4.46 s |
| E3a (n = 12 to 14) | 7.05 s | 2.28 s |
| E3b (n = 15 and 16) | 6.18 s | 1.99 s |
| E1 (n = 0 to 10) | 2.40 s | 0.80 s |
| E4 chains | 0.61 s | 0.16 s |
| exhaustive masks n 0 to 5 | 0.05 s | 0.02 s |
| other 5 cases (header, count, classes, boundary, high bits) | under 0.01 s | under 0.01 s |
| whole suite, 12 cases, 115 assertions | 44.0 s | 14.2 s |

The longest case is 13.9 s sanitized, so every case is well under 30 s. The two n = 11 cases were measured, not estimated. No extent was reduced.

## Mutation testing (local)

Files: `core/derange/derange.cpp` md5 `99d9dda32aa5bba9083d131f8ed2f59d`, `tests/derange/derange_tests.cpp` md5 `79af055b944c5d24f23569e4161f49a7`, `tools/derange_ref.py` md5 `ce8eb5c2b6db3bf17b903aa8c35b15eb`. Each mutant is a copy of the library with one change, compiled with ASan + UBSan and `-fno-sanitize-recover`, linked with the plain test object. Every loop of a mechanical mutant carries a step limit. All runs were serial. The screen runs the 7 cases other than E2 and E3; every mutant that survived the screen was then run alone on the whole suite (all 12 cases), and survivors are only those that passed it. The whole set was rerun after the last test edit (the high-bits case). A baseline run of the unmutated library in the same harness takes 31.8, 32.0 and 31.9 s.

Each mutant is in exactly one class. Timeouts are not counted as kills: none occurred (0 timeouts). The one step-limited mutant is reported as "step-limited, non-termination not proven".

### Mechanical mutants: 388

Operator, boundary, constant, result-code and statement mutations of every code line of `derange.cpp` (the name is `L<line>_<column>_<new text>`):

- 49 failed to compile.
- 57 abnormal ends (sanitizer abort), each diagnosed below.
- 250 killed by an assertion failure (249 in the screen, 1 more on the full suite: `L198_33_x`).
- 1 step-limited, non-termination not proven: `L77_21_x_2`.
- 31 survived the whole suite; each is value-equivalent, with the argument below.
- 49 + 57 + 250 + 1 + 31 = 388.

Abnormal ends (diagnosis, count, names):

- 30: unsigned wrap-around used as an array index: `L21_29_x`, `L21_17_0u`, `L22_31_2u`, `L22_54_2u`, `L48_27_x`, `L48_20_x`, `L48_30_1u`, `L49_6_x`, `L49_6_x_2`, `L103_39_x`, `L131_27_2u`, `L132_39_x`, `L132_42_2u`, `L138_44_2u`, `L170_20_x`, `L170_26_x`, `L171_22_2u`, `L174_41_x`, `L174_44_2u`, `L176_30_x`, `L177_41_x`, `L177_29_x`, `L177_37_0u`, `L177_37_2u`, `L177_44_1u`, `L180_34_2u`, `L192_29_2u`, `L195_41_x`, `L195_44_1u`, `L198_36_2u`
- 12: index past the end of a local array: `L22_28_x`, `L22_51_x`, `L101_21_x`, `L102_20_x`, `L102_24_x`, `L131_20_x`, `L131_24_x`, `L171_19_x`, `L171_22_0u`, `L173_20_x`, `L173_24_x`, `L192_22_x`
- 10: shift exponent too large for a 64-bit value: `L29_8_x`, `L29_14_x`, `L29_10_17u`, `L29_27_5u`, `L33_21_x`, `L34_52_x`, `L34_57_x`, `L34_45_5u`, `L34_55_0u`, `L34_55_2u`
- 3: store through a null out pointer (the null check was bypassed): `L87_10_x`, `L117_10_x`, `L156_10_x`
- 2: read or write past a local array (AddressSanitizer): `L22_43_x`, `L57_21_x`

All abnormal ends are an index or a shift or a null store that the sanitizers caught in the mutated code, where the original code is well defined; none is a test failure and none is counted as a kill.

Survivors:

| mutant | mutation | why it cannot change a result |
| --- | --- | --- |
| `L17_12_1u` | line 17: `if (m > 0u) {` becomes `if (m > 1u) {` | For m = 1 the update `fact *= m` multiplies by 1, so skipping it leaves fact unchanged. |
| `L29_35_x` | line 29: `if (n < 16u && (mask >> (4u * n)) != 0u) {` becomes `if (n < 16u && (mask >> (4u * n)) > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L35_46_x` | line 35: `if (v >= n \|\| v == i \|\| ((used >> v) & 1u) != 0u) {` becomes `if (v >= n \|\| v == i \|\| ((used >> v) & 1u) > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L48_26_x` | line 48: `if (((used >> v) & 1u) == 0u) {` becomes `if (((used >> v) & 1u) <= 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L73_7_x` | line 73: `if (n == 0u) {` becomes `if (n <= 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L105_38_x` | line 105: `if (v == i \|\| ((used >> v) & 1u) != 0u) {` becomes `if (v == i \|\| ((used >> v) & 1u) > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L108_26_x` | line 108: `rank += tb.t[m1][(v > i) ? c1 - 1u : c1];` becomes `rank += tb.t[m1][(v >= i) ? c1 - 1u : c1];` | The position itself is skipped earlier in the same loop (`v == i` or `v == p` continues), so `v > i` and `v >= i` differ only for a value that is never reached. |
| `L134_23_x` | line 134: `for (u32 v = 0u; v < n; ++v) {` becomes `for (u32 v = 0u; v <= n; ++v) {` | The extra iteration is never reached with a live candidate or does nothing: in the candidate loops a candidate is always found before the value n (the parent state has a positive completion count); in the completion loop at i = n every value is already used, so every value is skipped and nothing is written or indexed. |
| `L135_38_x` | line 135: `if (v == i \|\| ((used >> v) & 1u) != 0u) {` becomes `if (v == i \|\| ((used >> v) & 1u) > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L138_32_x` | line 138: `const u64 w = tb.t[m1][(v > i) ? c1 - 1u : c1];` becomes `const u64 w = tb.t[m1][(v >= i) ? c1 - 1u : c1];` | The position itself is skipped earlier in the same loop (`v == i` or `v == p` continues), so `v > i` and `v >= i` differ only for a value that is never reached. |
| `L142_13_x` | line 142: `found = true;` becomes `found += true;` | `found` is false before the assignment, so `false + true` is true: the same value. |
| `L148_23_Ok` | line 148: `return DrResult::BadArgument;  // not reachable: the rank is below D_n` becomes `return DrResult::Ok;  // not reachable: the rank is below D_n` | This branch is not reachable: at every position the completion counts of the candidates add up to the completion count of the state, and the rank is below that sum (below D_n at the first position), so a candidate is always found. A changed return code there cannot be observed. |
| `L148_23_BadMask` | line 148: `return DrResult::BadArgument;  // not reachable: the rank is below D_n` becomes `return DrResult::BadMask;  // not reachable: the rank is below D_n` | This branch is not reachable: at every position the completion counts of the candidates add up to the completion count of the state, and the rank is below that sum (below D_n at the first position), so a candidate is always found. A changed return code there cannot be observed. |
| `L169_18_x` | line 169: `u32 prefix = (n >= 16u) ? 0xFFFFu : ((1u << n) - 1u);` becomes `u32 prefix = (n > 16u) ? 0xFFFFu : ((1u << n) - 1u);` | The initial prefix only needs the bits of the values 0 to n - 1. Extra bits at n or above are never read (every test uses a value below n), and for n = 16 the expression (1 << 16) - 1 is 0xFFFF, the same as the constant. So the prefix has the same effect on every call. |
| `L169_43_x` | line 169: `u32 prefix = (n >= 16u) ? 0xFFFFu : ((1u << n) - 1u);` becomes `u32 prefix = (n >= 16u) ? 0xFFFFu : ((1u >> n) - 1u);` | The initial prefix only needs the bits of the values 0 to n - 1. Extra bits at n or above are never read (every test uses a value below n), and for n = 16 the expression (1 << 16) - 1 is 0xFFFF, the same as the constant. So the prefix has the same effect on every call. |
| `L169_18_x_2` | line 169: `u32 prefix = (n >= 16u) ? 0xFFFFu : ((1u << n) - 1u);` becomes `u32 prefix = (n < 16u) ? 0xFFFFu : ((1u << n) - 1u);` | The initial prefix only needs the bits of the values 0 to n - 1. Extra bits at n or above are never read (every test uses a value below n), and for n = 16 the expression (1 << 16) - 1 is 0xFFFF, the same as the constant. So the prefix has the same effect on every call. |
| `L169_21_15u` | line 169: `u32 prefix = (n >= 16u) ? 0xFFFFu : ((1u << n) - 1u);` becomes `u32 prefix = (n >= 15u) ? 0xFFFFu : ((1u << n) - 1u);` | The initial prefix only needs the bits of the values 0 to n - 1. Extra bits at n or above are never read (every test uses a value below n), and for n = 16 the expression (1 << 16) - 1 is 0xFFFF, the same as the constant. So the prefix has the same effect on every call. |
| `L169_21_17u` | line 169: `u32 prefix = (n >= 16u) ? 0xFFFFu : ((1u << n) - 1u);` becomes `u32 prefix = (n >= 17u) ? 0xFFFFu : ((1u << n) - 1u);` | The initial prefix only needs the bits of the values 0 to n - 1. Extra bits at n or above are never read (every test uses a value below n), and for n = 16 the expression (1 << 16) - 1 is 0xFFFF, the same as the constant. So the prefix has the same effect on every call. |
| `L169_40_0u` | line 169: `u32 prefix = (n >= 16u) ? 0xFFFFu : ((1u << n) - 1u);` becomes `u32 prefix = (n >= 16u) ? 0xFFFFu : ((0u << n) - 1u);` | The initial prefix only needs the bits of the values 0 to n - 1. Extra bits at n or above are never read (every test uses a value below n), and for n = 16 the expression (1 << 16) - 1 is 0xFFFF, the same as the constant. So the prefix has the same effect on every call. |
| `L169_40_2u` | line 169: `u32 prefix = (n >= 16u) ? 0xFFFFu : ((1u << n) - 1u);` becomes `u32 prefix = (n >= 16u) ? 0xFFFFu : ((2u << n) - 1u);` | The initial prefix only needs the bits of the values 0 to n - 1. Extra bits at n or above are never read (every test uses a value below n), and for n = 16 the expression (1 << 16) - 1 is 0xFFFF, the same as the constant. So the prefix has the same effect on every call. |
| `L173_27_0u` | line 173: `const u32 m1 = n - p - 1u;` becomes `const u32 m1 = n - p - 0u;` | The feasibility test at the pivot level never rejects a candidate: with m1 = 1 (p = n - 2) the only candidate is d[n - 1] above d[n - 2], and the value left for the last position is d[n - 2], which cannot be n - 1 (that would leave no candidate above it); with m1 of 2 or more every table entry t[m1][k] is positive (it is at least D_m1). The changed row or column index stays inside the initialised part of the row (the extra counted value is p itself, and all values from p up to n - 1 cannot be free together with a candidate below p), so the test result is the same. |
| `L174_44_0u` | line 174: `const u32 c1 = free_from(prefix, n, p + 1u);` becomes `const u32 c1 = free_from(prefix, n, p + 0u);` | The feasibility test at the pivot level never rejects a candidate: with m1 = 1 (p = n - 2) the only candidate is d[n - 1] above d[n - 2], and the value left for the last position is d[n - 2], which cannot be n - 1 (that would leave no candidate above it); with m1 of 2 or more every table entry t[m1][k] is positive (it is at least D_m1). The changed row or column index stays inside the initialised part of the row (the extra counted value is p itself, and all values from p up to n - 1 cannot be free together with a candidate below p), so the test result is the same. |
| `L177_40_x` | line 177: `if (v == p \|\| ((prefix >> v) & 1u) != 0u) {` becomes `if (v == p \|\| ((prefix >> v) & 1u) > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L180_22_x` | line 180: `if (tb.t[m1][(v > p) ? c1 - 1u : c1] != 0u) {` becomes `if (tb.t[m1][(v >= p) ? c1 - 1u : c1] != 0u) {` | The position itself is skipped earlier in the same loop (`v == i` or `v == p` continues), so `v > i` and `v >= i` differ only for a value that is never reached. |
| `L180_42_x` | line 180: `if (tb.t[m1][(v > p) ? c1 - 1u : c1] != 0u) {` becomes `if (tb.t[m1][(v > p) ? c1 - 1u : c1] > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L180_34_0u` | line 180: `if (tb.t[m1][(v > p) ? c1 - 1u : c1] != 0u) {` becomes `if (tb.t[m1][(v > p) ? c1 - 0u : c1] != 0u) {` | The feasibility test at the pivot level never rejects a candidate: with m1 = 1 (p = n - 2) the only candidate is d[n - 1] above d[n - 2], and the value left for the last position is d[n - 2], which cannot be n - 1 (that would leave no candidate above it); with m1 of 2 or more every table entry t[m1][k] is positive (it is at least D_m1). The changed row or column index stays inside the initialised part of the row (the extra counted value is p itself, and all values from p up to n - 1 cannot be free together with a candidate below p), so the test result is the same. |
| `L191_27_x` | line 191: `for (u32 i = p + 1u; i < n; ++i) {` becomes `for (u32 i = p + 1u; i <= n; ++i) {` | The extra iteration is never reached with a live candidate or does nothing: in the candidate loops a candidate is always found before the value n (the parent state has a positive completion count); in the completion loop at i = n every value is already used, so every value is skipped and nothing is written or indexed. |
| `L194_25_x` | line 194: `for (u32 v = 0u; v < n; ++v) {` becomes `for (u32 v = 0u; v <= n; ++v) {` | The extra iteration is never reached with a live candidate or does nothing: in the candidate loops a candidate is always found before the value n (the parent state has a positive completion count); in the completion loop at i = n every value is already used, so every value is skipped and nothing is written or indexed. |
| `L195_40_x` | line 195: `if (v == i \|\| ((used >> v) & 1u) != 0u) {` becomes `if (v == i \|\| ((used >> v) & 1u) > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L198_24_x` | line 198: `if (tb.t[mm][(v > i) ? cc - 1u : cc] != 0u) {` becomes `if (tb.t[mm][(v >= i) ? cc - 1u : cc] != 0u) {` | The position itself is skipped earlier in the same loop (`v == i` or `v == p` continues), so `v > i` and `v >= i` differ only for a value that is never reached. |
| `L198_44_x` | line 198: `if (tb.t[mm][(v > i) ? cc - 1u : cc] != 0u) {` becomes `if (tb.t[mm][(v > i) ? cc - 1u : cc] > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |

One mutant that survived the screen only, `L198_33_x`, was killed by the full suite (E2 or E3), so the screen alone was not enough for it. A mutant that survived before the high-bits case was added, `L29_10_15u` (the 4n bit test skipped for n = 15), is now killed by that case.

### Hand-written mutants: 103

98 behavioural mutants for the check order, the size boundaries, the writes on failure, the result codes, the D_n recurrence, the table recurrence, the mask validity tests, the rank and unrank indexes, and the pivot and completion choice: 76 killed, 16 abnormal ends, 6 survived (all equivalent), 76 + 16 + 6 = 98. Plus 5 cost mutants in their own class below (98 + 5 = 103).

| mutant | what it changes | result |
| --- | --- | --- |
| `size_before_null_count` | check order (size before null) | killed |
| `size_before_null_rank` | check order (size before null) | killed |
| `size_before_null_unrank` | check order (size before null) | killed |
| `size_before_null_next` | check order (size before null) | killed |
| `null_removed_count` | null check removed | abnormal end: store to null pointer of type 'uint64_t' |
| `size_ge_count` | size boundary | killed |
| `size_gt_21_count` | size boundary | killed |
| `size_ge_rank` | size boundary | killed |
| `size_gt_17_rank` | size boundary | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `size_removed_rank` | size check removed | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `size_ge_unrank` | size boundary | killed |
| `size_gt_17_unrank` | size boundary | abnormal end: stack-buffer-overflow |
| `size_removed_unrank` | size check removed | abnormal end: stack-buffer-overflow |
| `size_ge_next` | size boundary | killed |
| `size_gt_17_next` | size boundary | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `size_removed_next` | size check removed | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `wfail_toolarge` | writes on failure | killed |
| `wfail_badmask_rank` | writes on failure | killed |
| `wfail_badmask_next` | writes on failure | killed |
| `wfail_ranktoolarge` | writes on failure | killed |
| `wfail_nonext` | writes on failure | killed |
| `code_toolarge_badarg` | result codes | killed |
| `code_ranktoolarge_badmask` | result codes | killed |
| `code_nonext_ok` | result codes | killed |
| `code_badmask_badarg` | result codes | killed |
| `ranktoolarge_gt` | RankTooLarge boundary | killed |
| `ranktoolarge_d_minus_1` | RankTooLarge boundary | killed |
| `count_prev_init` | D_n recurrence start | killed |
| `count_cur_init` | D_n recurrence start | killed |
| `count_loop_start` | D_n recurrence start | killed |
| `count_factor` | D_n recurrence factor | killed |
| `count_sum_prev_dropped` | D_n recurrence sum | killed |
| `count_n0_removed` | n = 0 | killed |
| `count_loop_short` | D_n loop bound | killed |
| `table_fact_start` | table factorial | killed |
| `table_fact_add` | table factorial | killed |
| `table_k_short` | table k bound | killed |
| `table_m_short` | table m bound | killed |
| `table_add` | table recurrence (add) | killed |
| `table_col` | table recurrence (column) | killed |
| `table_row` | table recurrence (row) | killed |
| `decode_high_n16` | n = 16 (shift by 64) | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `decode_high_shift` | mask bit at 4n | killed |
| `decode_high_shift_low` | mask bit at 4n | abnormal end: shift exponent 4294967292 is too large for 64-bit type 'long unsigned  |
| `decode_high_removed` | mask bit test removed | killed |
| `decode_value_gt_n` | value boundary | killed |
| `decode_fixed_ge` | fixed-point boundary | killed |
| `decode_fixed_removed` | fixed-point test removed | killed |
| `decode_repeat_removed` | repeat test removed | killed |
| `decode_used_not_set` | repeat bookkeeping | killed |
| `decode_nibble_mask` | nibble width | killed |
| `decode_digit_shift` | digit position | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `decode_d_not_stored` | digit store | killed |
| `free_from_off` | free_from range | abnormal end: index 4294967295 out of bounds for type 'long unsigned int [17]' |
| `free_from_incl` | free_from range | killed |
| `free_from_used` | free_from test | abnormal end: index 4294967295 out of bounds for type 'long unsigned int [17]' |
| `pack_shift` | pack shift | killed |
| `pack_or` | pack combine | killed |
| `rank_k_plain` | rank completion index | killed |
| `rank_k_ge` | rank completion index | survived (equivalent): The position itself is skipped earlier in the same loop (`v == i` or `v == p` continues), so `v > i` and `v >= i` differ only for a value that is never reached. |
| `rank_k_swapped` | rank completion index | abnormal end: index 4294967295 out of bounds for type 'long unsigned int [17]' |
| `rank_m1` | rank completion row | killed |
| `rank_c1_from` | rank free count | killed |
| `rank_loop_incl` | rank candidate bound | killed |
| `rank_fixed_skip_removed` | rank skips the position itself | killed |
| `rank_used_skip_removed` | rank skips used values | killed |
| `rank_assign` | rank sum | killed |
| `rank_used_not_set` | rank bookkeeping | killed |
| `unrank_lt_le` | unrank choice | killed |
| `unrank_sub_removed` | unrank subtraction | killed |
| `unrank_k_plain` | unrank completion index | killed |
| `unrank_k_ge` | unrank completion index | survived (equivalent): The position itself is skipped earlier in the same loop (`v == i` or `v == p` continues), so `v > i` and `v >= i` differ only for a value that is never reached. |
| `unrank_m1` | unrank completion row | killed |
| `unrank_c1_from` | unrank free count | killed |
| `unrank_fixed_skip_removed` | unrank skips the position itself | killed |
| `unrank_used_skip_removed` | unrank skips used values | killed |
| `unrank_used_not_set` | unrank bookkeeping | killed |
| `unrank_notfound_ok` | unreachable branch | survived (equivalent): This branch is not reachable: at every position the completion counts of the candidates add up to the completion count of the state, and the rank is below that sum (below D_n at the first position), so a candidate is always found. A changed return code there cannot be observed. |
| `unrank_pack_n` | unrank pack | abnormal end: load of address 0x7ffdfb533e70 with insufficient space for an object o |
| `next_prefix_not_cleared` | next prefix bookkeeping | killed |
| `next_prefix_init_zero` | next prefix bookkeeping | killed |
| `next_scan_skips_p0` | next pivot scan | killed |
| `next_pick_from_dp` | next candidate start | killed |
| `next_pick_from_dp2` | next candidate start | killed |
| `next_pick_largest` | next picks the largest candidate | killed |
| `next_feasible_removed` | next candidate feasibility | survived (equivalent): The feasibility test at the pivot level never rejects a candidate: with m1 = 1 (p = n - 2) the only candidate is d[n - 1] above d[n - 2], and the value left for the last position is d[n - 2], which cannot be n - 1 (that would leave no candidate above it); with m1 of 2 or more every table entry t[m1][k] is positive (it is at least D_m1). The changed row or column index stays inside the initialised part of the row (the extra counted value is p itself, and all values from p up to n - 1 cannot be free together with a candidate below p), so the test result is the same. |
| `next_k_plain` | next candidate index | survived (equivalent): The feasibility test at the pivot level never rejects a candidate: with m1 = 1 (p = n - 2) the only candidate is d[n - 1] above d[n - 2], and the value left for the last position is d[n - 2], which cannot be n - 1 (that would leave no candidate above it); with m1 of 2 or more every table entry t[m1][k] is positive (it is at least D_m1). The changed row or column index stays inside the initialised part of the row (the extra counted value is p itself, and all values from p up to n - 1 cannot be free together with a candidate below p), so the test result is the same. |
| `next_c1_from` | next free count | survived (equivalent): The feasibility test at the pivot level never rejects a candidate: with m1 = 1 (p = n - 2) the only candidate is d[n - 1] above d[n - 2], and the value left for the last position is d[n - 2], which cannot be n - 1 (that would leave no candidate above it); with m1 of 2 or more every table entry t[m1][k] is positive (it is at least D_m1). The changed row or column index stays inside the initialised part of the row (the extra counted value is p itself, and all values from p up to n - 1 cannot be free together with a candidate below p), so the test result is the same. |
| `next_prefix_skip_removed` | next skips prefix values | abnormal end: index 4294967295 out of bounds for type 'long unsigned int [17]' |
| `next_fixed_skip_removed` | next skips the position itself | killed |
| `next_none_n` | next none marker | killed |
| `next_comp_largest` | next completion largest first | abnormal end: index 4294967295 out of bounds for type 'long unsigned int [17]' |
| `next_comp_feasible_removed` | next completion feasibility | killed |
| `next_comp_used_not_set` | next completion bookkeeping | killed |
| `next_used_init` | next completion bookkeeping | killed |
| `next_d_p_not_set` | next pivot store | killed |
| `next_comp_start` | next completion start | killed |
| `next_pack_n` | next pack | killed |

### Cost mutants: 5

Same results, a value-equivalent change that only costs time, measured on the whole suite in the same harness against the baseline of 31.9 s. They are their own class: not kills and not survivors of the behavioural class.

| mutant | what it changes | full suite | against 31.9 s |
| --- | --- | --- | --- |
| `cost_rank_table_each_position` | rank rebuilds the table at every position | 110.0 s | +245% |
| `cost_unrank_table_each_position` | unrank rebuilds the table at every position | 72.7 s | +128% |
| `cost_next_validate_twice` | next validates the word twice | 33.1 s | +4% |
| `cost_count_twice` | count runs the recurrence twice | 32.2 s | +1% |
| `cost_rank_free_from_per_candidate` | rank recounts the free values for every candidate | 37.5 s | +18% |

`cost_rank_table_each_position` and `cost_unrank_table_each_position` are clear regressions of the suite time and `cost_rank_free_from_per_candidate` a smaller one; `cost_next_validate_twice` and `cost_count_twice` show no effect above the noise of the harness (a second validation or a second recurrence is cheap next to the table build). The tests assert no timing, so a cost regression is visible only in the measured suite time, as here.

Totals: 388 mechanical + 103 hand-written = 491 mutants.

## Not run

- MSVC, Clang, Windows, Android and any CI job: no result is claimed here.
- A build without sanitizers was run for the plain timings only (the same assertions, passing).
- E2 is exhaustive only for n up to 11; for n = 12 to 16 only the sampled ranks and chains were run (a tiny fraction of D_16 = 7697064251745), so most derangements of those sizes were never enumerated. The exhaustive mask sweep covers n up to 5; for n = 6 to 16 the invalid masks are the seeded classes above.
- Fuzzing, valgrind, 32-bit and big-endian builds, optimisation levels other than `-O1`.
