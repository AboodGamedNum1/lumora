# setpart: ranking of set partitions

Code: `core/setpart/setpart.cpp` (contract in `core/setpart/setpart.h`). Tests: `tests/setpart/setpart_tests.cpp`. Reference: `tools/setpart_ref.py`. Evidence label: unit tests only (local, gcc 11.4.0 with `-O1` and ASan + UBSan; no CI result is claimed here, and nothing was run with MSVC, Clang, Windows or Android).

## Rule

- A partition of n elements (n at most 15) is a restricted growth string a_0 ... a_(n-1): a_0 = 0 and each digit is at most 1 plus the largest earlier digit. Each digit takes four bits of a u64 mask, a_0 in the most significant used nibble. The strings are ranked in lexicographic order, which is the numeric order of the masks: ranks 0 to B_n - 1 with no gaps (B_n is the Bell number, B_0 = 1, B_15 = 1382958545).
- `setpart_count` gives B_n for n up to 25 (B_25 = 4638590332229999353, the largest Bell number below 2^64). `setpart_rank` gives the rank of a valid mask. `setpart_unrank` gives the mask of a rank below B_n. `setpart_next` gives the mask with the next rank, `NoNext` for the last one (0, 1, ..., n - 1).
- Check order, as the header says: null `out` (NullArgument), then the size limit (count: n above 25 is TooLarge; the other three: n above 15 is BadArgument, before any mask check), then an invalid mask (BadMask), then for unrank a rank of B_n or more (RankTooLarge, including the u64 maximum; n = 0 accepts only rank 0), then NoNext. Nothing is written to `*out` on a failure.
- A mask is valid for n when it has no bit at position 4n or above (for n = 15 that is bit 60; the shift is by 4n with n at most 15 and nothing is shifted by 64), a_0 = 0, and every digit is at most 1 plus the largest digit before it.
- Pure integer. No heap, recursion, mutable statics, static or constexpr tables, 128-bit types, builtins or intrinsics. Per-call local arrays only: a completion table of 16 x 17 u64 (2176 bytes) for rank and unrank, two arrays of 26 u64 for count, and arrays of 16 u32 for digits.

## Method

- F(r, k) is the number of ways to finish r more digits when k blocks are open: F(0, k) = 1 and F(r, k) = k F(r - 1, k) + F(r - 1, k + 1) (the next digit is one of the k open blocks, or it opens a new block). B_n = F(n - 1, 1) for n at least 1. A call fills only the cells with r + k at most n (rows 0 to n - 1); the other cells are zeroed and never read.
- `setpart_rank`: validity first (so an invalid mask never fills the table). Then walk the digits from position 1 with k open blocks: for each smaller digit c below a_i add F(n - 1 - i, k) (c is an open block, so k stays open), then open a block if a_i = k. At most 14 x 14 additions.
- `setpart_unrank`: n = 0 takes only rank 0. Otherwise a rank of B_n or more is RankTooLarge before any digit is made. At each position take the smallest digit c such that the rank is below F(n - 1 - i, k) (or F(n - 1 - i, k + 1) for c = k, the new block), subtracting the skipped counts. The up-front test makes the walk always stop at a digit of at most k.
- `setpart_next`: no table. Scan from the last position to position 1 for the rightmost digit that is at most the largest digit before it. That digit grows by one and every digit after it becomes 0. When no such digit exists the word is the last one. a_0 is never raised.
- `setpart_count` uses a different method from rank and unrank: the Aitken (Bell) triangle in two local arrays. Row r has r + 1 values, a[r][0] = a[r - 1][r - 1] and a[r][j] = a[r][j - 1] + a[r - 1][j - 1]; a[r][0] = B_r and a[r][r] = B_(r + 1). Only rows 0 to n - 1 are made and the answer is the last value of row n - 1 (n = 0 is answered directly).
- Cost: at most about 300 table cells and 200 further steps per call.

## Proofs of the bounds

