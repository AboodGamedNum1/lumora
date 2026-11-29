# mperm: ranking of the distinct permutations of a multiset

Code: `core/mperm/mperm.cpp` (contract in `core/mperm/mperm.h`, untouched). Tests: `tests/mperm/mperm_tests.cpp`. Reference: `tools/mperm_ref.py`. Evidence label: unit tests only (local, gcc 11.4.0 with `-O1` and ASan + UBSan; no CI result is claimed here, and nothing was run with MSVC, Clang, Windows or Android).

## Rule

- The multiset is counts[0..k-1] (k from 1 to 8, a count may be 0), n = the sum is at most 20, and a word is a u64 mask with three bits per letter, the first letter in the most significant used triple (bits 3n - 1 to 3n - 3), the last in bits 2 to 0. Words are ranked in lexicographic order of the letters, which is the numeric order of the masks: ranks 0 to M - 1 with no gaps, M = n! / (counts[0]! ... counts[k-1]!). n = 0 has one word, mask 0.
- Check order for every function: a null counts pointer or null output (NullArgument, even when k is bad); then k = 0 or k above 8 (BadArgument, counts are not read); then any count above 20 or a total above 20 (BadArgument, the total is tested after every addition so it cannot wrap: {4294967295, 1}, {2147483648, 2147483648} and {4294967295, 4294967295} are BadArgument); then an invalid mask (BadMask); then for unrank a rank of M or more (RankTooLarge); then NoNext for the last word. Nothing is written to `*out` on a failure.
- A mask is valid when it has no bit at position 3n or above (this includes bits 60 to 63 for every n up to 20, and every nonzero mask for n = 0), every letter is below k, and letter s occurs exactly counts[s] times. A letter with a zero count keeps its numeric value: for {1, 0, 2} the words use letters 0 and 2 (masks 18, 130, 144). Mask 0 is valid exactly for the vectors {n, 0, ..., 0} (every letter 0) and BadMask for any other vector with a positive total.
- Pure integer. No heap, recursion, mutable statics, static or constexpr tables, 128-bit types, builtins or intrinsics. Per-call local arrays only: at most 20 digits, 8 counts and 8 used-counts. No unsigned difference is compared with zero in the library or in the tests.

## Method

- `mperm_count`: the multinomial is the product of binomials C(left, counts[s]) with left falling from n; each binomial is built by an exact multiply/divide ladder res = res * (r - j + i) / i for i = 1..j.
- `mperm_rank` and `mperm_unrank` walk the n positions with m_rem words left, n_rem letters left and rem[s] copies of letter s. Exactly m_rem * rem[s] / n_rem of the words start with letter s. Rank adds the words that start with a smaller letter, m_rem * smaller / n_rem where smaller is the sum of rem[s] below the letter, then sets m_rem = m_rem * rem[letter] / n_rem. Unrank takes the first letter whose block holds the rank, subtracting the skipped blocks.
- `mperm_next`: no counting. Validate the word, find the rightmost position p with d[p] below d[p + 1], swap d[p] with the rightmost letter above it (the suffix after p is non-increasing, so this is the smallest larger letter) and reverse the suffix. No pivot means NoNext. n = 0 and n = 1 have no pivot.
- Cost: at most about 20 binomial steps, then 20 positions times 8 letters per call; no loop over words or ranks.

## Proofs of the bounds

