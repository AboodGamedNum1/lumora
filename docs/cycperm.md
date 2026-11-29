# cycperm: ranking of cyclic permutations (one cycle of length n)

Code: `core/cycperm/cycperm.cpp` (contract in `core/cycperm/cycperm.h`, untouched). Tests: `tests/cycperm/cycperm_tests.cpp`. Reference: `tools/cycperm_ref.py`. Evidence label: unit tests only (local, gcc 11.4.0 with `-O1` and ASan + UBSan, one CPU, serial). Nothing in this file is a CI, MSVC, Clang, Windows or Android result.

## Rule

- A cyclic permutation of n elements (n at most 16) is a permutation p of 0 to n - 1 that is one single cycle of length n: starting at 0 and following p visits every element before returning to 0. It is stored as a u64 mask with four bits per value, p(0) in the most significant used nibble and p(n - 1) in bits 3 to 0. The ranks are the lexicographic order of p(0), p(1), ..., which is the numeric order of the masks, from 0 to C_n - 1 with no gaps. C_0 = C_1 = 1 (mask 0 both times) and C_n = (n - 1)! for n at least 2.
- `cycperm_count` also works for n up to 21 (C_21 = 20! = 2432902008176640000 is the largest value below 2^64; C_22 = 21! = 51090942171709440000 does not fit). n above 21 gives TooLarge.
- Check order for every function: a null output pointer (NullArgument, even when n is bad); then the size limit (count: n above 21 is TooLarge; the others: n above 16 is BadArgument); then, for a mask, an invalid mask (BadMask); then, for unrank, a rank of C_n or more (RankTooLarge); next gives NoNext at the last cyclic permutation. Nothing is written to `*out` on a failure.
- A mask is valid when it has no bit at position 4n or above (nothing is tested or shifted for n = 16), every value is below n, the values are all different, and p is one cycle of length n. n = 0 and n = 1 each have exactly one cyclic permutation, mask 0 (so at n = 1 the fixed point p(0) = 0 is the one cycle).
- Pure integer. No heap, recursion, mutable statics, static or constexpr tables, 128-bit types, builtins or intrinsics. Per-call local arrays only (17 u64 for the factorials, 16 u32 for the values, two 16 u32 arrays for the chains). No unsigned difference is compared with zero: the differences in the code (`n - 1u - i`, `n - i - 2u`, `c - 2u`, `n - 1u`) are shift amounts and array indexes only, and the tests compare values with equality and ordering.

## Method