- **Largest completion cell.** F(r, k) is at most B_(r + k): a completion of r digits with k open blocks is a set partition of r + k elements in which the first k elements are in different blocks, and these are a subset of all partitions of r + k elements. Every cell a call fills has r + k at most n, and n is at most 15, so every cell is at most B_15 = 1382958545 (below 2^31). F(14, 1) = B_15 reaches it, so this is the largest cell. Each sum in the fill, k F(r - 1, k) + F(r - 1, k + 1), is F(r, k) itself with nonnegative terms, so no partial sum is larger. The sum in rank is the number of words below the mask, at most B_n - 1; the subtractions in unrank never go below 0 because a digit is only skipped when the rank is at least its count.
- **Largest Aitken cell.** Every value in row r is at least its left neighbour (each is the left neighbour plus a nonnegative term), so the largest value of row r is the last one, B_(r + 1). A call with n makes rows 0 to n - 1, so its largest cell is B_n, at most B_25 = 4638590332229999353 < 2^64 = 18446744073709551616 (about 25 percent of the range). The row after, which would hold B_26 = 49631246523618756274 (above 2^64), is never made.
- **Early TooLarge does not depend on an overflowed value.** `setpart_count` returns TooLarge from the comparison `n > 25` alone, before any array is touched, so no cell is formed for n = 26 or above (the test also calls n = 26, 27, 31, 32, 63, 64, 65, 255, 2^31 and 2^32 - 1). A mutant that makes the extra row (`i <= n`) or removes the early test is killed (see the hand mutants).
- **Shifts.** The only shifts of a mask are by 4n (the high-bit test), by 4 (digit assembly) and by 4(n - 1 - i): with n at most 15 these exponents are at most 60. The size check comes before any shift, so n = 16 and above never shifts. Mutants that shift by 4(n + 1) or by 4(n - 1) at the edge are caught by UBSan (shift exponent 64, or a wrapped exponent).
- **Index bounds.** Digits are read at positions 0 to n - 1 (arrays of 16), the table reads rows n - 1 - i with i from 1, and columns k or k + 1 with k at most i + 1, so r + k is at most n, inside the filled cells and inside the 16 x 17 table.
- **`next` is the next word.** Every later word first differs from the given one at some position p, with a larger digit. A digit can grow by one exactly when it is at most the largest digit before it (any larger digit is invalid). The next word is the one with p as far right as possible, the smallest larger digit at p and the smallest valid tail; digit 0 is always valid, so the tail is all zeros. A word with no such p is the last word.

## Tests

Expected values come from the header examples, from FNV-1a 64-bit digests made by `tools/setpart_ref.py` (Python standard library only, no code shared with the library), and from test-only oracles of a different method.

**What the reference and the library share.** Both rank and unrank by digit-by-digit counting of completions (a mistake in that idea would need the independent checks below to show). They differ in the counts and in the lists:
- Bell numbers in the reference: the Stirling-number sum and the binomial recurrence B_n = sum of C(n - 1, k) B_k; the Aitken triangle is also there and all three must agree for n = 0..26 (`check`). The library count uses the Aitken triangle only. The test uses the binomial recurrence and the Touchard congruence B_(n + p) = B_n + B_(n + 1) modulo p (p = 2, 3, 5, 7, 11, 13, 17, 19, 23) as oracles for the constants.
- Completion counts: the reference and the test use the closed form F(r, k) = sum over j of C(r, j) k^j B_(r - j) (choose the j digits that go into open blocks; the other r - j digits are a set partition into new blocks); `check` compares it with the step recurrence of the library for every cell with r up to 15. The library uses only the step recurrence.
- Lists: for n up to 9 `check` compares the closed-form rank and unrank with a depth-first enumeration (no counts). The digests of the exhaustive and chain sets are made with an odometer started at a closed-form unrank. In the test the lists come from an iterative depth-first odometer; its step is the same idea as `setpart_next` (the rightmost digit that can grow), so the independent evidence for `next` is the rank bijection (rank of the i-th word is i), `next(unrank(r)) = unrank(r + 1)`, the digests from the reference, and the prefix-class successor check in G6.