- **Largest multinomial.** For n at most 20 and k at most 8, M is at most 117327450240000 = 20! / (3!^4 2!^4), reached at the counts 2, 2, 2, 2, 3, 3, 3, 3 (n = 20). Proof: adding one letter to any count c multiplies M by (n + 1) / (c + 1), which is at least 1, so n = 20 is best; moving one letter from a count a to a count b with a at least b + 2 multiplies M by a / (b + 1), which is above 1, so the best vector is the most balanced one, 20 = 4 x 3 + 4 x 2 over 8 letters (more letters only help for the same reason). The reference also computed the maximum over all 4292144 vectors, and the E1 test asserts it, so the proof is checked by exhaustion as well. 117327450240000 is below 2^47, far below 2^64 = 18446744073709551616, so the header's looser bound 8^20 (2^60) is never approached.
- **M times 20 fits a u64.** 20 * 117327450240000 = 2346549004800000, below 2^51. Every product in the library is at most M * 20: `m_rem * smaller` and `m_rem * c` have m_rem at most M and a factor of at most n_rem at most 20; binomial steps are at most C(20, 10) * 20 = 3695120; the running product in `multinomial` never exceeds its final value M because every factor is at least 1.
- **Every division is exact.** C(m + i, i) = C(m + i - 1, i - 1) * (m + i) / i is an integer (r - j = m), so each step of the binomial ladder divides exactly. The words that start with letter s are the arrangements of the multiset with one s removed: (n_rem - 1)! / (prod over letters of rem!) * rem[s] = m_rem * rem[s] / n_rem, an integer, so `m_rem * c / n_rem` is exact at every step of rank, unrank and the m_rem update. The sum over the letters below the current one is the sum of these integers, so `m_rem * smaller / n_rem` is exact too. The tests include mutants that divide first (`m_rem / n_rem * c`); they are killed.
- **Shifts.** The only mask shifts are by 3n (n at most 20, so at most 60) in the validity test, by 3(n - 1 - i) (at most 57) when reading a digit, and by 3 when building a word. No shift is by 64 or 60 or more, and the test for n = 20 puts the first letter in bits 59 to 57.
- **No unsigned difference compared with zero.** The pivot scan uses `p >= 2`, the successor scan and the reverse use `<` and `<=` on indices, and the tests use equality of values only.

## Tests

Expected values come from `tools/mperm_ref.py` (stdlib only, golden FNV-1a 64 digests over little-endian u64 values) and from in-test oracles of a different method: a Pascal triangle (21 x 21, local) for the multinomial, a swap-and-reverse next-permutation on a digit array for successors, and a direct multiplicity count for validity. The vectors are all (k, counts) with k 1 to 8, counts 0 to 20 and a total of at most 20, in the order: k ascending, counts lexicographic; {2, 1} and {2, 1, 0} are different inputs.

- **Header examples and argument checks.** Every example of the header, BadMask, RankTooLarge and BadArgument cases, null pointers with every k, k = 9 with nine valid-looking counts, a non-null unreadable pointer with k = 0, 9, 10 and 4294967295 (counts must not be read), a count of 21 at each of 8 indices, every split a + b = 21, the order null, k, counts, mask, rank, NoNext, and the output untouched after every failure.
- **E1.** The count of all 4292144 vectors (= 21 + 231 + 1771 + 10626 + 53130 + 230230 + 888030 + 3108105) against the oracle: digest `0x415ECBA1A94FC94E`, maximum 117327450240000 asserted.
- **E2 exhaustive (M at most 500).** 27608 vectors, 4777808 words: for every word rank, unrank and next (the oracle successor, then NoNext at the last word with the output untouched), the word at position r in the successor order has rank r. Digest `0x0601D81EF3540155`. The words of this extent come only from the successor routine, so it does not rest on the counting identity.
- **E2 light (M from 501 to 3000).** 32466 vectors; 8 ranks each (0, 1, M - 2, M - 1 and four seeded), each with the unrank, rank round trip and 20 swap-and-reverse successors checked against production next, rank and unrank (then NoNext at the last word). Digest `0x163B08A67BE366C1`. E2 is exhaustive only up to M = 500; above that it is this light check (and E3 above M = 3000).
- **E3 (M above 3000).** 4232070 vectors have M above 3000. They are grouped by (k, n); a group with g vectors takes every max(1, g / 4000)-th vector in canonical order, plus the six vectors of E4 if they were not picked (4 extras were needed). Result: 204177 distinct vectors, 84 (k, n) pairs exist above 3000 and each is covered (the smallest group has 1 vector, so "at least 100 per pair" holds wherever 100 exist: every pair with at least 100 vectors has at least 100 here). 60 of the 144 pairs (k 1 to 8, n 3 to 20) have no vector above 3000; all their vectors have M at most 3000 and are in E2 or E2 light. Each vector gets 16 ranks (0, 1, 2, M - 3, M - 2, M - 1 and 10 draws of a fixed LCG seeded from the vector index; the draws may repeat, they are not deduplicated), and every rank is checked for unrank, the rank round trip, and min(50, M - 1 - r) swap-and-reverse successors against production next, rank (r + i) and unrank (r + i), then NoNext untouched at the last word. The selected vectors are dealt to three test cases in turn (68059 each) so that each case stays under 30 seconds. Digests `0x71A7B9DDBC16AAB1`, `0x5BD32A250E24AC8B`, `0x1D9FAF1ADA554B08`.
- **E4 chains.** The vectors {10, 10}, {3, 3, 3, 3, 3, 3, 2}, {4, 4, 4, 4, 4}, {2 x 8}, {5, 5, 5, 5} and the maximum vector {2, 2, 2, 2, 3, 3, 3, 3}: 3 chains each (start rank 0, a seeded middle rank, and the start that ends at M - 1), 100000 next steps per chain, 18 chains, every step checked against the successor oracle, rank and unrank; the chain that ends at M - 1 then gets NoNext. All six vectors have M above 100000, so no chain is shorter. Digest `0x2E872661D7A83EC1`.
- **Exhaustive masks for every vector with a total of at most 4.** 1286 vectors, every one of the 8^n masks: 10316 valid masks (the sum of the M values) and 3410652 invalid ones, each asserted per vector; valid masks have ranks 0, 1, 2, ... in numeric order and the next of each is the next valid mask. Digest `0x9B910D167CDB3775`.
- **Invalid mask classes for n 5 to 20.** Each mask is classified by the first failing property: class A (a bit at 3n or above, including bits 60 to 63), class B (a letter at or above k), class C0 (mask 0 for a vector that is not {n, 0, ..., 0}), class C (every other wrong multiplicity: one letter replaced by another, or a valid word of another multiset with the same n). 240 seeded cases per n, with k = 1 + (case mod 8). Attempts and distinct masks per n (distinct counted per n after sorting):

