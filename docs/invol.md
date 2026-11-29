# invol: ranking of involutions (permutations with p(p(i)) = i)

Code: `core/invol/invol.cpp` (contract in `core/invol/invol.h`, untouched). Tests: `tests/invol/invol_tests.cpp`. Reference: `tools/invol_ref.py`. Evidence label: unit tests only (local, gcc 11.4.0 with `-O1` and ASan + UBSan, one CPU, serial). Nothing in this file is a CI, MSVC, Clang, Windows or Android result.

## Rule

- An involution of n elements (n at most 16) is a permutation p of 0 to n - 1 with p(p(i)) = i for every i, so every cycle has length 1 or 2 and fixed points are allowed. It is stored as a u64 mask with four bits per value, p(0) in the most significant used nibble and p(n - 1) in bits 3 to 0. The ranks are the lexicographic order of p(0), p(1), ..., which is the numeric order of the masks, from 0 to I_n - 1 with no gaps.
- `invol_count` also works for n up to 31 (I_31 = 3666624057550245376 is the largest involution number below 2^64; I_32 = 22481059424730751232 does not fit). n above 31 gives TooLarge.
- Check order for every function: a null output pointer (NullArgument, even when n is bad); then the size limit (count: n above 31 is TooLarge; the others: n above 16 is BadArgument); then, for a mask, an invalid mask (BadMask); then, for unrank, a rank of I_n or more (RankTooLarge); next gives NoNext at the last involution. Nothing is written to `*out` on a failure.
- A mask is valid when it has no bit at position 4n or above (nothing is tested for n = 16), every value is below n, the values are all different, and p(p(i)) = i for every i. n = 0 and n = 1 each have exactly one involution, mask 0.
- Pure integer. No heap, recursion, mutable statics, static or constexpr tables, 128-bit types, builtins or intrinsics. One per-call local table of 17 u64 and local arrays of 16. No unsigned difference is compared with zero: the differences in the code (`k - 1u`, `k - 2u`, `f - 1u`, `n - 1u - i`) are table indexes, shift amounts and factors only, and the tests compare with equality and ordering of values.

## Method

- `invol_count`: I_0 = 1, I_1 = 1, I_k = I_(k-1) + (k - 1) I_(k-2), iterated from k = 2 with two running values.
- A local table t[k] = I_k for k up to n is built the same way (17 entries, so t[1] is always in range).
- Ranking walks the positions i = 0 to n - 1 and keeps the set of forced positions: when p(j) = v for an earlier j with v above j, position v is forced and its value is j. A forced position has one choice and adds nothing. At a free position i with f free positions above it, the involutions with p(i) = i number I_f (the f free positions above are still free), and those with p(i) = v for a free v above i number I_(f-1) each. In rank order the choice p(i) = i comes first, then the free values above i in increasing order, so the rank adds nothing for p(i) = i, and for p(i) = v it adds I_f plus I_(f-1) times the number of free positions strictly between i and v.
- Unrank is the inverse: at a free position, if the rank is below I_f the value is i; otherwise subtract I_f, divide by I_(f-1) to get the index of the free value above i, keep the remainder.
- `invol_next`: validate the mask, rank it, return NoNext if the rank plus one is I_n, otherwise unrank the rank plus one. The header leaves the method free; the peer accepted this method at the gate. There is no loop over ranks.
- Cost: at most n positions, each with at most 16 free-position steps: a few hundred elementary steps per call after a table build of at most 15 additions.

## Proofs of the bounds