- The factorials f[k] = k! for k up to n are built per call (17 entries). C_n is f[n - 1] for n at least 2 and 1 otherwise. `cycperm_count` multiplies 2, 3, ..., n - 1 in a loop (no table).
- Validity (`decode`) is a separate walk: read the n values (each below n), then follow x = p(x) from 0; the walk must return to 0 for the first time after exactly n steps. Such a walk visits n different elements, so the values are all different and p is one cycle. A walk that comes back to 0 earlier, or never returns within n steps, is rejected.
- Ranking walks the positions i = 0 to n - 2 and keeps the chains of the assigned positions. A chain is a path of assigned edges i to p(i); an unassigned element is a chain of its own. For each chain end t the array `head[t]` holds the first element of the chain that ends in t, and `tail[h]` the last element of the chain that starts in h. `used` has bit v set when some earlier position has the value v, so the chain heads are exactly the elements outside `used`.
- Completion count (the factorial-completion idea, which the in-test oracles and the reference's word-at-rank descent also use, each with different code): with c chains before position i (c = n - i), the cyclic permutations that extend the prefix number (c - 1)!, because a single cycle is a cyclic arrangement of the c chains. The value p(i) = v is allowed when v is a chain head (not used) and v is not the head of the chain that ends in i (that value would close a cycle shorter than n, except at the last position). That leaves c - 1 allowed values, each followed by c - 1 chains and (c - 2)! completions, (c - 1) (c - 2)! = (c - 1)! in all. In rank order the allowed values go in increasing order, so the rank adds, for each position i before the last, (the number of allowed values below p(i)) times (n - i - 2)!. The last position has one allowed value and adds nothing.
- Assigning p(i) = v joins the chain that ends in i (head h = head[i]) to the chain that starts in v (tail t = tail[v]): head[t] = h, tail[h] = t, used gets bit v.
- Unrank is the inverse: at position i with c chains, the index is the rank divided by (c - 2)!, the remainder is kept, the index-th allowed value is taken; the last position takes the only unused value.
- `cycperm_next`: validate the mask, rank it, return NoNext if the rank plus one is C_n, otherwise unrank the rank plus one. The header leaves the method free; the peer accepted this method at the gate. There is no loop over ranks.
- Cost: at most 16 positions, each with at most 16 candidate values: a few hundred elementary steps per call after a factorial table of at most 16 multiplications.

## Proofs of the bounds

- **Count.** The product 2 * 3 * ... * (n - 1) is (n - 1)!, at most 20! = 2432902008176640000 for n up to 21, below 2^64 = 18446744073709551616. n = 22 and above is rejected by the size check before any arithmetic, so 21! is never formed. The reference checks 20! below and 21! above 2^64 - 1 with exact integers, and the test checks 21 * C_21 does not fit with an integer comparison.
- **Factorials and ranks.** The table has k! for k up to 16, at most 16! = 20922789888000. C_16 = 15! = 1307674368000. A rank is a sum of counts of disjoint sets of cyclic permutations, at most C_n - 1. The term (number of allowed values below p(i)) times (n - i - 2)! is at most (c - 1) (c - 2)! = (c - 1)!, at most C_n.
- **Invariant.** Before position i the assigned edges contain no cycle and there are c = n - i chains. A value v that is not a chain head is already the image of an earlier position, so it is not allowed. The head of i's own chain is the only chain head that closes a cycle, because following the chain from that head reaches i. After an allowed assignment there are c - 1 chains and still no cycle. At the last position (c = 1) the only unused value is the head of the single chain, and assigning it closes the one cycle of length n.
- **Unsigned differences.** `n - 1u - i` has i below n. `n - i - 2u` is evaluated in rank only for i + 1 below n, so n - i is at least 2. `c - 2u` is evaluated in unrank only when c is at least 2 (the c = 1 case takes the first branch). `f[n - 1u]` is evaluated only for n at least 2. `k - 1u` in the factorial table has k at least 1.
- **Shifts.** The mask shifts are by 4n (only for n at most 15), by 4(n - 1 - i) (at most 60) when reading a value, and by 4 when packing. No shift is by 64 or more. The set shifts `1u << v` have v at most 15.
- **Termination.** Every loop has a fixed bound (n, 16 or 17).

## Tests

Expected values come from `tools/cycperm_ref.py` (stdlib only; word-wise FNV-1a 64 digests, h = (h xor x) * 0x100000001B3 mod 2^64, offset 0xCBF29CE484222325; the NoNext word 2^64 - 1 is folded after the last word) and from in-test oracles that use other methods: a table-free direct successor rule on the value list (the rightmost position that can take a larger value that closes no short cycle, found by walking the assigned edges, then every later position the smallest such value), the product (n - 1)! for the count, a cycle decomposition for the invalid-mask classes, Sattolo's algorithm for random cyclic permutations, and round trips (rank of unrank, next against the successor rule and against rank plus one).

The reference has three independent parts. (a) The enumeration of all cyclic permutations in lexicographic order is a direct successor rule on the value list that uses no counting, no rank and no unrank; it is cross-checked against a brute-force sorted list of the permutations for n up to 9 (`selfcheck`). The streams for n up to 12 use a depth-first version of the same order with chain arrays, cross-checked against the successor rule for n = 10 and 11 at every word. (b) The count is math.factorial(n - 1), and the brute-force enumeration counts the cyclic permutations for n up to 9. (c) For the sampled ranks (n up to 16, where nothing can be streamed) the word at a rank r is a counting descent with walks instead of chain arrays; it shares the completion-count idea with the library, so it is validated three ways: against the brute-force list (n up to 9, every rank), against the streams (n = 10 and 11 at every 997th rank, n = 12 at the sampled ranks inside `scan`), and against counting-free anchors (the group boundaries, built by the greedy rule). The successor of a sampled word is the successor rule, never the descent.

- **Header examples and arguments.** Every example of the header (count, rank, unrank, next, invalid masks), the count examples for n = 0 to 12, 16, 20 and 21, n = 22 and 4294967295 TooLarge, and that `*out` is untouched on every failure.
- **Count.** n = 0 to 21 against the product (n - 1)! and against C_n = (n - 1) C_(n-1), the digest of the 22 values `0x5223FA3C8F967FA6`, 21 * C_21 not fitting a u64, and n = 22, 23, 32, 33, 40, 64, 100, 65536, 4294967294 and 4294967295 give TooLarge with the output untouched.
- **Exhaustive n = 0 to 10** (409114 words together) and **n = 11** (3628800 words): every word in the order of the successor rule: unrank at its rank equals the word, rank equals the rank, next equals the successor rule (NoNext at the last word), one digest per n against the reference.
- **Exhaustive n = 12 (39916800 words) in four cases**, split by the first value k of the word (each group k = 1 to 11 has (n - 2)! = 3628800 words; k = 0 gives no word): groups 1 to 3, 4 to 6, 7 to 9 and 10 to 11 (the last group includes the NoNext word). The same three checks per word, one digest per group against the reference. The cases were first measured as three cases (groups 1 to 4, 5 to 8, 9 to 11: 29.4 s, 30.0 s, 22.5 s sanitized) and split further so that every case is well under 30 s.
- **Invalid masks, exhaustive n = 0 to 6**: every mask below 16^n; the valid ones in numeric order have the ranks 0, 1, 2, ..., every other mask is BadMask from rank and next with the output untouched, and the class counts equal the reference.
- **Class A (a bit at 4n or above), n = 0 to 15.** A valid low part plus bits at 4n or above: the first, second, middle, second last and last cyclic permutation of n, each with every single bit from 4n to 63 set and with all of them set. All must be BadMask for rank and next. n = 16 has no such bit, so class A is empty there.
- **Classes B, C, D1 and D2 by construction, n = 3 to 16**, 60 random cyclic permutations per n (Sattolo, fixed xorshift64 seed 0x2545F4914F6CDD1D): B sets one nibble to every value from n to 15; C overwrites one nibble with the value of another position (4 per word); D1 is a random permutation with a fixed point (60 per n); D2 is a random permutation with no fixed point and at least two cycles (60 per n, n at least 4). The test classifies each mask itself and rejects any that is not of the intended class. In the test source these are the classes B, C, D and E (D is D1 and E is D2). The reference replays the same generator (`constructed`) and prints the same attempt and distinct counts, which the test pins.
- **Boundary words for next, every n = 0 to 16.** The first, second, middle, second last and last cyclic permutation, and for every q below n - 1 the last word that shares its first q values with the first word (its successor changes position q - 1 or an earlier one, so every pivot position is covered). Each is checked against the successor rule, the rank of the result equal to the rank plus one, and NoNext at the last word; a digest per n against the reference.
- **Check order, writes on failure, RankTooLarge.** A null pointer is checked first with a bad size, a bad mask or a bad rank; the size before the mask; the mask before the NoNext test; RankTooLarge at C_n, C_n + 1 and 2^64 - 1 for every n from 0 to 16; no write on any failure.
- **Sampled ranks, n = 5 to 16.** 2000 ranks per n, r_k = ((k * 0x9E3779B97F4A7C15) mod 2^64) mod C_n for k = 0 to 1999; the digest of (r, unrank(r), next of that word or the NoNext word) equals the digest the reference gets from its descent and successor rule, rank inverts unrank, and next equals the successor rule.
- **Windows, n = 13 to 16.** From each of the first 32 sampled ranks, the word at the rank and its 63 successors (the successor rule), with rank and next checked at every step; one digest per n against the reference.
- **Group anchors, n = 2 to 16.** The first and the last word of every p(0) group (rank (k - 1) (n - 2)! and k (n - 2)! - 1) and of every p(1) group inside the first and the last p(0) group, with ranks from the group sizes and words from the greedy rule; unrank gives the word, rank gives the rank, digest against the reference.

## Measured suite times (local)

One CPU, serial, gcc 11.4.0 at `-O1`, measured with Catch2 durations on the final files; this is not a CI time and not a timing assertion (the tests assert none). The plain column is the library and the tests built without sanitizers, with sanitized Catch2.

| case | fully sanitized (ASan + UBSan) | plain objects, sanitized Catch2 |
| --- | --- | --- |
| n 12 groups 1 to 3 | 17.12 s | 6.13 s |
| n 12 groups 4 to 6 | 17.38 s | 6.28 s |
| n 12 groups 7 to 9 | 17.53 s | 6.27 s |
| n 12 groups 10 to 11 | 11.77 s | 4.17 s |
| exhaustive n 11 | 5.26 s | 1.89 s |
| exhaustive n 0 to 10 | 0.53 s | 0.20 s |
| invalid classes exhaustive n 0 to 6 | 0.47 s | 0.20 s |
| sampled ranks against the reference | 0.05 s | 0.03 s |
| windows and group anchors for the large n | 0.01 s | 0.01 s |
| classes B C D E by construction n 3 to 16 | 0.00 s | 0.00 s |
| the other 5 cases (header, count, class A, next boundaries, check order) | 0.00 s together | 0.00 s together |
| whole suite, 15 cases | 70.1 s | 25.2 s |

Every case is under 30 s (the longest are the n = 12 cases). No extent was reduced. The first split of n = 12 into three cases (groups 1 to 4, 5 to 8 and 9 to 11) measured 29.4 s, 30.0 s and 22.5 s sanitized (one run, earlier build of the same files); it was changed to four cases of three, three, three and two groups so that every case is well under 30 s, with the same words and the same digests.

## Mutation testing (local)

Files: `core/cycperm/cycperm.cpp` md5 `ece08456dc488e470577d96fa557a5be`, `tests/cycperm/cycperm_tests.cpp` md5 `8a936e9b9a48b1be631caa754f8dad25`, `tools/cycperm_ref.py` md5 `8b4a8f52f9e9021c3ae4ba3f1f63294e`. Each mutant is a copy of the library with one change, compiled with ASan + UBSan and `-fno-sanitize-recover`, linked with the plain test object (the tests compiled at `-O1` without sanitizers). Every loop of every mutant (mechanical and hand-written) carries a step limit of 3000000 iterations. All runs were serial. The screen runs the 11 cases other than the four n = 12 cases; every mutant that survived the screen was then run alone on the whole suite (all 15 cases), and survivors are only those that passed it. The whole set (mechanical and hand-written) was run on the final files above. A baseline run of the unmutated library in the same harness takes 50.1, 49.5 and 49.2 s (an earlier, slower period measured 65.3, 65.5 and 65.4 s).

Each mutant is in exactly one class. Timeouts are not counted as kills, and no mutant was classed by a wall-clock timeout: none occurred (0 timeouts). The mutants whose loop reached the step limit are reported as "step-limited, non-termination not proven".

### Mechanical mutants: 280

Operator, boundary, constant, result-code and statement mutations of every code line of `cycperm.cpp` (the name is `L<line>_<column>_<new text>`):

- 41 failed to compile.
- 32 abnormal ends (sanitizer abort), each diagnosed below.
- 185 killed by an assertion failure (185 in the screen, 0 more on the full suite).
- 0 step-limited, non-termination not proven.
- 22 survived the whole suite; each is value-equivalent, with the argument below.
- 41 + 32 + 185 + 0 + 22 = 280.

Abnormal ends (diagnosis, count, names):

- 5: division by zero: `L10_9_0u`, `L11_15_2u`, `L12_17_0u`, `L91_19_x`, `L100_32_x`
- 5: write or read past a local array (AddressSanitizer): `L11_21_x_2`, `L12_14_x`, `L79_36_x`, `L79_40_x`, `L101_23_x`
- 10: shift exponent too large for the type: `L19_8_x`, `L19_14_x`, `L19_10_17u`, `L23_57_x`, `L23_55_0u`, `L19_27_5u`, `L22_21_x`, `L23_55_2u`, `L23_52_x`, `L23_45_5u`
- 12: index past the end of a local array: `L50_21_x`, `L50_23_17u`, `L94_25_x`, `L50_28_x`, `L50_15_1u`, `L51_15_x`, `L50_23_15u`, `L52_15_x`, `L61_13_x`, `L62_13_x`, `L162_37_x`, `L183_37_x`

All abnormal ends are an index, a shift or a division that the sanitizers caught in the mutated code, where the original code is well defined; none is a test failure and none is counted as a kill.

Survivors:

| mutant | mutation | why it cannot change a result |
| --- | --- | --- |
| `L11_21_x` | line 11: `for (u32 k = 1u; k <= n; ++k) {` becomes `for (u32 k = 1u; k < n; ++k) {` | The last factorial entry f[n] is never read: the code reads f[n - 1] (the total), f[n - i - 2] with i at least 0 in rank, and f[c - 2] in unrank, all at most f[n - 1]. Leaving it out changes no result. |
| `L19_35_x` | line 19: `if (n < 16u && (mask >> (4u * n)) != 0u) {` becomes `if (n < 16u && (mask >> (4u * n)) > 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L32_9_x` | line 32: `if (x == 0u) {` becomes `if (x <= 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L36_10_x` | line 36: `return n == 0u;` becomes `return n <= 0u;` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L70_23_2u` | line 70: `for (u32 i = 0u; i + 1u < n; ++i) {` becomes `for (u32 i = 0u; i + 2u < n; ++i) {` | At position n - 2 (two chains) exactly one value is allowed, so the number of allowed values below p(n - 2) is 0 and the term adds 0 times 0! = 0; the chain update after it is not read again. Stopping the rank loop one position earlier gives the same rank. |
| `L73_31_x` | line 73: `if (((ch.used >> v) & 1u) == 0u) {` becomes `if (((ch.used >> v) & 1u) <= 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L92_12_1u` | line 92: `u32 w = 0u;` becomes `u32 w = 1u;` | `w` is initialised only to be overwritten: at the last position exactly one value is unused and it is found, and at any other position the index is below the number of allowed values (the rank is below C_n), so a candidate is always found; the initial value is never read. |
| `L93_9_x` | line 93: `if (c == 1u) {` becomes `if (c <= 1u) {` | `c` is n - i with i below n, so c is at least 1 and `c <= 1u` is the same test as `c == 1u`. |
| `L94_19_1u` | line 94: `for (u32 v = 0u; v < n; ++v) {` becomes `for (u32 v = 1u; v < n; ++v) {` | At the last position the loop looks for the only unused value. If it is 0, starting the loop at 1 finds nothing and `w` stays at its initial value 0, the same result; if it is above 0 it is found. |
| `L95_33_x` | line 95: `if (((ch.used >> v) & 1u) == 0u) {` becomes `if (((ch.used >> v) & 1u) <= 0u) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L96_11_x` | line 96: `w = v;` becomes `w += v;` | `w` is 0 before the assignment and is assigned once (the last position has one unused value; the other branch stops at the first hit), so `w += v` stores the same value. |
| `L103_25_x` | line 103: `for (u32 v = 0u; v < n; ++v) {` becomes `for (u32 v = 0u; v <= n; ++v) {` | The extra iteration (v = n) is never reached: the index is below the number of allowed values, so the candidate is found at a value below n and the loop breaks first. |
| `L104_33_x` | line 104: `if (((ch.used >> v) & 1u) != 0u || v == ch.head[i]) {` becomes `if (((ch.used >> v) & 1u) > 0u || v == ch.head[i]) {` | Unsigned values: `x != 0u` and `x > 0u` (and `x == 0u` and `x <= 0u`) are the same test, so the result is the same on every input. |
| `L108_11_x` | line 108: `w = v;` becomes `w += v;` | `w` is 0 before the assignment and is assigned once (the last position has one unused value; the other branch stops at the first hit), so `w += v` stores the same value. |
| `L109_10_x` | line 109: `break;` becomes `;` | After `w = v` the counter `seen` is incremented, so `seen == idx` is false for every later value; without the `break` the loop changes nothing that matters (only its cost). |
| `L129_15_1u` | line 129: `for (u32 k = 2u; k < n; ++k) {` becomes `for (u32 k = 1u; k < n; ++k) {` | With k = 1 the product gets one more factor 1, the same value. |
| `L162_22_x` | line 162: `const u64 total = n < 2u ? 1u : f[n - 1u];` becomes `const u64 total = n <= 2u ? 1u : f[n - 1u];` | For n = 2 and n = 1 and n = 0 the total is 1 either way: f[1] = f[0] = 1 = C_2 = C_1, so `n < 2u ? 1u : f[n - 1u]` and the changed bound agree for every n (n = 2 reads f[1] = 1; n = 1 would read f[0] = 1). |
| `L162_24_1u` | line 162: `const u64 total = n < 2u ? 1u : f[n - 1u];` becomes `const u64 total = n < 1u ? 1u : f[n - 1u];` | For n = 2 and n = 1 and n = 0 the total is 1 either way: f[1] = f[0] = 1 = C_2 = C_1, so `n < 2u ? 1u : f[n - 1u]` and the changed bound agree for every n (n = 2 reads f[1] = 1; n = 1 would read f[0] = 1). |
| `L162_24_3u` | line 162: `const u64 total = n < 2u ? 1u : f[n - 1u];` becomes `const u64 total = n < 3u ? 1u : f[n - 1u];` | For n = 2 and n = 1 and n = 0 the total is 1 either way: f[1] = f[0] = 1 = C_2 = C_1, so `n < 2u ? 1u : f[n - 1u]` and the changed bound agree for every n (n = 2 reads f[1] = 1; n = 1 would read f[0] = 1). |
| `L183_22_x` | line 183: `const u64 total = n < 2u ? 1u : f[n - 1u];` becomes `const u64 total = n <= 2u ? 1u : f[n - 1u];` | For n = 2 and n = 1 and n = 0 the total is 1 either way: f[1] = f[0] = 1 = C_2 = C_1, so `n < 2u ? 1u : f[n - 1u]` and the changed bound agree for every n (n = 2 reads f[1] = 1; n = 1 would read f[0] = 1). |
| `L183_24_1u` | line 183: `const u64 total = n < 2u ? 1u : f[n - 1u];` becomes `const u64 total = n < 1u ? 1u : f[n - 1u];` | For n = 2 and n = 1 and n = 0 the total is 1 either way: f[1] = f[0] = 1 = C_2 = C_1, so `n < 2u ? 1u : f[n - 1u]` and the changed bound agree for every n (n = 2 reads f[1] = 1; n = 1 would read f[0] = 1). |
| `L183_24_3u` | line 183: `const u64 total = n < 2u ? 1u : f[n - 1u];` becomes `const u64 total = n < 3u ? 1u : f[n - 1u];` | For n = 2 and n = 1 and n = 0 the total is 1 either way: f[1] = f[0] = 1 = C_2 = C_1, so `n < 2u ? 1u : f[n - 1u]` and the changed bound agree for every n (n = 2 reads f[1] = 1; n = 1 would read f[0] = 1). |

### Hand-written mutants: 141

136 behavioural mutants for the check order, the size boundaries, the writes on failure, the result codes, the RankTooLarge and NoNext tests, the rank plus one step of next, the factorial table, the count product, the mask validity walk, the chain bookkeeping, and the rank and unrank arithmetic: 104 killed, 19 abnormal ends, 1 step-limited, 12 survived (all equivalent), 104 + 19 + 1 + 12 = 136. Plus 5 cost mutants in their own class below (136 + 5 = 141). The NoNext test and the rank plus one step have their own mutants (`nonext_*`, `next_step_*`).

| mutant | what it changes | result |
| --- | --- | --- |
| `size_before_null_count` | check order (size before null) | killed |
| `size_before_null_rank` | check order (size before null) | killed |
| `size_before_null_unrank` | check order (size before null) | killed |
| `size_before_null_next` | check order (size before null) | killed |
| `mask_before_size_rank` | check order (mask before size) | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `mask_before_size_next` | check order (mask before size) | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `nonext_before_mask_next` | check order (NoNext before mask) | abnormal end: shift exponent 32 is too large for 32-bit type 'unsigned int' |
| `null_removed_count` | null check removed | abnormal end: store to null pointer of type 'uint64_t' |
| `null_removed_rank` | null check removed | abnormal end: store to null pointer of type 'uint64_t' |
| `null_removed_unrank` | null check removed | killed |
| `null_removed_next` | null check removed | killed |
| `size_ge_count` | size boundary | killed |
| `size_gt_22_count` | size boundary | killed |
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
| `wfail_badarg_rank` | writes on failure | killed |
| `code_toolarge_badarg` | result codes | killed |
| `code_nullarg_badarg_count` | result codes | killed |
| `code_badarg_toolarge_rank` | result codes | killed |
| `code_ranktoolarge_badmask` | result codes | killed |
| `code_nonext_ok` | result codes | killed |
| `code_badmask_badarg` | result codes | killed |
| `code_badmask_next_nonext` | result codes | killed |
| `ranktoolarge_gt` | RankTooLarge boundary | killed |
| `ranktoolarge_minus1` | RankTooLarge boundary | killed |
| `ranktoolarge_removed` | RankTooLarge test removed | killed |
| `total_zero_unrank` | total for n below 2 | killed |
| `total_lt3_unrank` | total for n below 2 | survived (equivalent): For n = 2 and n = 1 and n = 0 the total is 1 either way: f[1] = f[0] = 1 = C_2 = C_1, so `n < 2u ? 1u : f[n - 1u]` and the changed bound agree for every n (n = 2 reads f[1] = 1; n = 1 would read f[0] = 1). |
| `total_lt1_unrank` | total for n below 2 | survived (equivalent): For n = 2 and n = 1 and n = 0 the total is 1 either way: f[1] = f[0] = 1 = C_2 = C_1, so `n < 2u ? 1u : f[n - 1u]` and the changed bound agree for every n (n = 2 reads f[1] = 1; n = 1 would read f[0] = 1). |
| `total_idx_unrank` | total index | killed |
| `total_zero_next` | total for n below 2 | killed |
| `total_lt3_next` | total for n below 2 | survived (equivalent): For n = 2 and n = 1 and n = 0 the total is 1 either way: f[1] = f[0] = 1 = C_2 = C_1, so `n < 2u ? 1u : f[n - 1u]` and the changed bound agree for every n (n = 2 reads f[1] = 1; n = 1 would read f[0] = 1). |
| `total_lt1_next` | total for n below 2 | survived (equivalent): For n = 2 and n = 1 and n = 0 the total is 1 either way: f[1] = f[0] = 1 = C_2 = C_1, so `n < 2u ? 1u : f[n - 1u]` and the changed bound agree for every n (n = 2 reads f[1] = 1; n = 1 would read f[0] = 1). |
| `total_idx_next` | total index | killed |
| `nonext_removed` | NoNext test removed | killed |
| `nonext_eq_r` | NoNext boundary | killed |
| `nonext_plus2` | NoNext boundary | killed |
| `nonext_minus1` | NoNext boundary | killed |
| `nonext_ge` | NoNext boundary | survived (equivalent): The rank r is below the total (the mask is valid), so r + 1 is at most the total and `r + 1u >= total` is the same test as `r + 1u == total`. |
| `next_step_r` | next rank + 1 step | killed |
| `next_step_r2` | next rank + 1 step | killed |
| `next_no_decode` | next mask check removed | killed |
| `rank_no_decode` | rank mask check removed | killed |
| `fact_n_in_rank` | factorial table size | abnormal end: stack-buffer-overflow |
| `fact_n_in_unrank` | factorial table size | abnormal end: stack-buffer-overflow |
| `fact_n_in_next` | factorial table size | abnormal end: stack-buffer-overflow |
| `fact_f0` | factorial start | abnormal end: division by zero |
| `fact_k_start` | factorial loop start | abnormal end: division by zero |
| `fact_k_short` | factorial loop bound | survived (equivalent): The last factorial entry f[n] is never read: the code reads f[n - 1] (the total), f[n - i - 2] with i at least 0 in rank, and f[c - 2] in unrank, all at most f[n - 1]. Leaving it out changes no result. |
| `fact_mul_add` | factorial recurrence | killed |
| `fact_mul_k1` | factorial recurrence | killed |
| `count_c_init0` | count start | killed |
| `count_c_init2` | count start | killed |
| `count_k_start` | count loop start | killed |
| `count_k_start1` | count loop start | survived (equivalent): With k = 1 the product gets one more factor 1, the same value. |
| `count_k_long` | count loop bound | killed |
| `count_k_short` | count loop bound | killed |
| `count_mul_add` | count recurrence | killed |
| `count_out_one` | count result | killed |
| `decode_high_n16` | n = 16 (shift by 64) | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `decode_high_shift_up` | mask bit at 4n | killed |
| `decode_high_shift_down` | mask bit at 4n | abnormal end: shift exponent 4294967292 is too large for 64-bit type 'long unsigned  |
| `decode_high_removed` | mask bit test removed | killed |
| `decode_high_n15` | n = 16 guard boundary | killed |
| `decode_value_gt_n` | value boundary | killed |
| `decode_value_removed` | value test removed | killed |
| `decode_nibble_mask` | nibble width | killed |
| `decode_digit_shift` | digit position | abnormal end: shift exponent 64 is too large for 64-bit type 'long unsigned int' |
| `decode_p_not_stored` | value store | killed |
| `decode_walk_start` | walk start | killed |
| `decode_walk_p0` | walk step | killed |
| `decode_walk_ret_ge` | walk return test | survived (equivalent): Inside the loop s is at most n, so `s >= n` is the same test as `s == n`. |
| `decode_walk_ret_le` | walk return test | killed |
| `decode_walk_ret_true` | walk return test | killed |
| `decode_walk_zero_removed` | walk return test removed | killed |
| `decode_walk_short` | walk bound | killed |
| `decode_walk_long` | walk bound | killed |
| `decode_walk_s_start` | walk bound | killed |
| `decode_final_true` | walk fallthrough | killed |
| `decode_final_false` | walk fallthrough | killed |
| `chains_init_head` | chain init | killed |
| `chains_init_tail` | chain init | killed |
| `chains_init_used` | chain init | killed |
| `chains_assign_used_removed` | chain assign | killed |
| `chains_assign_used_i` | chain assign | killed |
| `chains_assign_head_removed` | chain assign | killed |
| `chains_assign_tail_removed` | chain assign | killed |
| `chains_assign_h_v` | chain assign | killed |
| `chains_assign_t_i` | chain assign | killed |
| `rank_cnt_start` | rank count start | killed |
| `rank_cnt_incl` | rank count bound | killed |
| `rank_used_test` | rank used test | killed |
| `rank_used_removed` | rank used test removed | killed |
| `rank_head_test_eq` | rank own-chain head test | killed |
| `rank_head_test_removed` | rank own-chain head test removed | killed |
| `rank_head_test_tail` | rank own-chain head test | killed |
| `rank_weight_up` | rank weight | killed |
| `rank_weight_down` | rank weight | killed |
| `rank_assign` | rank sum | killed |
| `rank_cnt_twice` | rank count | killed |
| `rank_loop_last` | rank loop bound | killed |
| `rank_loop_short` | rank loop bound | survived (equivalent): At position n - 2 (two chains) exactly one value is allowed, so the number of allowed values below p(n - 2) is 0 and the term adds 0 times 0! = 0; the chain update after it is not read again. Stopping the rank loop one position earlier gives the same rank. |
| `rank_assign_removed` | rank chain update removed | killed |
| `rank_assign_wrong` | rank chain update | killed |
| `unrank_last_used` | unrank last value | killed |
| `unrank_c1` | unrank last position | killed |
| `unrank_idx_mod` | unrank index | killed |
| `unrank_idx_c1` | unrank index weight | killed |
| `unrank_sub_removed` | unrank subtraction | killed |
| `unrank_sub_c1` | unrank subtraction weight | killed |
| `unrank_used_removed` | unrank pick skips used | killed |
| `unrank_head_removed` | unrank pick skips own head | killed |
| `unrank_head_tail` | unrank pick skips own head | killed |
| `unrank_seen_gt` | unrank pick compare | survived (equivalent): `seen` starts at 0 and grows by 1, so it first reaches idx when it equals idx; `seen >= idx` and `seen == idx` pick the same value. |
| `unrank_seen_plus` | unrank pick compare | killed |
| `unrank_seen_start` | unrank pick start | killed |
| `unrank_seen_inc_removed` | unrank pick count | killed |
| `unrank_break_removed` | unrank pick break | survived (equivalent): After `w = v` the counter `seen` is incremented, so `seen == idx` is false for every later value; without the `break` the loop changes nothing that matters (only its cost). |
| `unrank_w_default` | unrank pick default | survived (equivalent): `w` is initialised only to be overwritten: at the last position exactly one value is unused and it is found, and at any other position the index is below the number of allowed values (the rank is below C_n), so a candidate is always found; the initial value is never read. |
| `unrank_pack_shift` | unrank pack | killed |
| `unrank_pack_add` | unrank pack | killed |
| `unrank_assign_removed` | unrank chain update removed | killed |
| `unrank_loop_short` | unrank loop bound | killed |

### Cost mutants: 5

Same results, a value-equivalent change that only costs time, measured on the whole suite in the same harness against the baseline of 49.6 s. They are their own class: not kills and not survivors of the behavioural class.

| mutant | what it changes | full suite | against 49.6 s |
| --- | --- | --- | --- |
| `cost_rank_twice` | rank_of runs twice in cycperm_rank | 57.3 s | +16% |
| `cost_unrank_twice` | unrank_of runs twice in cycperm_unrank | 57.6 s | +16% |
| `cost_next_rank_twice` | next ranks the word twice | 56.4 s | +14% |
| `cost_fact_full` | the factorial table is always built to 16 | 50.0 s | +1% |
| `cost_count_twice` | count runs the product twice | 51.0 s | +3% |

The cost times are the mean of three runs of each binary, interleaved with three runs of the unmutated library (50.1, 49.5 and 49.2 s) on one CPU, one after another. The three cost mutants that run the heavy part twice cost about 14 to 16 percent; no test asserts a time, so they pass and are listed as cost, not as kills. Timing in this sandbox varies with machine load: an earlier harness baseline and earlier suite measurements (65.3, 65.5 and 65.4 s harness baseline; 88.8 s sanitized and 35.6 s plain suite totals in an interim status) were taken in a slower period. The survivor runs (about 49.6 to 55.8 s each) and the table above are from the later, faster period and are the figures to use.

Totals: 280 mechanical + 141 hand-written = 421 mutants.

## Set sizes

### Constructed invalid words, n = 3 to 16 (attempts / distinct, from `python3 tools/cycperm_ref.py constructed`, pinned in the test)

Distinct counts are below the attempts where the random draw repeats or where the set is small. Class E has no word at n = 3, and class B has none at n = 16 (every word has all 16 digits used).

| n | B | C | D1 (test name D) | D2 (test name E) |
| --- | --- | --- | --- | --- |
| 3 | 780 / 78 | 240 / 12 | 60 / 4 | 0 / 0 |
| 4 | 720 / 276 | 240 / 69 | 60 / 15 | 60 / 3 |
| 5 | 660 / 506 | 240 / 173 | 60 / 40 | 60 / 19 |
| 6 | 600 / 570 | 240 / 220 | 60 / 53 | 60 / 51 |
| 7 | 540 / 531 | 240 / 228 | 60 / 59 | 60 / 59 |
| 8 | 480 / 480 | 240 / 237 | 60 / 60 | 60 / 60 |
| 9 | 420 / 420 | 240 / 238 | 60 / 60 | 60 / 60 |
| 10 | 360 / 360 | 240 / 236 | 60 / 60 | 60 / 60 |
| 11 | 300 / 300 | 240 / 239 | 60 / 60 | 60 / 60 |
| 12 | 240 / 240 | 240 / 238 | 60 / 60 | 60 / 60 |
| 13 | 180 / 180 | 240 / 238 | 60 / 60 | 60 / 60 |
| 14 | 120 / 120 | 240 / 239 | 60 / 60 | 60 / 60 |
| 15 | 60 / 60 | 240 / 238 | 60 / 60 | 60 / 60 |
| 16 | 0 / 0 | 240 / 239 | 60 / 60 | 60 / 60 |

### Class counts of masks, n = 0 to 6 (valid / B / C / D1 / D2)

| n | valid | B | C | D1 | D2 |
| --- | --- | --- | --- | --- | --- |
| 0 | 1 | 0 | 0 | 0 | 0 |
| 1 | 1 | 15 | 0 | 0 | 0 |
| 2 | 1 | 252 | 2 | 1 | 0 |
| 3 | 2 | 4069 | 21 | 4 | 0 |
| 4 | 6 | 65280 | 232 | 15 | 3 |
| 5 | 24 | 1045451 | 3005 | 76 | 20 |
| 6 | 120 | 16730560 | 45936 | 455 | 145 |

### Class A (valid low part plus high bits), distinct words per n

n = 0 to 15: 65, 61, 57, 106, 245, 225, 205, 185, 165, 145, 125, 105, 85, 65, 45, 25.

## Not run

- MSVC, Clang, Windows, Android and any CI job: no result is claimed here.
- A build without sanitizers was run for the plain timings only (the same assertions, passing).
- The invalid-mask sweep is exhaustive only for n up to 6; for n = 7 to 16 the invalid masks are the constructed classes above (one bad property on a valid low part), not all masks.
- n = 13 to 16 are not exhaustive (479001600 words at n = 13 alone): they are covered by 2000 sampled ranks per n, the windows, the group anchors and the boundary words.
- The sampled words for n = 13 to 16 come from a counting descent that shares the completion-count idea with the library (validated as described under Tests); no counting-free reference reaches those ranks.
- Fuzzing, valgrind, 32-bit and big-endian builds, optimisation levels other than `-O1`.