Extents (digests and totals are constants in the test, made by `python3 tools/setpart_ref.py emit`):

| set | what | size | digest |
| --- | --- | --- | --- |
| G1 | all header examples (counts, ranks, unranks, nexts, BadMask, RankTooLarge, NoNext, n = 0) | about 100 calls | none (direct values) |
| G2 | B_0..B_25 against the constants, the binomial recurrence and the Touchard congruence; n = 26, 27, 31, 32, 63, 64, 65, 255, 2^31, 2^32 - 1 are TooLarge | 26 + 10 | none |
| G3 | check order for all four functions (null before size before mask before rank), `*out` untouched with guard cells on both sides, first and last word and B_n boundaries for every n = 0..15 | about 400 | none |
| G4 | every word for n = 0..12 in lexicographic order, each: unrank(i) = word, rank(word) = i, next(word) = following word (depth-first odometer), NoNext at the end | 5034585 words, B_n asserted per n | `0xC2FCDF155AC245D7` |
| G5 | every mask below 16^n for n = 1..6 (17895696 masks in all): valid ones (B_n of them, in rank order) by rank, unrank and next, invalid ones BadMask from rank and next with `*out` untouched; the class counts B = 15 * 16^(n-1), C = 16^(n-1) - B_n and the overlay D2 (91, 2080, 38494, 665807, 11176141 for n = 2..6) are asserted exactly | 17895696 masks | none (counts) |
| G6 | prefix boundaries (below) | 19999 cases | `0xB9210AC4F04C8ACB` |
| G6b | n = 13, 14, 15: 1000 seeded prefixes of length 4 to 12 each, their last word, its rank, unrank(rank) and next against unrank(rank + 1) | 3000 cases | `0x2584BA4031653474`, `0x45D09207AD61A929`, `0xE936EC05AE0F9A58` |
| G7 | n = 13, 14, 15: the first 200000 and the last 200000 words as next chains (rank of word i is start + i, next = unrank(rank + 1), NoNext at B_n - 1), and 300000 seeded ranks (`sm(0x5EED5000 + n) mod B_n`): unrank, rank back, next | 1200000 chain words, 900000 sampled ranks | first: `0xAF12767A034A57EF` (the same masks for all three n); last: `0x7522673C02B28617`, `0x1992CE91ADBD3908`, `0xD9B62CE0B1849EE4`; samples: `0x9E398A25C0003750`, `0xE475422E403D70A4`, `0xCE5023F2F47C7E10` |
| G8 | invalid-mask classes A to D2, seeded samples and edges (below) | 58 sample rows | per row |

n = 13 (27644437 words), 14 (190899322) and 15 (1382958545) are not exhaustive; their sets are the chains, the samples and the prefix boundaries above. The seeded draws use splitmix at fixed stream positions; the test and the reference both write the generators out in full.

### G6: prefix boundaries

For every n = 1..15 and every prefix length p = 1..n the test takes valid prefixes (a prefix is the word of rank r among the B_p words of length p, from `unrank`): all B_p prefixes for p up to 7 and 256 seeded prefixes for p = 8..n (`sm(0x9E1F0000 + 64 n + p) mod B_p`). Per prefix it forms the first word of the prefix class (the prefix followed by zeros) and the last word (the prefix followed by digits that each open a new block), the class size from the closed form above, and checks: rank(last) = rank(first) + size - 1, unrank gives both words back, `next(last)` equals unrank(rank(last) + 1), has that rank, and equals the first word of the next prefix class of the same length (`next` applied to the prefix at length p, shifted back); the last class gives NoNext from both. The cases with p = 1, 2, 3 (the mandatory part) are 1 for n = 1, 3 for n = 2 and 8 for each n = 3..15: 108 cases. The prefix cases per n:

| n | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| cases | 1 | 3 | 8 | 23 | 75 | 278 | 1155 | 1411 | 1667 | 1923 | 2179 | 2435 | 2691 | 2947 | 3203 |

Total 19999 cases (all prefixes up to length 7, which is 10783, and 9216 seeded ones).