- **Count.** Every step k adds (k - 1) I_(k-2) to I_(k-1) and gives I_k, so the product and the sum are at most I_k. For k up to 31 that is at most I_31 = 3666624057550245376, below 2^64 = 18446744073709551616 (checked with exact integers in the reference, together with I_32 = 22481059424730751232 being above 2^64 - 1). n = 32 and above is rejected by the size check before any arithmetic, so I_32 is never formed.
- **Table and ranks.** The table has I_k for k at most 16, at most I_16 = 46206736, and each product (k - 1) I_(k-2) is at most that. A rank is a sum of counts of disjoint sets of involutions, at most I_n - 1, so at most 46206735. The product (free positions between) times I_(f-1) is at most I_n.
- **Unsigned differences.** `k - 1u` and `k - 2u` have k at least 2. In rank, `f - 1u` is evaluated only at a free position whose value is not i, and then a free position above exists, so f is at least 1. In unrank, `f - 1u` is evaluated only when the rank is at least I_f; at a free position with f free positions above, the rank is below I_(f+1) (the number of involutions of the free positions), so f = 0 would mean a rank below I_1 = 1 and the first branch is taken. `n - 1u - i` has i below n.
- **Shifts.** The mask shifts are by 4n (only for n at most 15), by 4(n - 1 - i) (at most 60) when reading a value, and by 4 when packing. No shift is by 64 or more. The set shifts `1u << v` have v at most 15.
- **Termination.** Every loop has a fixed bound (n, 16 or 17).

## Tests

Expected values come from `tools/invol_ref.py` (stdlib only; word-wise FNV-1a 64 digests, h = (h xor x) * 0x100000001B3 mod 2^64, offset 0xCBF29CE484222325) and from in-test oracles that use other methods: a table-free direct successor rule on the value list (the rightmost position that can take a larger value, then every remaining free position a fixed point), the pairing formula I_n = sum over k of C(n, 2k) (2k - 1)!!, a cycle walk to classify masks, and round trips (rank of unrank, next against unrank of the rank plus one). The reference computes I_n by the closed form sum n! / (2^k k! (n - 2k)!) and checks it against the recurrence; its enumeration of all involutions in lexicographic order is a direct successor rule that uses no counting, no rank and no unrank, and it is cross-checked against a brute-force sorted list of the permutations for n up to 8. The sampled ranks and the successors of the n = 16 extent come from that enumeration streamed in order, so the reference for next never depends on rank or unrank.

- **Header examples and arguments.** Every example of the header (count, rank, unrank, next, invalid masks), the count examples for n = 0 to 12, 16, 20, 30 and 31, n = 32 and 4294967295 TooLarge, and that `*out` is untouched on every failure.
- **Count.** n = 0 to 31 against the pairing formula and the recurrence, the digest of the 32 values `0xE7ABF04E3088346D`, and n = 32, 33, 40, 64, 100, 65536, 4294967294 and 4294967295 give TooLarge with the output untouched.
- **Exhaustive n = 0 to 13**: 757584 involutions. Every word: unrank at its rank, rank, next against unrank of the rank plus one, and against the table-free successor; the last word gives NoNext. One digest per n against the reference.
- **Exhaustive n = 14 (2390480 words) and n = 15 (10349536 words).** The same checks (n = 14 also against the table-free successor; n = 15 against unrank of the rank plus one), digests against the reference.
- **Exhaustive n = 16 (46206736 words) in two cases**, split by the first value k of the word (a group has I_15 = 10349536 words for k = 0 and I_14 = 2390480 for each k from 1 to 15): the first case is the groups k = 0 to 5 (22303936 words, ranks 0 to 22303935) and the second is k = 6 to 15 (23902800 words, ranks 22303936 to 46206735). Per word: unrank, rank, next equal to unrank of the rank plus one, the words strictly increase; one digest per group against the reference (the last group includes the NoNext word). The reference checks the group sizes while streaming.
- **Exhaustive masks for n = 0 to 6.** Every one of the 16^n masks below 16^n (17895697 masks): the valid masks in numeric order have the ranks 0, 1, 2, ..., every other mask gives BadMask for rank and next with the output untouched, and the class counts equal the reference (table below).
- **Class A (a bit at 4n or above), n = 0 to 15.** A valid low part plus bits at 4n or above: the first, second, middle, second last and last involution of n, each with every single bit from 4n to 63 set and with all of them set. All must be BadMask for rank and next. n = 16 has no such bit, so class A is empty there.
- **Classes B, C, D1 and D2 by construction, n = 3 to 16.** A valid low part with one bad property, 60 random involutions per n from a fixed xorshift64 seed: B sets one nibble to every value from n to 15; C overwrites one nibble with a different value of another position; D1 puts a 3-cycle (both orientations) on three fixed points of the involution; D2 puts a cycle of length 4 to 8 (both orientations) on fixed points. The test classifies each mask itself and rejects any that is not of the intended class. In the test source these are the classes B, C, D and E (D is D1 and E is D2). The single full cycle of length n is also tried for every n.
- **Boundary words for next, every n = 0 to 16.** For each q below n: the last word with q leading fixed points (the tail reversed), and the first word with p(q) above q; plus the first, second, middle, second last and last involution of n. Each is checked against the table-free successor, the rank of the result equal to the rank plus one, and NoNext at the last word (`341` words in all). The word with q leading fixed points and a reversed tail has its successor change position q - 1, so every pivot position of next is covered at every n.
- **Check order, writes on failure, RankTooLarge.** A null pointer is checked first with a bad size, a bad mask or a bad rank; the size before the mask; the mask before the NoNext test; RankTooLarge at I_n, I_n + 1 and 2^64 - 1 for every n from 0 to 16; no write on any failure.
- **Sampled ranks, n = 5 to 16.** 2000 ranks per n, r_k = ((k * 0x9E3779B97F4A7C15) mod 2^64) mod I_n for k = 0 to 1999; the digest of (r, unrank(r), next of that word or the NoNext word) equals the digest the reference gets by streaming its enumeration, and rank inverts unrank.