```
INV (attempts/distinct per class and n) digest 0x3B4B719EB875C7A0; valid masks skipped 1080
  n=5 A 480/436  B 210/195  C0 211/1  C 408/363
  n=6 A 480/441  B 210/202  C0 210/1  C 403/381
  n=7 A 480/433  B 210/202  C0 209/1  C 410/394
  n=8 A 480/437  B 210/208  C0 210/1  C 413/405
  n=9 A 480/436  B 210/206  C0 210/1  C 414/411
  n=10 A 480/439  B 210/206  C0 210/1  C 406/405
  n=11 A 480/430  B 210/208  C0 210/1  C 411/410
  n=12 A 480/441  B 210/206  C0 210/1  C 417/417
  n=13 A 480/437  B 210/206  C0 210/1  C 412/412
  n=14 A 480/432  B 210/210  C0 210/1  C 413/412
  n=15 A 480/424  B 210/202  C0 210/1  C 416/416
  n=16 A 480/421  B 210/209  C0 210/1  C 416/416
  n=17 A 480/413  B 210/208  C0 210/1  C 413/413
  n=18 A 480/407  B 210/209  C0 210/1  C 416/416
  n=19 A 480/395  B 210/205  C0 210/1  C 415/415
  n=20 A 480/381  B 210/209  C0 210/1  C 417/417
  totals {'A': (7680, 6803), 'B': (3360, 3291), 'C0': (3360, 16), 'C': (6600, 6503)}

```

  The attempt counts are masks that were invalid for their vector; 1080 generated masks happened to be valid for their vector (all-letter-0 vectors for mask 0, or the same multiset twice) and are checked to rank correctly instead. Class B is empty when k = 8, which is why it has 210 attempts per n instead of 240. Class C0 can only have one distinct mask (0): the exact count is 1 per n (16 over n 5 to 20), with no padding. The other classes have at least 100 distinct masks for every n. For every invalid mask rank and next return BadMask and leave the output untouched. Digest `0x3B4B719EB875C7A0`.
- **Top-letter boundaries.** For each n from 2 to 20 the vectors with that total (120, 330, 792, 1716, 3432, 6435, 11440, 19448, 31824, 50388, 77520, 116280, 170544, 245157, 346104, 480700, 657800, 888030, 1184040 vectors for n = 2 to 20) take every max(1, g / 1000)-th vector in canonical order, where g is the number of vectors with that total (so all of them when g is below 2000, otherwise between 1000 and 2000): 18296 vectors. Each gets a seeded valid word and the prefixes of length 1 to 3 (1 to n when n is smaller); for each prefix the word is the prefix followed by the rest in descending order, which is the last word with that prefix. Attempts: 54768; distinct (vector, word) pairs: 44154 (a shorter prefix can give the same word); 7274 of them are the last word of the whole vector (NoNext, output untouched). For the others next equals the oracle successor and unrank(rank + 1), rank gives rank + 1, and the part of the successor after the changed position is ascending (the first word of its prefix). n = 20 is included (first letter in bits 59 to 57). Digest `0xBCE482ABE4EBDA02`.