### G8: invalid-mask classes

Classes by precedence for a mask at n (n at most 15): **A** a bit at position 4n or above; else **B** a_0 is not 0; else **C** some digit is above 1 plus the largest digit before it. A mask that is none of them is valid. D1 and D2 are overlays, not extra classes: **D1** is a class A mask whose low 4n bits are also invalid (by B or C), **D2** is a class B mask that also has a later digit above 1 plus the largest digit before it (the largest starting at a_0). Both are assigned by the precedence rule (D1 to A, D2 to B), and are checked with the class they belong to.

Full sizes (from the full sweep for n = 1..6 and from the formulas): class B has 15 * 16^(n-1) masks, class C has 16^(n-1) - B_n, class A has 2^64 - 2^(4n) masks, D2 has 15 * 16^(n-1) minus the number of words without a skip. For n = 1: B = 15, C = 0, D2 = 0. For n = 2: B = 240, C = 14, D2 = 91. For n = 3: B = 3840, C = 251, D2 = 2080. Classes with fewer than 100 distinct masks: n = 0 B, C, D1, D2 (empty: no digit), n = 1 C and D2 (empty), n = 1 B (15), n = 2 C (14) and D2 (91). They are covered by the full sweep of G5 with exact asserted counts (the n = 6 sweep ran in about 0.7 s, so all of n = 1..6 is a full sweep and no sampled fallback was needed).

Samples (seeded, distinct masks per class, set in a `std::set`): kinds A and D1 draw a low part from the low 4n bits and a nonzero high part from bits 4n to 63; kinds B, C and D2 draw masks below 4n bits until the class fits. The seed is `0x5E7A27C0DE xor (kind << 40) xor n` with kind 1 to 5 for A, B, C, D1, D2, two splitmix draws per attempt. Targets are 400 distinct for A, B and C, 200 for D1 and D2. Rows: A and D1 at n = 0..15 (D1 from n = 1), B, C and D2 at n = 7..15. Attempts (all draws, rejected and repeated ones included) versus distinct masks, per row, from the reference and asserted exactly in the test together with the digest of the kept masks:

| n | A | D1 | B | C | D2 |
| --- | --- | --- | --- | --- | --- |
| 0 | 400 / 400 | none | none | none | none |
| 1 | 400 / 400 | 211 / 200 | full sweep | full sweep | full sweep |
| 2 | 400 / 400 | 201 / 200 | full sweep | full sweep | full sweep |
| 3 | 400 / 400 | 200 / 200 | full sweep | full sweep | full sweep |
| 4 | 400 / 400 | 200 / 200 | full sweep | full sweep | full sweep |
| 5 | 400 / 400 | 200 / 200 | full sweep | full sweep | full sweep |
| 6 | 400 / 400 | 200 / 200 | full sweep | full sweep | full sweep |
| 7 | 400 / 400 | 200 / 200 | 420 / 400 | 6579 / 400 | 287 / 200 |
| 8 | 400 / 400 | 200 / 200 | 425 / 400 | 6013 / 400 | 298 / 200 |
| 9 | 400 / 400 | 200 / 200 | 429 / 400 | 6610 / 400 | 270 / 200 |
| 10 | 400 / 400 | 200 / 200 | 423 / 400 | 6629 / 400 | 265 / 200 |
| 11 | 400 / 400 | 200 / 200 | 427 / 400 | 6485 / 400 | 280 / 200 |
| 12 | 400 / 400 | 200 / 200 | 427 / 400 | 6834 / 400 | 288 / 200 |
| 13 | 400 / 400 | 200 / 200 | 428 / 400 | 6985 / 400 | 272 / 200 |
| 14 | 403 / 400 | 201 / 200 | 432 / 400 | 6401 / 400 | 269 / 200 |
| 15 | 428 / 400 | 215 / 200 | 426 / 400 | 5933 / 400 | 276 / 200 |