### Invalid mask classes and exact counts

Each mask is classified by its first failing property, in this order: A a bit at 4n or above; B a value at or above n; C a repeated value (all values below n); D1 all values distinct and below n, with at least one 3-cycle; D2 all values distinct and below n, no 3-cycle, at least one cycle of length 4 or more. For all masks below 16^n the exhaustive counts are exact (reference `classes N`, equal to the test):

| n | masks | valid (I_n) | B | C | D1 | D2 |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | 1 | 1 | 0 | 0 | 0 | 0 |
| 1 | 16 | 1 | 15 | 0 | 0 | 0 |
| 2 | 256 | 2 | 252 | 2 | 0 | 0 |
| 3 | 4096 | 4 | 4069 | 21 | 2 | 0 |
| 4 | 65536 | 10 | 65280 | 232 | 8 | 6 |
| 5 | 1048576 | 26 | 1045451 | 3005 | 40 | 54 |
| 6 | 16777216 | 76 | 16730560 | 45936 | 200 | 444 |


The closed forms hold for every n: B = 16^n - n^n, C = n^n - n!, D1 + D2 = n! - I_n. Unattainable counts, named exactly: class A is empty at n = 16 (no bit at 4n or above exists); class B is empty at n = 16 (every 4-bit value is below 16) and at n = 0 (no value exists); class C is empty at n = 0 and 1; class D1 is empty for n at most 2; class D2 is empty for n at most 3 (the smallest cycle of length 4 needs four elements). At n = 0 the only mask below 16^0 is 0, which is valid, so the classes B to D2 have 0 masks there and class A has masks only above 4n.

For n = 7 to 16 only the constructed sets are run (n = 3 to 6 are shown too, next to their exhaustive counts above). Each entry is attempts / distinct masks (the construction repeats a mask now and then, so distinct is at most attempts):

| n | B | C | D1 | D2 |
| --- | --- | --- | --- | --- |
| 3 | 2340 / 156 | 360 / 18 | 42 / 2 | 0 / 0 |
| 4 | 2880 / 480 | 720 / 96 | 104 / 8 | 26 / 2 |
| 5 | 3300 / 1045 | 1200 / 328 | 278 / 40 | 40 / 4 |
| 6 | 3600 / 1740 | 1800 / 806 | 592 / 128 | 112 / 28 |
| 7 | 3780 / 2646 | 2520 / 1652 | 926 / 434 | 152 / 72 |
| 8 | 3840 / 3072 | 3360 / 2602 | 1576 / 808 | 218 / 136 |
| 9 | 3780 / 3528 | 4320 / 3964 | 1534 / 1354 | 218 / 194 |
| 10 | 3600 / 3420 | 5400 / 5098 | 2664 / 2400 | 324 / 298 |
| 11 | 3300 / 3245 | 6600 / 6464 | 3220 / 3150 | 374 / 366 |
| 12 | 2880 / 2880 | 7920 / 7916 | 4464 / 4464 | 412 / 412 |
| 13 | 2340 / 2340 | 9360 / 9350 | 6096 / 6096 | 436 / 436 |
| 14 | 1680 / 1680 | 10920 / 10918 | 9016 / 9016 | 520 / 520 |
| 15 | 900 / 900 | 12600 / 12598 | 9430 / 9430 | 512 / 512 |
| 16 | 0 / 0 | 14400 / 14400 | 12256 / 12256 | 552 / 552 |