### Independence of the reference

- Independent of the library: the enumeration of E2 (successor routine on a list: no counting), the successor chains of E4 and the 20 and 50 successor checks of E2 light and E3 (swap and reverse, no counting), the exhaustive validity sweep, the class definitions, and the multinomial values for the small cases of the header.
- Shares the counting idea with the library: `unrank_digits` and `rank_digits` in the reference use the same identity (words starting with a letter = M_rem * rem / n_rem); the E2 light and E3 digests of unranked words, the E4 chain start words, and the rank of the top-letter successor in the reference rest on it. The reference multinomial uses factorials (a different formula from the binomial ladder), but both are the same quantity. The large-rank checks of E2 light and E3 do not rest only on the identity: every sampled rank is also walked through the swap-and-reverse successor routine, which must agree with production rank and unrank for 20 or 50 consecutive words.

### Runtimes (local, one run, serial, 1 CPU)

Fully sanitized (ASan and UBSan on the library and the tests) and plain `-O1` objects of the library and the tests linked with the sanitizer-built Catch2:

| case | sanitized | plain |
| --- | --- | --- |
| header examples and argument checks | 0.000 s | 0.000 s |
| E1 count over every vector | 0.355 s | 0.203 s |
| E2 exhaustive: every vector with M at most 500 | 2.161 s | 1.241 s |
| E2 light: vectors with M from 501 to 3000 | 1.977 s | 1.145 s |
| E3 large M, part 1 of 3: 16 ranks and 50 successors per vector | 23.857 s | 14.268 s |
| E3 large M, part 2 of 3: 16 ranks and 50 successors per vector | 24.042 s | 14.198 s |
| E3 large M, part 3 of 3: 16 ranks and 50 successors per vector | 25.054 s | 14.184 s |
| E4 chains of 100000 next steps | 1.132 s | 0.661 s |
| exhaustive masks for every vector with total at most 4 | 0.431 s | 0.149 s |
| invalid mask classes for n 5 to 20 | 0.005 s | 0.003 s |
| top-letter boundaries: last word with a 1 to 3 letter prefix | 0.216 s | 0.090 s |

Whole suite: 1m19.250s sanitized, 0m46.158s plain. Every case is under 30 seconds. E3 as one case took 69.8 seconds sanitized (42 s plain), so it is split in three cases; the extent was not reduced. The reference runs (python 3, one CPU): e1 5 s, e2 9 s, e2l 5 s, e3 37 s, e4 3 s, small 8 s, inv 0.1 s, top 4 s.

Reproduce a digest: `python3 tools/mperm_ref.py e1` (also `e2`, `e2l`, `e3`, `e4`, `small`, `inv`, `top`, or `all`).

Files (md5): `core/mperm/mperm.cpp` 02a818403c206aa5b7a9b5a7ea66688d, `tests/mperm/mperm_tests.cpp` 011a65da3f23668ee65ecf8adffef308, `tools/mperm_ref.py` 8501c5d62779d707e737ddd685642048.

## Mutation

All runs were serial, one mutant at a time, on one CPU (nothing ran concurrently). Each mutant replaces one piece of `mperm.cpp` at the md5 above, is compiled with ASan and UBSan with recovery off, linked with the unmutated test objects, and run with abort after the first failing assertion. Mutants were first run against every test case except the three E3 parts (a screen, 30 second limit), and every mutant that passed the screen was then run alone against the E3 cases (100 second limit); a mutant counts as killed when either run fails. The test file was edited once after the first screen (extra argument guards), and the whole mutant set was rerun after that edit; the results below are from the rerun. Loops carry a trip counter, so a mutant that cannot stop ends after 3000000 iterations of one loop.

### Mechanical mutants (312)

One mutation each from a fixed list: relational and logical operators, arithmetic operators, shifts, integer constants plus or minus one, result codes, and statement deletion. Every mutant is in exactly one class:

- 71 do not compile.
- 22 abnormal ends (sanitizer abort), each diagnosed by name (the name `L<line>_<column>` is the line and column in `core/mperm/mperm.cpp`):
  - `L32_39_x`: division by zero
  - `L32_27_0u`: division by zero
  - `L48_18_4u`: shift exponent too large for a 64-bit value
  - `L52_33_x`: shift exponent too large for a 64-bit value
  - `L53_84_2u`: shift exponent too large for a 64-bit value
  - `L57_12_x`: array index out of bounds (u32[8])
  - `L100_33_x`: array index out of bounds (u32[8])
  - `L130_33_x`: division by zero
  - `L133_22_x`: array index out of bounds (u32[8])
  - `L165_13_x`: array index out of bounds (u32[20])
  - `L165_13_x_2`: array index out of bounds (u32[20])
  - `L165_16_1u`: array index out of bounds (u32[20])
  - `L165_16_3u`: array index out of bounds (u32[20])
  - `L166_22_x`: array index out of bounds (u32[20])
  - `L166_27_x`: array index out of bounds (u32[20])
  - `L166_18_3u`: array index out of bounds (u32[20])
  - `L166_30_0u`: array index out of bounds (u32[20])
  - `L169_8_x`: array index out of bounds (u32[20])
  - `L171_12_1u`: array index out of bounds (u32[20])
  - `L174_31_x`: array index out of bounds (u32[20])
  - `L174_34_1u`: array index out of bounds (u32[20])
  - `L189_8_x`: array index out of bounds (u32[20])
- 196 killed by an assertion.
- 5 step-limited, non-termination not proven (the trip counter ended the run): `L18_29_Ok`, `L24_12_x`, `L40_33_x`, `L169_8_x_2`, `L177_8_x_2`.
- 18 survived, each alone against the E3 cases as well: `L11_9_x`, `L26_6_x`, `L40_27_1u`, `L48_26_x`, `L54_19_x`, `L60_27_1u`, `L61_19_x`, `L74_22_1u`, `L76_9_x`, `L88_22_1u`, `L90_9_x`, `L119_22_1u`, `L121_9_x`, `L132_26_1u`, `L133_17_x`, `L154_22_1u`, `L156_9_x`, `L184_14_x`.
- Total: 71 + 22 + 196 + 5 + 18 = 312.

Survivors, each with its mutation and the argument that it does not change any result:

| mutant | mutation | argument |
| --- | --- | --- |
| `L11_9_x` | `k == 0u` to `k <= 0u` | unsigned: equal |
| `L26_6_x` | `*n = total` to `*n += total` | callers initialise n to 0 and assign once |
| `L40_27_1u` | multinomial loop starts at letter 1 | letter 0 is the remainder; the multinomial is symmetric in the letters, so leaving out the first binomial leaves the same product (the factor C(left, c[last]) is 1) |
| `L48_26_x` | `!= 0u` to `> 0u` on a u64 | unsigned: equal |
| `L54_19_x` | `letter >= k` to `letter > k` | a letter equal to k is counted in `used[k]`, which is never compared, so the multiplicity test rejects the mask |
| `L60_27_1u` | multiplicity loop starts at letter 1 | with letters at or above k rejected, the used counts total n, so letters 1.. matching forces letter 0 to match |
| `L61_19_x` | `used[s] != c[s]` to `used[s] > c[s]` | equal totals, so one letter above forces another below |
| `L74_22_1u`, `L88_22_1u`, `L119_22_1u`, `L154_22_1u` | `n = 0u` to `n = 1u` | n is assigned by `read_counts` on success and unused on failure |
| `L76_9_x`, `L90_9_x`, `L121_9_x`, `L156_9_x` | `r != Ok` to `r > Ok` | Ok is 0 in an unsigned enum: equal |
| `L132_26_1u` | `w = 0u` to `w = 1u` | w is assigned in the first iteration of the letter loop (k is at least 1) before it is read |
| `L133_17_x` | `s < k` to `s <= k` | the loop always stops by `break` before s reaches k, because the rank was checked against M |
| `L184_14_x` | `lo < hi` to `lo <= hi` | one extra swap of an element with itself |

### Hand mutants (81)

77 behavioural mutants for the check order (null after the k test, mask before counts, k boundary, count boundary, total boundary and wrap), the zero-count labels, the exactness of the division steps, the top-letter edge and the mask bits, plus 4 cost mutants (own class below). Behavioural: 62 killed by an assertion, 5 abnormal ends (diagnosed in the table), 10 survived (each alone against the E3 cases too, with an equivalence argument). 62 + 5 + 10 = 77.