Every sampled mask is also classified again by the digit-loop oracle, and must give BadMask from `setpart_rank` and `setpart_next` with `*out` untouched. The edge set per n = 0..15 (class A, 7 masks each): bit 4n, bit 63, all ones, all ones from bit 4n up, bit 4n or the last word, bit 63 or the last word, and bit 4n + 1; the n = 15 masks are the ones with bits 60 to 63 set.

### Runtimes (local, one run)

| case | plain objects | ASan + UBSan |
| --- | --- | --- |
| G4 | 3.0 s | 8.6 s |
| G7 | 1.8 s | 5.3 s |
| G5 | 0.27 s | 0.67 s |
| G6, G6b, G8, G1 to G3 | under 0.05 s each | under 0.12 s each |
| whole suite | 5.1 s | 14.7 s |

("Plain objects" are the library and test compiled at `-O1` without sanitizers, linked against the sanitizer-built Catch2 library of the local build tree. The longest case is under 10 s, so no case is near the 30 s limit.) No timing is asserted in the tests.

## Mutation

Method: mechanical mutants of `core/setpart/setpart.cpp` made by a script (relational and arithmetic operator swaps, constants plus or minus one, result-code swaps, statement removal), one mutant at a time, serial (nothing else was running in the sandbox, no concurrent mutant runs), each built with `-O1 -fsanitize=address,undefined -fno-sanitize-recover=all` and linked against the compiled test object. Each mutant is in exactly one class. Results of the first pass (the test and library files were not changed after it, md5 below):

| class | count |
| --- | --- |
| mutants made | 314 |
| do not compile | 36 |
| killed by an assertion | 202 |
| killed by an abnormal end (sanitizer abort) | 35 |
| timeout, "step-limited, non-termination not proven" | 7 |
| survived | 34 |

Of the 278 mutants that compile, 202 + 35 + 7 + 34 = 278. One mutant (`L21_26_x`, `i < n` to `i <= n` in the digit loop of `read_digits`) hit the time limit in the first pass but, rerun alone with the loop counters, finished and failed an assertion after 52 s, so it is counted as killed by an assertion (it is slow, not a hang). The classes are mutually exclusive. The time limit per mutant was 60 s for the first 236 and 40 s for the rest (the suite takes about 14 s when it passes, so both limits leave margin).

**Abnormal ends.** Every one is a sanitizer abort with a named cause; each mutant is listed with its source line (library line numbers of this commit):