Class A (n = 0 to 15, 5 words times (64 - 4n) single bits plus the all-bits mask per word, attempts / distinct):

| n | attempts / distinct |
| --- | --- |
| 0 | 325 / 65 |
| 1 | 305 / 61 |
| 2 | 285 / 114 |
| 3 | 265 / 212 |
| 4 | 245 / 245 |
| 5 | 225 / 225 |
| 6 | 205 / 205 |
| 7 | 185 / 185 |
| 8 | 165 / 165 |
| 9 | 145 / 145 |
| 10 | 125 / 125 |
| 11 | 105 / 105 |
| 12 | 85 / 85 |
| 13 | 65 / 65 |
| 14 | 45 / 45 |
| 15 | 25 / 25 |
| 16 | 0 / 0 (empty) |


The classes A and B at n = 16 have 0 attempts and 0 distinct: these are the unattainable ones. D2 at n = 3 has 0 attempts for the same reason (no 4-cycle fits in three elements).

## Measured suite times (local)

One CPU, serial, gcc 11.4.0 at `-O1`, measured with Catch2 durations; this is not a CI time and not a timing assertion (the tests assert none).

| case | fully sanitized (ASan + UBSan) | plain objects, sanitized Catch2 |
| --- | --- | --- |
| n 16 groups 6 to 15 | 25.49 s | 14.75 s |
| n 16 groups 0 to 5 | 22.80 s | 14.23 s |
| exhaustive n 15 | 10.17 s | 6.48 s |
| exhaustive n 14 | 2.50 s | 1.22 s |
| invalid classes exhaustive n 0 to 6 | 0.71 s | 0.28 s |
| exhaustive n 0 to 13 | 0.72 s | 0.39 s |
| classes B C D E by construction n 3 to 16 | 0.07 s | 0.03 s |
| sampled ranks against the reference | 0.02 s | 0.01 s |
| the other 5 cases (header, count, class A, next boundaries, check order) | 0.00 s together | 0.00 s together |
| whole suite, 13 cases | 62.5 s | 37.4 s |


Every case is under 30 s (the two n = 16 cases are the longest). No extent was reduced.

## Mutation testing (local)

Files: `core/invol/invol.cpp` md5 `308007acd2cc1ee3c56c933a51a53ac7`, `tests/invol/invol_tests.cpp` md5 `6302cbd0929cc5bdfc2bdf4a0dbcdfa0`, `tools/invol_ref.py` md5 `3432c97009232b290514d1854c7bf330`. Each mutant is a copy of the library with one change, compiled with ASan + UBSan and `-fno-sanitize-recover`, linked with the plain test object. Every loop of every mutant (mechanical and hand-written) carries a step limit of 3000000 iterations. All runs were serial. The screen runs the 9 cases other than the n = 14, n = 15 and n = 16 exhaustive cases; every mutant that survived the screen was then run alone on the whole suite (all 13 cases), and survivors are only those that passed it. The whole set (mechanical and hand-written) was run on the final files above. A baseline run of the unmutated library in the same harness takes 56.7, 56.0, 56.0 s.

Each mutant is in exactly one class. Timeouts are not counted as kills, and no mutant was classed by a wall-clock timeout: none occurred (0 timeouts). The mutants whose loop reached the step limit are reported as "step-limited, non-termination not proven".

### Mechanical mutants: 287

Operator, boundary, constant, result-code and statement mutations of every code line of `invol.cpp` (the name is `L<line>_<column>_<new text>`):