| mutant | what it changes | result |
| --- | --- | --- |
| `null_after_k_count` | check order (null after the k test) | killed by an assertion |
| `null_counts_only_count` | null checks (out not tested) | killed by an assertion |
| `null_out_only_count` | null checks (counts not tested) | abnormal end: load of null pointer of type 'const uint32_t' |
| `null_after_k_rank` | check order (null after the k test) | killed by an assertion |
| `null_counts_only_rank` | null checks (out not tested) | killed by an assertion |
| `null_out_only_rank` | null checks (counts not tested) | killed by an assertion |
| `null_after_k_unrank` | check order (null after the k test) | killed by an assertion |
| `null_counts_only_unrank` | null checks (out not tested) | killed by an assertion |
| `null_out_only_unrank` | null checks (counts not tested) | killed by an assertion |
| `null_after_k_next` | check order (null after the k test) | killed by an assertion |
| `null_counts_only_next` | null checks (out not tested) | killed by an assertion |
| `null_out_only_next` | null checks (counts not tested) | killed by an assertion |
| `mask_before_counts_rank` | check order (mask before counts) | killed by an assertion |
| `wfail_mask_rank` | writes on failure | killed by an assertion |
| `mask_before_counts_next` | check order (mask before counts) | killed by an assertion |
| `wfail_mask_next` | writes on failure | killed by an assertion |
| `wfail_nonext` | writes on failure | killed by an assertion |
| `wfail_ranktoolarge` | writes on failure | killed by an assertion |
| `wfail_badarg_count` | writes on failure | killed by an assertion |
| `code_toolarge_badmask` | result codes | killed by an assertion |
| `code_nonext_ok` | result codes | killed by an assertion |
| `code_badmask_badarg` | result codes | killed by an assertion |
| `rank_too_large_gt` | RankTooLarge boundary | killed by an assertion |
| `k_ge_8` | k boundary | killed by an assertion |
| `k_gt_9` | k boundary | abnormal end: sanitizer stack-buffer-overflow |
| `k0_allowed` | k boundary | killed by an assertion |
| `count_ge_20` | count boundary | killed by an assertion |
| `count_gt_21` | count boundary | survived (equivalent): A count of 21 or more also makes the running total exceed 20, which is rejected: value-equivalent. |
| `count_check_removed` | count check removed (the running total check still rejects every count above 20) | survived (equivalent): Same reason: every count above 20 makes the running total above 20 at that very step (each earlier total is nonnegative), so the total test alone returns BadArgument. The wrap cases are caught because the total is tested after every addition, before it can wrap. |
| `total_ge_20` | total boundary | killed by an assertion |
| `total_gt_21` | total boundary | killed by an assertion |
| `total_check_removed` | total check removed | killed by an assertion |
| `total_after_loop` | total checked after the loop only (each count is at most 20, so the sum is at most 160: no wrap) | survived (equivalent): Each count is at most 20 (tested first) and there are at most 8 counts: the sum is at most 160 and cannot wrap, so one test after the loop gives the same result. Value-equivalent. |
| `counts_read_k_plus1` | reads counts[k] | killed by an assertion |
| `counts_read_before_k_check` | reads counts before the k test | killed by an assertion |
| `count_stored_plus1` | stored count | killed by an assertion |
| `wrap_total_u8` | total narrowed to 8 bits | survived (equivalent): The total is tested after every addition, so it is at most 20 + 20 = 40 before the test stops the loop: an 8-bit total never wraps. Value-equivalent. |
| `binom_div_first` | exactness of the multiply/divide ladder (divide before multiply) | killed by an assertion |
| `binom_loop_short` | binom loop bound | killed by an assertion |
| `binom_factor_off` | binom factor | killed by an assertion |
| `multi_left_not_reduced` | multinomial left not reduced | killed by an assertion |
| `multi_n0` | n = 0 | killed by an assertion |
| `multi_assign` | multinomial product | killed by an assertion |
| `high_bit_at_3n_allowed` | mask bit at 3n | killed by an assertion |
| `high_removed` | high-bit test removed | killed by an assertion |
| `high_bits_60_63_ignored` | bits 60..63 not tested | killed by an assertion |
| `high_shift_n_minus_1` | high shift by 3(n-1) for n > 0 | killed by an assertion |
| `letter_ge_k_removed` | letter >= k test removed (the multiplicity test already rejects such masks: the letters below k can then total fewer than n) | survived (equivalent): A letter at or above k leaves fewer than n letters below k, so some letter s below k has used[s] below c[s] (the totals are equal), and the multiplicity test rejects the mask. The result is the same. |
| `letter_gt_k` | letter boundary | survived (equivalent): Same: a letter equal to k is counted in used[k] (index at most 7), which no count is compared with, so the multiplicity test rejects it. |
| `letter_ge_8` | letter test never fires | survived (equivalent): Same: a letter at or above k is still rejected by the multiplicity test. |
| `mult_test_removed` | multiplicity test removed | killed by an assertion |
| `mult_test_lt` | multiplicity test one-sided | survived (equivalent): With no letter at or above k (the letter test is intact), the used counts and the counts have equal totals, so used[s] above c[s] for some s forces used[s] below c[s] for another: the one-sided test rejects exactly the same masks. |
| `digit_shift_off` | digit position | killed by an assertion |
| `digit_mask_3` | digit mask | killed by an assertion |
| `rank_div_first` | exactness of M_rem * smaller / n_rem (divide first) | killed by an assertion |
| `rank_update_div_first` | exactness of the M_rem update (divide first) | killed by an assertion |
| `rank_smaller_le` | rank smaller letters | killed by an assertion |
| `rank_no_decrement_count` | rank count update | killed by an assertion |
| `rank_no_decrement_n` | rank n_rem update | killed by an assertion |
| `unrank_div_first` | exactness of the unrank step (divide first) | killed by an assertion |
| `unrank_le` | unrank comparison | killed by an assertion |
| `unrank_no_subtract` | unrank subtract removed | killed by an assertion |
| `unrank_mrem_not_updated` | unrank M_rem update | killed by an assertion |
| `unrank_zero_count_skip` | unrank skips zero counts (w = 0 and rank < 0 is false: no change) | survived (equivalent): A zero count gives w = 0; rank < 0 is false and rank - 0 changes nothing, so skipping the step is value-equivalent (it only saves a division). |
| `unrank_shift4` | unrank word assembly | killed by an assertion |
| `unrank_label_compact` | zero-count labels compacted in unrank | killed by an assertion |
| `next_pivot_le` | pivot test | abnormal end: array index out of bounds (u32[20]) |
| `next_pivot_stop_early` | pivot scan stops one short (top-letter run edge) | abnormal end: array index out of bounds (u32[20]) |
| `next_succ_lt` | smallest larger letter test | killed by an assertion |
| `next_j_start` | successor scan start | killed by an assertion |
| `next_no_reverse` | suffix not reversed | killed by an assertion |
| `next_reverse_lo_piv` | reverse from the pivot | killed by an assertion |
| `next_reverse_hi_n` | reverse to n | killed by an assertion |
| `next_reverse_le` | reverse test (swap with itself) | survived (equivalent): The extra iteration with lo = hi swaps an element with itself: value-equivalent. |
| `next_no_swap` | swap removed | killed by an assertion |
| `next_shift4` | next word assembly | killed by an assertion |
| `next_nonext_lt1` | NoNext boundary | abnormal end: array index out of bounds (u32[20]) |