| mutant | source line | diagnosis |
| --- | --- | --- |
| L19_16_5u | 19 `if ((mask >> (4u * n)) != 0u) return false;` | UBSan: shift exponent 75 is too large for 64-bit |
| L21_21_x | 21 `for (u32 i = 0u; i < n; ++i) {` | UBSan: shift exponent 4294967292 is too large for 64-bit |
| L22_52_x | 22 `const u32 v = static_cast<u32>((mask >> (4u * (n - 1u - i))) & 15u);` | UBSan: shift exponent 64 is too large for 64-bit |
| L22_57_x | 22 `const u32 v = static_cast<u32>((mask >> (4u * (n - 1u - i))) & 15u);` | UBSan: shift exponent 64 is too large for 64-bit |
| L22_45_5u | 22 `const u32 v = static_cast<u32>((mask >> (4u * (n - 1u - i))) & 15u);` | UBSan: shift exponent 70 is too large for 64-bit |
| L22_55_2u | 22 `const u32 v = static_cast<u32>((mask >> (4u * (n - 1u - i))) & 15u);` | UBSan: shift exponent 4294967292 is too large for 64-bit |
| L36_28_x | 36 `u64 f[kNoDigits][kNoDigits + 1u];` | UBSan: index 15 out of bounds for |
| L36_31_0u | 36 `u64 f[kNoDigits][kNoDigits + 1u];` | UBSan: index 16 out of bounds for |
| L40_21_x | 40 `for (u32 r = 0u; r < kNoDigits; ++r)` | ASan: stack-buffer-overflow |
| L44_22_x | 44 `for (u32 k = 1u; k + r <= n; ++k) t->f[r][k] = k * t->f[r - 1u][k] + t` | UBSan: index 17 out of bounds for |
| L44_33_x | 44 `for (u32 k = 1u; k + r <= n; ++k) t->f[r][k] = k * t->f[r - 1u][k] + t` | UBSan: index 4294967295 out of bounds for |
| L47_44_x | 47 `u32 opened(u32 c, u32 k) { return c == k ? k + 1u : k; }  // blocks op` | UBSan: index 4294967295 out of bounds for |
| L53_8_x | 53 `if (n == 0u) {` | UBSan: index 4294967295 out of bounds for |
| L53_11_1u | 53 `if (n == 0u) {` | UBSan: index 4294967295 out of bounds for |
| L57_21_x | 57 `u64 prev[kMaxCountN + 1u];` | UBSan: index 24 out of bounds for |
| L58_20_x | 58 `u64 cur[kMaxCountN + 1u];` | UBSan: index 24 out of bounds for |
| L60_26_x | 60 `for (u32 i = 1u; i < n; ++i) {  // rows 1 to n - 1; row i starts with ` | UBSan: index 4294967295 out of bounds for |
| L60_15_0u | 60 `for (u32 i = 1u; i < n; ++i) {  // rows 1 to n - 1; row i starts with ` | UBSan: index 4294967295 out of bounds for |
| L61_22_2u | 61 `cur[0] = prev[i - 1u];` | UBSan: index 4294967295 out of bounds for |
| L62_29_x | 62 `for (u32 j = 1u; j <= i; ++j) cur[j] = cur[j - 1u] + prev[j - 1u];` | UBSan: index 4294967295 out of bounds for |
| L62_17_0u | 62 `for (u32 j = 1u; j <= i; ++j) cur[j] = cur[j - 1u] + prev[j - 1u];` | UBSan: index 4294967295 out of bounds for |
| L62_51_2u | 62 `for (u32 j = 1u; j <= i; ++j) cur[j] = cur[j - 1u] + prev[j - 1u];` | UBSan: index 4294967295 out of bounds for |
| L62_66_2u | 62 `for (u32 j = 1u; j <= i; ++j) cur[j] = cur[j - 1u] + prev[j - 1u];` | UBSan: index 4294967295 out of bounds for |
| L65_15_x | 65 `*out = prev[n - 1u];  // the last value of row n - 1 is B_n (for n = 1` | UBSan: index 26 out of bounds for |
| L65_18_2u | 65 `*out = prev[n - 1u];  // the last value of row n - 1 is B_n (for n = 1` | UBSan: index 4294967295 out of bounds for |
| L78_21_x | 78 `for (u32 i = 1u; i < n; ++i) {` | UBSan: index 4294967295 out of bounds for |
| L79_54_x | 79 `for (u32 c = 0u; c < d[i]; ++c) rank += t.f[n - 1u - i][opened(c, k)];` | UBSan: index 16 out of bounds for |
| L79_52_2u | 79 `for (u32 c = 0u; c < d[i]; ++c) rank += t.f[n - 1u - i][opened(c, k)];` | UBSan: index 4294967295 out of bounds for |
| L80_5_x | 80 `k = opened(d[i], k);` | UBSan: index 24 out of bounds for |
| L89_8_x | 89 `if (n == 0u) {` | UBSan: index 4294967295 out of bounds for |
| L89_11_1u | 89 `if (n == 0u) {` | UBSan: index 4294967295 out of bounds for |
| L96_19_x | 96 `if (rank >= t.f[n - 1u][1]) return SpResult::RankTooLarge;  // B_n` | UBSan: index 16 out of bounds for |
| L99_21_x | 99 `for (u32 i = 1u; i < n; ++i) {` | UBSan: index 4294967295 out of bounds for |
| L102_28_2u | 102 `const u64 w = t.f[n - 1u - i][opened(c, k)];` | UBSan: index 4294967295 out of bounds for |
| L127_19_x | 127 `const u32 p = i - 1u;` | UBSan: index 16 out of bounds for |