- 40 failed to compile.
- 18 abnormal ends (sanitizer abort), each diagnosed below.
- 216 killed by an assertion failure (216 in the screen, 0 more on the full suite).
- 1 step-limited, non-termination not proven: `L123_21_x_2`.
- 12 survived the whole suite; each is value-equivalent, with the argument below.
- 40 + 18 + 216 + 1 + 12 = 287.

Abnormal ends (diagnosis, count, names):

- 10: shift exponent too large for a 64-bit value: `L20_8_x`, `L20_14_x`, `L20_10_17u`, `L20_27_5u`, `L23_21_x`, `L24_52_x`, `L24_57_x`, `L24_45_5u`, `L24_55_0u`, `L24_55_2u`
- 4: division by zero (a table entry became 0): `L11_9_0u`, `L12_21_x_2`, `L12_15_3u`, `L13_20_x`
- 2: write past a local array (AddressSanitizer): `L13_14_x`, `L13_53_x`
- 2: index past the end of a local array: `L77_21_x`, `L106_21_x`

All abnormal ends are an index, a shift or a division that the sanitizers caught in the mutated code, where the original code is well defined; none is a test failure and none is counted as a kill.

Survivors:

| mutant | mutation | why it cannot change a result |
| --- | --- | --- |
| `L20_35_x` | line 20: `if (n < 16u && (mask >> (4u * n)) != 0u) {` becomes `if (n < 16u && (mask >> (4u * n)) > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L42_28_x` | line 42: `if (((forced >> v) & 1u) == 0u) {` becomes `if (((forced >> v) & 1u) <= 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L55_28_x` | line 55: `if (((forced >> i) & 1u) != 0u) {` becomes `if (((forced >> i) & 1u) > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L58_12_x` | line 58: `if (p[i] != i) {` becomes `if (p[i] > i) {` | At a position that no earlier position forces, a valid word has p(i) at least i (a value below i would mean p(p(i)) = i is a forced position), so `p[i] != i` and `p[i] > i` are the same test. |
| `L62_32_x` | line 62: `if (((forced >> v) & 1u) == 0u) {` becomes `if (((forced >> v) & 1u) <= 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L78_28_x` | line 78: `if (((forced >> i) & 1u) != 0u) {` becomes `if (((forced >> i) & 1u) > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L90_12_1u` | line 90: `u32 w = 0u;` becomes `u32 w = 1u;` | `w` is false-initialised only to be overwritten: a candidate is always found because the index idx is below the number of free positions above i (the rank is below I_(f+1) at a free position), so the initial value is never read. |
| `L91_27_x` | line 91: `for (u32 v = i + 1u; v < n; ++v) {` becomes `for (u32 v = i + 1u; v <= n; ++v) {` | The extra iteration (v = n) is never reached with `seen` equal to `idx`: idx is below the number of free positions above i, so the candidate is found at a value below n and the loop breaks first. |
| `L92_30_x` | line 92: `if (((forced >> v) & 1u) != 0u) {` becomes `if (((forced >> v) & 1u) > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L96_9_x` | line 96: `w = v;` becomes `w += v;` | `w` is 0 before the assignment, so `w += v` stores the same value. |
| `L97_8_x` | line 97: `break;` becomes `;` | After `w = v` the counter `seen` is incremented (the `if` block ends), so `seen == idx` is false for every later value; without the `break` the loop does nothing more that matters. |
| `L123_15_1u` | line 123: `for (u32 k = 2u; k <= n; ++k) {` becomes `for (u32 k = 1u; k <= n; ++k) {` | With k = 1 the step adds 0 * prev to cur: prev becomes I_1 = 1 and cur stays 1, the same state as before the loop, so starting at k = 1 changes nothing. |

### Hand-written mutants: 116

111 behavioural mutants for the check order, the size boundaries, the writes on failure, the result codes, the RankTooLarge and NoNext tests, the rank plus one step of next, the I_n recurrence, the table recurrence, the mask validity tests, the free-position count, and the rank and unrank arithmetic: 89 killed, 17 abnormal ends, 1 step-limited, 4 survived (all equivalent), 89 + 17 + 1 + 4 = 111. Plus 5 cost mutants in their own class below (111 + 5 = 116). The NoNext test and the rank plus one step have their own mutants (`nonext_*`, `next_step_*`).