### Cost mutants (4, own class)

Same results, more work. Measured on the full suite (all cases, sanitized library and plain tests, serial) against 67.8 s for the unmutated library in the same harness. They pass every assertion by design; the suite has no timing assertion. A regression is visible in the measured time only:

| mutant | what it changes | full suite | against 67.8 s |
| --- | --- | --- | --- |
| `cost_rank_multinomial_each_step` | rank recomputes the multinomial at every position | 101.8 s | +50% |
| `cost_unrank_full_scan` | unrank evaluates every letter for every position | 86.8 s | +28% |
| `cost_count_twice` | count forms the multinomial twice | 66.5 s | -2% |
| `cost_next_validate_twice` | next validates the word twice | 71.8 s | +6% |

`cost_rank_multinomial_each_step` and `cost_unrank_full_scan` are measurable regressions; the other two show no effect above the noise of the harness.

## Not run

- MSVC, Clang, Windows, Android and any CI job: no result is claimed here.
- A build without sanitizers was run for the plain timings only (the same assertions, passing).
- E2 is exhaustive only for M up to 500; above that only the light check (M up to 3000) and the E3 sample (M above 3000) were run, so most words of the large multisets were never enumerated. The exhaustive 8^n mask sweep covers totals up to 4 only; for n 5 to 20 the invalid masks are the seeded classes above.
- Fuzzing, valgrind, 32-bit and big-endian builds, optimisation levels other than `-O1`.