By cause: 6 shift exponents too large for a 64-bit value (a mutated shift count at n = 15 or an unsigned wrap), 28 array indices out of bounds (the mutants read or write outside the 15/16/17/24/26-element arrays or the 16 x 17 table, or index with an unsigned wrap to 4294967295), 1 stack buffer overflow. None is a signal or a limit: each aborted with a sanitizer message.

**Step-limited mutants** (7; non-termination not proven). Each hit the time limit in the first pass and was rerun alone with a trip counter on every loop (limit 3000000 iterations per loop); all tripped it:

| mutant | source line | main run (40 or 60 s limit) | rerun with a loop trip counter |
| --- | --- | --- | --- |
| L44_70_x | 44 `for (u32 k = 1u; k + r <= n; ++k) t->f[r][k] = k * t->f[r - ` | timeout | tripped the 3000000-iteration trip limit (step-limited, non-termination not proven) |
| L98_10_0u | 98 `u32 k = 1u;` | timeout | tripped the 3000000-iteration trip limit (step-limited, non-termination not proven) |
| L99_26_x | 99 `for (u32 i = 1u; i < n; ++i) {` | timeout | tripped the 3000000-iteration trip limit (step-limited, non-termination not proven) |
| L102_25_x | 102 `const u64 w = t.f[n - 1u - i][opened(c, k)];` | timeout | tripped the 3000000-iteration trip limit (step-limited, non-termination not proven) |
| L102_30_x | 102 `const u64 w = t.f[n - 1u - i][opened(c, k)];` | timeout | tripped the 3000000-iteration trip limit (step-limited, non-termination not proven) |
| L104_6_x | 104 `rank -= w;` | timeout | tripped the 3000000-iteration trip limit (step-limited, non-termination not proven) |
| L107_5_x | 107 `k = opened(c, k);` | timeout | tripped the 3000000-iteration trip limit (step-limited, non-termination not proven) |

**Survivors (34).** All 34 survived again when each was rerun alone (second serial pass, results kept in a separate file), and each is equivalent to the original on every call the contract allows:

| group | mutants | argument |
| --- | --- | --- |
| array size | `kNoDigits` 15 or 17 (line 14), the table column count `kNoDigits + 2` (line 36), `prev` and `cur` of 25 or 27 values (lines 57, 58) | The arrays need only the indices actually used: digits 0..14, table rows 0..14 and columns 0..15 (r + k at most 15), and row n - 1 of the triangle has 25 values for n = 25, so a smaller (exact) or larger array gives the same results. A smaller one would be an out-of-bounds abort (see the abnormal ends: sizes 15 and 16 for the table and 24 for the triangle abort). |
| operator on an unsigned value | `!=` to `>` against 0 (lines 19, 25), `==` to `<=` against 0 (lines 24, 53, 89), `!=` to `>` for the rank in n = 0 (line 90), `>` to `>=` in a maximum (lines 28, 123), `==` to `<=` where the earlier test excluded the smaller case (line 131), `r < n` to `r <= n` in the fill (line 43) | On unsigned values `x != 0` and `x > 0` are the same; `i <= 0` and `i == 0` are the same; `v >= top` instead of `v > top` as the condition of `top = v` only repeats an assignment of equal values; at line 131 `j < p` is tested first, so `j <= p` can only be true for `j == p`; the extra row r = n of the fill has no cell (the loop needs k + n <= n with k at least 1). |
| table cells never read | the zeroing loop (line 40 loop start and step, line 41 operators and constants), the base row (lines 42, 44 `=` to `+=`, start of the column loop at 0 or 1) | Cells with r + k above n and column 0 are never read (every read has 1 <= k and r + k <= n, see the bounds proof). `+=` into a table that was just zeroed gives the same value. Uninitialised reads are not reported by ASan or UBSan; MemorySanitizer was not run. |
| a_0 = 0 steps | rank loop from 0 (line 78), unrank loop from 0 (line 99), `top` loop from 1 (line 121), assembly loop from 1 (line 130), `top` loop to n inclusive (line 121) | a_0 is 0 for every valid mask, so the extra step adds nothing to the rank (no smaller digit than 0), takes the digit 0 in unrank (the rank is below B_n, so digit 0 is chosen and the mask stays 0), skipping the leading zero digit of the assembly leaves the number unchanged, and the extra `top` entry (or the one skipped) is never read for a position of 1 or more. The loop to n reads d[n], inside the 16-element array and only after the last `top` value was stored. |