| mutant | what it changes | result |
| --- | --- | --- |
| `size_before_null_count` | check order (size before null) | killed |
| `size_before_null_rank` | check order (size before null) | killed |
| `size_before_null_unrank` | check order (size before null) | killed |
| `size_before_null_next` | check order (size before null) | killed |
| `null_removed_count` | null check removed | abnormal end: store to null pointer of type 'uint64_t' |
| `null_removed_rank` | null check removed | abnormal end: store to null pointer of type 'uint64_t' |
| `null_removed_unrank` | null check removed | abnormal end: store to null pointer of type 'uint64_t' |
| `null_removed_next` | null check removed | abnormal end: store to null pointer of type 'uint64_t' |
| `size_ge_count` | size boundary | killed |
| `size_gt_32_count` | size boundary | killed |
| `size_removed_count` | size check removed | step-limited, non-termination not proven |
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
| `code_badmask_next_nonext` | result codes | killed |
| `ranktoolarge_gt` | RankTooLarge boundary | killed |
| `ranktoolarge_minus1` | RankTooLarge boundary | killed |
| `ranktoolarge_removed` | RankTooLarge test removed | killed |
| `nonext_removed` | NoNext test removed | killed |
| `nonext_eq_r` | NoNext boundary | killed |
| `nonext_plus2` | NoNext boundary | killed |
| `nonext_minus1` | NoNext boundary | killed |
| `nonext_ge` | NoNext boundary | survived (equivalent): `r + 1u` is at most I_n (r is a rank below I_n), so `r + 1u >= t[n]` and `r + 1u == t[n]` are the same test. |
| `next_step_r` | next rank + 1 step | killed |
| `next_step_r2` | next rank + 1 step | killed |
| `next_step_rm1` | next rank + 1 step | killed |
| `next_no_decode` | next mask check removed | killed |
| `rank_no_decode` | rank mask check removed | killed |
| `next_n_in_table` | next table size | abnormal end: stack-buffer-overflow |
| `unrank_n_in_table` | unrank table size | abnormal end: stack-buffer-overflow |
| `count_prev_init` | I_n recurrence start | killed |
| `count_cur_init` | I_n recurrence start | killed |
| `count_loop_start` | I_n recurrence start | killed |
| `count_factor` | I_n recurrence factor | killed |
| `count_factor_cur` | I_n recurrence factor | killed |
| `count_sum_dropped` | I_n recurrence sum | killed |
| `count_loop_short` | I_n loop bound | killed |
| `count_loop_long` | I_n loop bound | killed |
| `count_shift_state` | I_n state update | killed |
| `count_out_prev` | I_n result | killed |
| `table_t0` | table start | killed |
| `table_t1` | table start | killed |
| `table_k_start` | table loop start | abnormal end: division by zero |
| `table_k_short` | table loop bound | killed |
| `table_factor` | table recurrence factor | killed |
| `table_back` | table recurrence index | killed |
| `table_sub` | table recurrence sign | abnormal end: division by zero |
| `decode_high_n16` | n = 16 (shift by 64) | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `decode_high_shift_up` | mask bit at 4n | killed |
| `decode_high_shift_down` | mask bit at 4n | abnormal end: shift exponent 4294967292 is too large for 64-bit type 'long unsigned  |
| `decode_high_removed` | mask bit test removed | killed |
| `decode_high_n15` | n = 16 guard boundary | killed |
| `decode_value_gt_n` | value boundary | killed |
| `decode_value_removed` | value test removed | killed |
| `decode_invol_removed` | involution test removed | killed |
| `decode_invol_no_i` | involution test weakened | killed |
| `decode_nibble_mask` | nibble width | killed |
| `decode_digit_shift` | digit position | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `decode_p_not_stored` | value store | killed |
| `decode_second_loop_short` | involution loop bound | killed |
| `free_above_start` | free_above range | killed |
| `free_above_start2` | free_above range | killed |
| `free_above_incl` | free_above range | killed |
| `free_above_short` | free_above range | killed |
| `free_above_used` | free_above test | killed |
| `rank_forced_skip_removed` | rank skips forced positions | killed |
| `rank_fixed_test_gt` | rank fixed-point test | survived (equivalent): At a position that no earlier position forces, a valid word has p(i) at least i (a value below i would mean p(p(i)) = i is a forced position), so `p[i] != i` and `p[i] > i` are the same test. |
| `rank_fixed_test_removed` | rank fixed-point test | killed |
| `rank_f_from_i` | rank free count | killed |
| `rank_between_start` | rank between count | killed |
| `rank_between_incl` | rank between count | killed |
| `rank_between_used` | rank between count | killed |
| `rank_term_fixed` | rank fixed-choice term | killed |
| `rank_term_f` | rank fixed-choice term | killed |
| `rank_term_between` | rank between term | killed |
| `rank_term_between_dropped` | rank between term | killed |
| `rank_forced_not_set` | rank bookkeeping | killed |
| `rank_forced_wrong_bit` | rank bookkeeping | killed |
| `rank_assign` | rank sum | killed |
| `unrank_forced_skip_removed` | unrank skips forced positions | killed |
| `unrank_f_from_i` | unrank free count | killed |
| `unrank_lt_le` | unrank fixed choice | killed |
| `unrank_fixed_set_removed` | unrank fixed store | killed |
| `unrank_sub_removed` | unrank subtraction | killed |
| `unrank_idx_mod` | unrank index | killed |
| `unrank_rem_removed` | unrank remainder | killed |
| `unrank_idx_f` | unrank index divisor | killed |
| `unrank_seen_start` | unrank pick start | killed |
| `unrank_pick_forced` | unrank pick skips forced | killed |
| `unrank_seen_gt` | unrank pick compare | survived (equivalent): `seen` starts at 0 and grows by 1, so it first reaches idx when it equals idx; `seen >= idx` and `seen == idx` pick the same value. |
| `unrank_seen_inc_removed` | unrank pick count | killed |
| `unrank_w_default` | unrank pick default | survived (equivalent): `w` is false-initialised only to be overwritten: a candidate is always found because the index idx is below the number of free positions above i (the rank is below I_(f+1) at a free position), so the initial value is never read. |
| `unrank_partner_removed` | unrank partner store | killed |
| `unrank_forced_not_set` | unrank bookkeeping | killed |
| `unrank_pack_shift` | unrank pack | killed |
| `unrank_pack_or` | unrank pack | killed |