**Hand mutants** (81, each in one class): 65 killed by an assertion, 6 killed by a UBSan abort (an index of 26 in the 26-value triangle when the early TooLarge is removed, shift exponent 64 at n = 15 for the size limit 16 in rank and in next, for the shift by 4(n + 1) and for the mask of the shift count, and the wrapped exponent for the shift by 4(n - 1)), 10 survived. By category: boundary and TooLarge (n above 25 mutated to 24, 25, 26, check after the rows, the extra Aitken row, reading the row after, the first cell of a row), kMaxN (>= 15, > 16 in the three functions), check order (7: null after size, mask before size, rank before size), writes on failure (9), RankTooLarge boundary (> and n = 0), high-bit test (removed, tested only for n below 15, only bit 4n, only the next nibble, shifted by 4(n + 1), 4(n - 1)), digit reading (position, mask 7), a_0 and digit limit (removed, plus 2, no plus, 15 only), `top` update, completion table (bounds, base row, recurrence, new-block rule), rank and unrank starts, `next` (carry at a_0, carry skipping position 1, strict carry, carry plus one, increment 2, tail not zeroed, tail 1, assembly shift, top inclusive, wrong NoNext), result codes. The top-digit edge of `next` (the carry position, the clearing of the tail and the digit E at n = 15) and the n = 25 and n = 26 steps of the count are each covered by killed hand mutants. The 10 hand survivors split exactly as follows. **Value-equivalent, 5** (same result for every call the contract allows): `count_n1_skip` (`n <= 1u` in count: B_1 = 1 is the value the loop gives), `fill_row_bound` (`k + r <= n + 1`: the extra cells are never read), `fill_noinit` (zero-init removed: cells never read; MSan not run), `opened_ge` (`c >= k` in `opened`: c is never above k), `rank_loop_from0` (a_0 = 0, so the extra step adds nothing). **Cost-only, 5** (`cost_rank_fill15`, `cost_unrank_fill15`, `cost_rank_check_after_fill`, `cost_next_repeat`, `cost_count_repeat`): the results are identical to the original, so no assertion can kill them; they are a separate class and are judged by time, below.

**Cost mutants** (own class: same results, more work; no timing is asserted in the suite). Wall time of one build, link and sanitized run in the mutant harness, against 13.1 to 13.3 s for the unmodified library in the same harness (three runs): `cost_next_repeat` (3000 extra steps in `next`) 39.7 s, three times the baseline; `cost_rank_check_after_fill` (validity check after the table fill) 20.0 s, +52 percent. Both are measurable cost regressions that a time check shows. `cost_rank_fill15` 14.1 s and `cost_unrank_fill15` 14.0 s (table of the n = 15 size always; at most about 7 percent over the baseline, within what one run can tell) and `cost_count_repeat` 13.2 s (count is called only a few hundred times by the suite) show no measurable cost regression: they are classed as cost mutants with no measurable effect, not as regressions and not as value-equivalent survivors of the 34. The suite cannot see any of the five by assertion, by design: cost is not asserted.

Not run: CI, MSVC, Clang, Windows, Android, MemorySanitizer, a 32-bit build, an exhaustive run for n = 13, 14, 15 (27644437, 190899322 and 1382958545 words), timing assertions, a concurrent mutant run.

`python3 tools/check_docs.py` passes.

md5 (this commit): `core/setpart/setpart.cpp` eab4c38053ea2d97a7483e8e53821b7e, `tests/setpart/setpart_tests.cpp` 2f3f5eeda6e8e8b091686445b91204b6, `tools/setpart_ref.py` 812c4b81fbd99b55790b78560ef2582c.