### Cost mutants: 5

Same results, a value-equivalent change that only costs time, measured on the whole suite in the same harness against the baseline of 56.2 s. They are their own class: not kills and not survivors of the behavioural class.

| mutant | what it changes | full suite | against 56.2 s |
| --- | --- | --- | --- |
| `cost_rank_twice` | rank_of runs twice in invol_rank | 64.4 s | +15% |
| `cost_unrank_twice` | unrank_of runs twice in invol_unrank | 67.0 s | +19% |
| `cost_next_rank_twice` | next ranks the word twice | 64.2 s | +14% |
| `cost_table_full` | the table is always built to 16 | 55.5 s | -1% |
| `cost_count_twice` | count runs the recurrence twice | 56.6 s | +1% |

`cost_rank_twice`, `cost_unrank_twice` and `cost_next_rank_twice` add one more pass of the rank or unrank loop over the 46206736 words of the n = 16 extent and show a measured slowdown (about 14 to 19 percent of the whole suite). `cost_table_full` (-1%) and `cost_count_twice` (+1%) are within the noise of the harness, which was 56.0 to 56.7 s over three baseline runs; they are not an established regression and are not counted as one: the table build of 16 additions and the count recurrence are tiny next to the 16-position loops. The tests assert no timing, so a cost regression is visible only in the measured suite time, as here; none of these five mutants is a kill or a survivor of the behavioural class.

Totals: 287 mechanical + 116 hand-written = 403 mutants.

## Not run

- MSVC, Clang, Windows, Android and any CI job: no result is claimed here.
- A build without sanitizers was run for the plain timings only (the same assertions, passing).
- The invalid-mask sweep is exhaustive only for n up to 6; for n = 7 to 16 the invalid masks are the constructed classes above (one bad property on a valid low part), not all masks.
- Fuzzing, valgrind, 32-bit and big-endian builds, optimisation levels other than `-O1`.
