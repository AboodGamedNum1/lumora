# motzkin: ranking of Motzkin words

Code: `core/motzkin/motzkin.cpp` (contract in `core/motzkin/motzkin.h`). Tests: `tests/motzkin/motzkin_tests.cpp`. Reference: `tools/motzkin_ref.py`. Evidence label: unit tests only (local, gcc 11.4.0 with `-O1` and ASan + UBSan; no CI result is claimed here).

## Rule

- A word of n characters (n at most 32) over U (up), F (flat), D (down) with height never below 0 and final height 0 is a u64 mask, two bits per character: U is 0b00, F is 0b01, D is 0b10, the first character in the most significant used pair. The words are ranked in lexicographic order U < F < D, which is the numeric order of the masks, ranks 0 to M_n - 1 with no gaps.
- `motzkin_count` gives M_n. `motzkin_rank` gives the rank of a valid mask. `motzkin_unrank` gives the word of a rank below M_n. `motzkin_next` gives the word with the next rank, `NoNext` for the last word.
- Check order for every function: null `out` (NullArgument), then n above 32 (BadArgument), then, for the mask functions, an invalid mask (BadMask), then, for unrank, a rank of M_n or more (RankTooLarge). Nothing is written to `*out` on a failure. n = 0 is valid (the empty word, mask 0, M_0 = 1).
- A mask is valid for n when it has no bit at position 2n or above (for n = 32 there is no such bit and nothing is shifted by 64), no pair 0b11, no prefix height below 0 and final height 0.
- Pure integer. No heap, recursion, mutable statics, 128-bit types, builtins, intrinsics or static tables. One local array of 33 x 33 u64 (8712 bytes) holds the counts of one call.

## Method

- W(r, h) is the number of ways to finish with r characters left from height h and end at height 0: W(0, 0) = 1 and W(r, h) = W(r-1, h+1) + W(r-1, h) + W(r-1, h-1), with W = 0 for a height above r - 1 (it cannot come back) or below 0. M_n = W(n, 0).
- A call fills only the cells it can reach. After n - r characters the height is at most n - r, and to finish it is at most r, so row r needs h from 0 to min(r, n - r) (the function `hmax`). A lookup outside these cells is 0. The largest cell is M_32 = 13933569346707, so no sum comes near 2^64. The fill is at most about 17 x 33 cells with three terms each.
- Validity is checked before any table is filled, so an invalid mask never fills a table (the cost mutant `rank` with the check after the fill is slower, see the mutation section).
- `motzkin_rank`: walk the characters from the front with the current height h and rem characters left after the current one. A U adds nothing. An F skips the words that have U here: add W(rem, h+1). A D skips those with U and those with F: add W(rem, h+1) + W(rem, h), then lower h.
- `motzkin_unrank`: at each position take U if the rank is below W(rem, h+1) (cost of the U block), else subtract it and take F if the rank is below W(rem, h), else subtract and take D. The up-front test rank < M_n makes the walk always land on a word.
- `motzkin_next` uses no table. Going from the last character to the first with the height before each character, find the rightmost character that can be raised (U to F, F to D, or U to D) so that the rest can still end at height 0: after raising to F the rest must descend `before` in `left` steps, after raising to D it must descend `before - 1`. The characters after it become the smallest completion: U while a U still lets the word end at 0 (h + 1 <= k - 1 with k characters left), else F while h <= k - 1, else D. No character is raised in the last word, so `NoNext` follows.
- Step bounds: rank, unrank and the validity check are O(n); the fill is O(n^2) with n at most 32; `motzkin_next` is O(n) (one backward pass and one forward pass).

## Proofs

- Counting by first character: words that start with U from height h number W(rem, h+1); with F, W(rem, h); with D, W(rem, h-1). In lexicographic order the words with a smaller first character come first, hence the rank and unrank walks. An F skips only the U block, a D skips the U block and the F block (this is the correction made at the plan stage).
- Why `next` is the next word. Every word after the given one differs from it first at some position p, where its character is larger. The next word is the smallest of these, so p is as far right as possible and the character at p is the smallest larger one, and the tail is the smallest valid completion. A larger character at p is valid exactly when the rest can end at 0. The greedy tail (U if possible, else F if possible, else D) is the smallest completion because each choice is the smallest character that leaves a feasible rest.
- For a valid word `before <= left` fails for U only in the equal case, which cannot happen (a U at height `before` leaves height `before + 1` to descend in `left` steps, so `left >= before + 1`). This is why several comparison mutants in the survivor list are equivalent.

## Tests

Expected values come from the header examples, from FNV-1a 64-bit digests made by `tools/motzkin_ref.py` (Python standard library only, no code shared with the library), and from test-only oracles of a different method.

**What the reference and the library share.** Both use the same idea for rank and unrank: count the words with a smaller character at each position and walk (so a mistake in that idea, as opposed to its code, would need the independent checks below to show). They differ in how the counts are made and in the list of words:
- Counts in the reference: (1) the closed form W(r, h) = sum over d of C(r, 2d + h) (C(2d + h, d) - C(2d + h, d - 1)) (ballot paths by the reflection principle with the flat steps placed among r positions); the table used for the reference rank and unrank is this closed form; (2) the three-term recurrence (n + 2) M_n = (2n + 1) M_(n-1) + (3n - 3) M_(n-2); (3) the sum over k of C(n, 2k) Cat(k); and in `check` only, the step recurrence of the library, compared with the closed form for every cell. The library uses the step recurrence and nothing else.
- Words in the reference: for n up to 16 a depth-first enumeration in lexicographic order (not derived from any count) is the list; `check` compares rank, unrank and the list position of every word. For n above 16 the reference rank and unrank with the closed form give the digests, and `check` tests round trips and monotonic order on samples.
- Oracles in the test: validity by a height loop; for n up to 16 a depth-first enumeration with an explicit stack (a third method for the list, independent of both the library and the reference); the three-term formula and the Catalan sum for M_n (u64 exact); and the lexicographic checks rank(unrank(r)) = r, next(unrank(r)) = unrank(r + 1), unrank(r) < unrank(r + 1) and the NoNext at the last rank.

Extents (the digests, totals and per-n tables are constants in the test, produced by `python3 tools/motzkin_ref.py emit`):

| set | what | size | digest |
| --- | --- | --- | --- |
| G1 | all header examples (counts, ranks, unranks, nexts, BadMask, RankTooLarge, NoNext, n = 0) | about 70 calls | none (direct values) |
| G2 | M_n for n = 0..32 against the constants, the three-term formula and the Catalan sum; n above 32 and null | 33 + 8 | none |
| G3 | check order for all three functions (null before n before mask before rank), `*out` untouched with guard cells on both sides | about 100 | none |
| G4 | every word for n = 0..16 in lexicographic order, each: unrank(i) = word, rank(word) = i, next(previous) = word, strictly increasing, NoNext at the end | 1344379 words (3 calls each), M_n per n asserted | `0xB4CA3E20388D901B` |
| G5 | every 2n-bit mask for n = 0..10 (1398101 masks, 3562 valid = sum of M_n); valid ones by rank, unrank and next, invalid ones BadMask from rank and next | 1398101 masks | `0x03B96E46904487E2` |
| G6 | n = 17..32: boundary ranks (0..3, M-4..M-1, every power of ten p with p - 1, p, p + 1 below M; 572 ranks in all) and 20000 seeded ranks per n (`sm(0x2000000 n + i) mod M_n`, 320000 in all): unrank, rank back, next equals unrank(r + 1) or NoNext at M - 1, mask below next mask, both valid by the height loop | 320572 ranks | `0x1F9B9BE0336EE2E2` |
| G7 | 40-step walks of `next` from the first 100 seeded ranks of each n = 17..32, each step against the digest of the reference's unrank(r + j) | 64000 steps | `0x30F26FF05B8A6E7D` |
| G7b | every n = 1..32: the last word that starts with each prefix of length 1 to 3 (largest completion by the plain feasibility rule) and its next, against unrank(rank + 1), rank(next) = rank + 1, valid, and above the word; the last word that starts with U has the first word that starts with F as its next (n >= 2); n = 32: U, D and thirty F (rank 9073807670315) | all valid prefixes, 32 values of n | none |
| G9 | n = 32: the first 100000 words (ranks 0..99999) and the last 100000 words (ranks M-100000..M-1) as next chains: rank strictly increasing, rank(word_i) = start + i, next(word) above the word, NoNext at M - 1 | 200000 words | `0xC4869A5B67611DD0` (first), `0x2FF47B14ED7C33A4` (last) |
| G8 | edited and random masks, seven classes, see below | 12.0 million attempts | per class |
| G9b | 3000 seeded ranks per n = 0..32 below M_n - 1: unrank(r) < unrank(r + 1), rank round trips and next = unrank(r + 1) | about 99000 | none |

The seeded draws use splitmix at fixed stream positions; the test and the reference both write the generators out in full.

### G8: invalid-mask classes, attempted versus distinct

Each class is made from valid words (the word of rank `sm(base + i) mod M` for i below 2000, base per class and n) or at random. For every attempted mask the height oracle decides: an edit that stays valid is counted as valid and checked as a valid word (rank Ok, unrank gives the mask back, next is Ok or NoNext at the last word); an invalid mask must give BadMask from `motzkin_rank` and `motzkin_next` with `*out` untouched. A distinct count is a set size of the invalid masks of one class at one n (the masks are sorted and made unique in the test). Attempts and distinct counts are reported separately; the per-n counts are constants in the test and are asserted exactly, together with the digest of the attempted sequence of each class.

- flip: flip each of the 2n bits of a word (2000 words, 2n flips each). A single flip never gives a valid mask: it either makes the pair 0b11 or changes one character into another, and U, F, D change the height by +1, 0, -1, so the final height moves by 1 or 2 and is no longer 0. The valid count is also measured (0).
- pair: set both bits of each of the n pairs of a word (0b11).
- high: for n up to 31, four edits per word: bit 2n, bit 63, a seeded bit from 2n to 63, and a seeded nonzero value shifted to 2n and above. No shift by 64 occurs; n = 32 has no such class (0 attempts).
- negp (negative prefix): the reversed word for each of 2000 words of length n (the reversal is usually a dip below 0; for n = 1 and small n it is often valid again, those are the valid edits counted below) and, for n at least 2, D + word of length n - 2 + U (starts with D).
- fh1: a U inserted at each of the n positions of a word of length n - 1 (final height 1).
- fh2: two U characters inserted into a word of length n - 2 (final height 2; n at least 2). The first at each of the n - 1 positions, the second at a seeded position.
- rand: 200000 seeded 64-bit masks per n (`sm(0x5000000000 + 1000000 n + i)`).

Per class and per n, attempts / valid edits / distinct invalid masks / repeats of an already counted invalid mask (attempts - valid - distinct):

| n | flip | pair | high | negp | fh1 | fh2 | rand |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 4000 / 0 / 2 / 3998 | 2000 / 0 / 1 / 1999 | 8000 / 0 / 2062 / 5938 | 2000 / 2000 / 0 / 0 | 2000 / 0 / 1 / 1999 | 0 / 0 / 0 / 0 | 200000 / 0 / 200000 / 0 |
| 2 | 8000 / 0 / 8 / 7992 | 4000 / 0 / 4 / 3996 | 8000 / 0 / 2120 / 5880 | 4000 / 1040 / 1 / 2959 | 4000 / 0 / 2 / 3998 | 2000 / 0 / 1 / 1999 | 200000 / 0 / 200000 / 0 |
| 3 | 12000 / 0 / 22 / 11978 | 6000 / 0 / 12 / 5988 | 8000 / 0 / 2232 / 5768 | 4000 / 476 / 3 / 3521 | 6000 / 0 / 5 / 5995 | 4000 / 0 / 3 / 3997 | 200000 / 0 / 200000 / 0 |
| 4 | 16000 / 0 / 63 / 15937 | 8000 / 0 / 36 / 7964 | 8000 / 0 / 2493 / 5507 | 4000 / 227 / 8 / 3765 | 8000 / 0 / 12 / 7988 | 6000 / 0 / 9 / 5991 | 200000 / 0 / 200000 / 0 |
| 5 | 20000 / 0 / 172 / 19828 | 10000 / 0 / 105 / 9895 | 8000 / 0 / 2954 / 5046 | 4000 / 93 / 20 / 3887 | 10000 / 0 / 30 / 9970 | 8000 / 0 / 25 / 7975 | 200000 / 0 / 200000 / 0 |
| 6 | 24000 / 0 / 479 / 23521 | 12000 / 0 / 306 / 11694 | 8000 / 0 / 3445 / 4555 | 4000 / 48 / 51 / 3901 | 12000 / 0 / 76 / 11924 | 10000 / 0 / 69 / 9931 | 200000 / 0 / 200000 / 0 |
| 7 | 28000 / 0 / 1324 / 26676 | 14000 / 0 / 889 / 13111 | 8000 / 0 / 3905 / 4095 | 4000 / 12 / 131 / 3857 | 14000 / 0 / 196 / 13804 | 12000 / 0 / 189 / 11811 | 200000 / 0 / 200000 / 0 |
| 8 | 32000 / 0 / 3682 / 28318 | 16000 / 0 / 2568 / 13432 | 8000 / 0 / 4431 / 3569 | 4000 / 5 / 340 / 3655 | 16000 / 0 / 512 / 15488 | 14000 / 0 / 518 / 13482 | 200000 / 0 / 200000 / 0 |
| 9 | 36000 / 0 / 9580 / 26420 | 18000 / 0 / 6777 / 11223 | 8000 / 0 / 5362 / 2638 | 4000 / 1 / 827 / 3172 | 18000 / 0 / 1353 / 16647 | 16000 / 0 / 1414 / 14586 | 200000 / 0 / 200000 / 0 |
| 10 | 40000 / 0 / 19471 / 20529 | 20000 / 0 / 12880 / 7120 | 8000 / 0 / 6466 / 1534 | 4000 / 2 / 1544 / 2454 | 20000 / 0 / 3423 / 16577 | 18000 / 0 / 3567 / 14433 | 200000 / 0 / 200000 / 0 |
| 11 | 44000 / 0 / 31084 / 12916 | 22000 / 0 / 18414 / 3586 | 8000 / 0 / 7238 / 762 | 4000 / 1 / 2376 / 1623 | 22000 / 0 / 7228 / 14772 | 20000 / 0 / 7505 / 12495 | 200000 / 0 / 200000 / 0 |
| 12 | 48000 / 0 / 41527 / 6473 | 24000 / 0 / 22596 / 1404 | 8000 / 0 / 7663 / 337 | 4000 / 0 / 3123 / 877 | 24000 / 0 / 11878 / 12122 | 22000 / 0 / 12571 / 9429 | 200000 / 0 / 200000 / 0 |
| 13 | 52000 / 0 / 48924 / 3076 | 26000 / 0 / 25337 / 663 | 8000 / 0 / 7789 / 211 | 4000 / 0 / 3648 / 352 | 26000 / 0 / 15635 / 10365 | 24000 / 0 / 17538 / 6462 | 200000 / 0 / 200000 / 0 |
| 14 | 56000 / 0 / 54561 / 1439 | 28000 / 0 / 27706 / 294 | 8000 / 0 / 7855 / 145 | 4000 / 0 / 3863 / 137 | 28000 / 0 / 18538 / 9462 | 26000 / 0 / 21171 / 4829 | 200000 / 0 / 200000 / 0 |
| 15 | 60000 / 0 / 59477 / 523 | 30000 / 0 / 29925 / 75 | 8000 / 0 / 7866 / 134 | 4000 / 0 / 3943 / 57 | 30000 / 0 / 20606 / 9394 | 28000 / 0 / 23998 / 4002 | 200000 / 0 / 200000 / 0 |
| 16 | 64000 / 0 / 63716 / 284 | 32000 / 0 / 31952 / 48 | 8000 / 0 / 7855 / 145 | 4000 / 0 / 3981 / 19 | 32000 / 0 / 22340 / 9660 | 30000 / 0 / 26275 / 3725 | 200000 / 0 / 200000 / 0 |
| 17 | 68000 / 0 / 67882 / 118 | 34000 / 0 / 33966 / 34 | 8000 / 0 / 7865 / 135 | 4000 / 0 / 3986 / 14 | 34000 / 0 / 23676 / 10324 | 32000 / 0 / 28393 / 3607 | 200000 / 0 / 200000 / 0 |
| 18 | 72000 / 0 / 71942 / 58 | 36000 / 0 / 35982 / 18 | 8000 / 0 / 7845 / 155 | 4000 / 0 / 3998 / 2 | 36000 / 0 / 25148 / 10852 | 34000 / 0 / 30398 / 3602 | 200000 / 0 / 200000 / 0 |
| 19 | 76000 / 0 / 75990 / 10 | 38000 / 0 / 38000 / 0 | 8000 / 0 / 7845 / 155 | 4000 / 0 / 3998 / 2 | 38000 / 0 / 26447 / 11553 | 36000 / 0 / 32224 / 3776 | 200000 / 0 / 200000 / 0 |
| 20 | 80000 / 0 / 79992 / 8 | 40000 / 0 / 40000 / 0 | 8000 / 0 / 7820 / 180 | 4000 / 0 / 4000 / 0 | 40000 / 0 / 27838 / 12162 | 38000 / 0 / 34284 / 3716 | 200000 / 0 / 200000 / 0 |
| 21 | 84000 / 0 / 83998 / 2 | 42000 / 0 / 42000 / 0 | 8000 / 0 / 7843 / 157 | 4000 / 0 / 4000 / 0 | 42000 / 0 / 29165 / 12835 | 40000 / 0 / 36242 / 3758 | 200000 / 0 / 200000 / 0 |
| 22 | 88000 / 0 / 88000 / 0 | 44000 / 0 / 44000 / 0 | 8000 / 0 / 7800 / 200 | 4000 / 0 / 4000 / 0 | 44000 / 0 / 30478 / 13522 | 42000 / 0 / 38022 / 3978 | 200000 / 0 / 200000 / 0 |
| 23 | 92000 / 0 / 92000 / 0 | 46000 / 0 / 46000 / 0 | 8000 / 0 / 7791 / 209 | 4000 / 0 / 4000 / 0 | 46000 / 0 / 31768 / 14232 | 44000 / 0 / 40037 / 3963 | 200000 / 0 / 200000 / 0 |
| 24 | 96000 / 0 / 96000 / 0 | 48000 / 0 / 48000 / 0 | 8000 / 0 / 7735 / 265 | 4000 / 0 / 4000 / 0 | 48000 / 0 / 33191 / 14809 | 46000 / 0 / 41922 / 4078 | 200000 / 0 / 200000 / 0 |
| 25 | 100000 / 0 / 100000 / 0 | 50000 / 0 / 50000 / 0 | 8000 / 0 / 7713 / 287 | 4000 / 0 / 4000 / 0 | 50000 / 0 / 34504 / 15496 | 48000 / 0 / 43930 / 4070 | 200000 / 0 / 200000 / 0 |
| 26 | 104000 / 0 / 104000 / 0 | 52000 / 0 / 52000 / 0 | 8000 / 0 / 7666 / 334 | 4000 / 0 / 4000 / 0 | 52000 / 0 / 35851 / 16149 | 50000 / 0 / 45821 / 4179 | 200000 / 0 / 200000 / 0 |
| 27 | 108000 / 0 / 108000 / 0 | 54000 / 0 / 54000 / 0 | 8000 / 0 / 7608 / 392 | 4000 / 0 / 4000 / 0 | 54000 / 0 / 37158 / 16842 | 52000 / 0 / 47816 / 4184 | 200000 / 0 / 200000 / 0 |
| 28 | 112000 / 0 / 112000 / 0 | 56000 / 0 / 56000 / 0 | 8000 / 0 / 7458 / 542 | 4000 / 0 / 4000 / 0 | 56000 / 0 / 38491 / 17509 | 54000 / 0 / 49789 / 4211 | 200000 / 0 / 200000 / 0 |
| 29 | 116000 / 0 / 116000 / 0 | 58000 / 0 / 58000 / 0 | 8000 / 0 / 7247 / 753 | 4000 / 0 / 4000 / 0 | 58000 / 0 / 39806 / 18194 | 56000 / 0 / 51609 / 4391 | 200000 / 0 / 200000 / 0 |
| 30 | 120000 / 0 / 120000 / 0 | 60000 / 0 / 60000 / 0 | 8000 / 0 / 6625 / 1375 | 4000 / 0 / 4000 / 0 | 60000 / 0 / 41147 / 18853 | 58000 / 0 / 53729 / 4271 | 200000 / 0 / 200000 / 0 |
| 31 | 124000 / 0 / 124000 / 0 | 62000 / 0 / 62000 / 0 | 8000 / 0 / 4651 / 3349 | 4000 / 0 / 4000 / 0 | 62000 / 0 / 42559 / 19441 | 60000 / 0 / 55725 / 4275 | 200000 / 0 / 200000 / 0 |
| 32 | 128000 / 0 / 128000 / 0 | 64000 / 0 / 64000 / 0 | 0 / 0 / 0 / 0 | 4000 / 0 / 4000 / 0 | 64000 / 0 / 43865 / 20135 | 62000 / 0 / 57565 / 4435 | 200000 / 0 / 200000 / 0 |
| total | 2112000 / 0 / 1901896 / 210104 | 1056000 / 0 / 963456 / 92544 | 248000 / 0 / 193248 / 54752 | 126000 / 3905 / 87841 / 34254 | 1056000 / 0 / 642927 / 413073 | 992000 / 0 / 802359 / 189641 | 6400000 / 0 / 6400000 / 0 |

- All classes except negp have 0 valid edits. negp has 3905 valid edits (2000 of them at n = 1, where the reversal of F is F, then 1040, 476, 227, 93, 48, 12, 5, 1, 2, 1 for n = 2..11, 0 from n = 12): these are checked as valid words, and are not counted as invalid.
- The random class made no valid mask in 6400000 draws (0 at every n, measured; a random u64 is valid with probability about M_n / 2^64).
- Repeats are made calls too (they are harmless and deterministic) and do not count toward the distinct counts. The 100-mask floor is on distinct counts: every n from 11 to 32 has at least 100 distinct invalid masks in every class that exists there (no high class at n = 32), and the test asserts this from the constants.
- Approved exceptions (small n, where fewer than 100 distinct invalid masks exist): flip and pair for n up to 4; negp, fh1 and fh2 for n up to 6 (no fh2 at n = 1; no negp invalid masks at n = 1); high at n = 32 (does not exist). There the class is covered by the exhaustive G5 (every mask for n up to 10) and the exact small distinct counts are asserted from the table above. Classes at those n can also overlap each other; counts are per class.
- n = 1 and 2 have M_n of 1 and 2; the `words` generator repeats words, which is why the repeats are large at small n.

## Local runtimes

gcc 11.4.0, `-O1`, ASan + UBSan, one core, base 4abfdd3; 16 test cases, 80 assertions, whole binary 5.9 s; every case under 1.4 s (per case, from `-d yes`, one run):
- 1.324 s: G4 every word n = 0..16
- 1.166 s: G6 and G7 sampled ranks (20000 per n) and next walks
- 1.025 s: G8g random masks
- 0.596 s: G8a flips
- 0.371 s: G8f final height 2
- 0.330 s: G8e final height 1
- 0.325 s: G9 n = 32 first and last 100000 chains
- 0.259 s: G9b order invariants
- 0.258 s: G8b pair 0b11
- 0.094 s: G8d negative prefix
- 0.074 s: G8c bits at or above 2n
- 0.032 s: G5 every mask n up to 10
- 0.001 s: G7b last word of each prefix
- 0.000 s: G1, G2, G3

There are no timing assertions. The reference commands, all run: `header` (under 1 s), `check` (about 10 s) and `emit` (about 40 s).

## Review finding: the n = 32 edge of `motzkin_next`

The first head (1d11f8d) computed the kept high part of the word as `(mask >> (sh + 2)) << (sh + 2)`. When the first character of an n = 32 word is the one raised, sh + 2 is 64: a shift by 64, which is undefined behaviour and gave a wrong next word for the last word that starts with U (U, D and thirty F, rank 9073807670315). Neither the sampled nor the exhaustive extents of that head contained this word. It was found in review, not by the tests or the mutants of that head. The fix (second commit) keeps nothing when the shift would be 64 (`keep >= 64`), with no shift by 64. G7b now covers it for every n from 1 to 32, and G9 and G6 were restored to the approved extents. Checked: the previous library with the new tests fails G7b with the sanitizer's shift report (and passes G6 and G9, which do not contain that word).

## Mutation testing

All mutant runs below were made serially (one mutant at a time, one core; nothing else ran at the same time). 289 mechanical source mutants of `motzkin.cpp` were generated (one change each, over the code after the namespace line: comparison and arithmetic operators, `&&` and `||`, increments, shifts and bit operators, integer constants plus or minus 1, the character codes kU, kF, kD swapped, and removal of single statements). 8 do not compile and were not run (`L42_56_x`, `L42_60_x`, `L138_30_x`, `L138_34_x`, `L154_74_x`, `L154_78_x`, `L167_24_x`, `L167_28_x`; type errors), so 281 were run against the whole final test file (limit 40 s each). The whole set was rerun from the start after the test and library edits of the second commit. Names are `L<line>_<column>_<new text>` (line numbers of the committed `motzkin.cpp`).

Source, test and reference files as mutated and as committed (full md5): `core/motzkin/motzkin.cpp` f337dbae2f6aff5393fe2d83638c99d5, `tests/motzkin/motzkin_tests.cpp` 0810c82d12163e35508bea8dbb233cda, `tools/motzkin_ref.py` 65dc67301155b7221b34098673f0c395.

Result classes (each mutant in exactly one): 235 killed by a failed assertion; 27 killed by an abnormal end, each diagnosed from its own run (below); 19 passed the whole suite, each with an equivalence argument below. No timeouts and no mutant that did not finish, so there is no step-limited class. 235 + 27 + 19 = 281.

Mapped to categories (the maintainer's list; the mechanical mutants by the code line they change):

| category | mutants | killed (assertion) | killed (abnormal end) | passed | do not compile |
| --- | --- | --- | --- | --- | --- |
| kMaxN bound (`n > kMaxN`, mechanical) | 4 | 4 | 0 | 0 | 0 |
| null check | 4 | 4 | 0 | 0 | 0 |
| 2n mask and the shift at n = 32 (`char_at`, first test of `valid_mask`) | 21 | 12 | 7 | 0 | 2 |
| pair 0b11 test | 3 | 3 | 0 | 0 | 0 |
| height tests (prefix at least 0, end height 0) | 18 | 17 | 1 | 0 | 0 |
| table base | 5 | 5 | 0 | 0 | 0 |
| recurrence terms (each of the three dropped, shifted or doubled) | 38 | 28 | 5 | 5 | 0 |
| table bounds (array size, `hmax`, fill loops, `ways` guard) | 17 | 8 | 3 | 6 | 0 |
| rank accumulation (U, F, D skipped, double counting) | 28 | 25 | 3 | 0 | 0 |
| unrank choice order and subtraction | 34 | 32 | 2 | 0 | 0 |
| RankTooLarge bound | 1 | 1 | 0 | 0 | 0 |
| next: the raise and the NoNext decision | 58 | 50 | 1 | 5 | 2 |
| next: mask clearing and the smallest completion | 53 | 41 | 5 | 3 | 4 |
| encoding constants kU, kF, kD | 5 | 5 | 0 | 0 | 0 |

The mechanical mutants have none for these categories, so hand-made mutants were added (52, all run against the final suite, all killed: 46 by a failed assertion and 6 by an abnormal end): kMaxN as 31 and as 33 and `n >= kMaxN`, in each of the four functions (12); check order (null after n in each function (4), mask check before the n check in rank and next (2), rank-too-large before the n check in unrank (1)); writes on failure (a write of 0 before the BadArgument return in each function (4), before BadMask in rank and next (2), before RankTooLarge (1), a write before NoNext (1)); result codes (BadArgument returned as BadMask and NullArgument as BadArgument in each function (8), BadMask as BadArgument in rank and next (2), NoNext as BadMask and as Ok (2), RankTooLarge as BadArgument (1)); RankTooLarge bound `>` for `>=` (1); the mask test of `rank` ignoring bit 63 (1); the first test of `valid_mask` as `n <= kMaxN` (a shift by 64 at n = 32) and as `n < 31` (2); a NoNext decision that never raises the first character (1); and 7 on the mask clearing step of `next` (the review finding): no clearing, clearing everything, a masked shift amount, keep threshold 62, keep threshold above 64, keep as sh + 3 and keep as sh. The 6 abnormal ends among the 52 are `kmax33_count`, `kmax33_rank`, `kmax33_unrank`, `kmax33_next`, `valid_shift_n32` and `clear_keep_lt` (shift or index reports from the sanitizer).

Abnormal ends (27, each diagnosed by rerunning its own mutant and reading the first sanitizer report):
- ASan stack-buffer-overflow (8): `L17_13_x`, `L17_16_0u` (array dimensions: table bounds), `L31_68_x`, `L32_34_x` (recurrence index), `L80_22_x`, `L80_26_x` (rank: `left`), `L105_22_x`, `L105_26_x` (unrank: `left`).
- UBSan array index out of bounds (4): `L20_49_x` (`hmax`: table bounds), `L31_76_x`, `L33_15_0u`, `L33_41_2u` (recurrence).
- UBSan shift exponent too large (15): `L42_79_x`, `L42_84_x`, `L42_72_3u`, `L42_82_0u`, `L42_82_2u` (the character shift in `char_at`), `L46_8_x`, `L46_16_x` (the 2n shift in `valid_mask`), `L48_21_x` (validity loop), `L79_21_x` (rank loop), `L136_21_x` (next loop), `L154_20_x`, `L154_23_65u` (mask clearing in next), `L156_27_x`, `L156_33_x`, `L167_50_2u` (smallest completion in next).
No signal other than the sanitizer reports and no limit hit.

Cost-only class (1 mutant, hand-made; the result is always right, the call is slower; not argued as equivalent): in `motzkin_rank` the validity check moved after the table fill (every invalid mask fills the table first). Whole suite 11.5 s against 5.9 s. The suite asserts no time, so it passes; it is a cost question for review.

Each of the 19 survivors also survived alone (the same suite, limit 60 s).

Survivors that are equivalent, with the argument:

- `L17_25_x`, `L17_16_2u`, `L17_28_0u`, `L17_28_2u` (the array dimensions: second dimension 31, first dimension 34, second dimension 32 and 34 instead of 33): row index r is at most 32 (so 33 or more rows) and the column index is at most min(r, n - r) <= 16, so a width of 31 or more is enough and a larger array only adds unused cells. ASan finds no out-of-range access in the run.
- `L20_34_x` (`r <= n - r` in `hmax`): the two branches give the same value at r = n - r.
- `L20_37_x` (`r < n + r` in `hmax`; slower by about 2 s alone, 7.9 s against 6.0 s): for n above 0 it is always true, so `hmax` returns r. The table then also fills cells with h above n - r. Those cells are true counts W(r, h) (the recurrence does not depend on n) and no lookup asks for them, because the height after n - r characters is at most n - r. The guard in `ways` is still 0 for h above r, which is the real zero.
- `L31_27_x` (`&&` to `||` in the fill), `L31_21_x` (`r + 1`), `L31_14_0u` (`h + 0`), `L31_24_0u` (`r - 0`), `L31_34_0u` (`h + 0 <= hmax(n, r - 1)`): the cell W(r-1, h+1) is used when h + 1 <= r - 1 and h + 1 <= hmax(n, r - 1). The second condition implies the first (hmax is at most r - 1), so the first conjunct is redundant and any loosening of it or turning `&&` into `||` gives the second condition alone. For `h + 0 <= hmax(n, r - 1)`: it differs from `h + 1 <=` only at h = hmax(n, r - 1), and h is at most min(r, n - r), which is below hmax(n, r - 1) or equal to r - 1 (then the first conjunct h + 1 <= r - 1 fails); so the cell would be read only where it is not needed.
- `L147_27_x` (`before < left` for raising U to F in `motzkin_next`), `L149_55_x` (`before - 1 < left`), `L149_37_0u` (`before >= 0`), `L149_52_0u` (`before - 0 <= left`): for a valid word, `before + 1 <= left` for a U (see Proofs), so the equal case that `<` would reject does not occur; for F, before <= left, so `before - 1 < left`; and when before is 0 the u32 value of `before - 1` wraps to a huge number that fails `<= left`, so `before >= 1` is redundant.
- `L153_28_1u` (`keep = sh + 1`): the bit above the raised character's low bit then stays, and the raised character is only ever a U (00) or an F (01), whose high bit is 0, so the OR with the new character gives the same word.
- `L154_23_63u` (`keep >= 63`): keep = sh + 2 is even, so 63 never occurs and the test is the same as `keep >= 64`.
- `L165_10_x` and `L165_10_x_2` (the `--h` after picking D in the completion loop removed, and turned into `++h`): at the first D of the completion h equals k, the number of characters still to place; with `--h` removed or turned into `++h` the height h stays at or above k, and the next test needs h + 1 <= k - 2 for U or h <= k - 2 for F, which fail, so every later character is D as before.

## Not run

Other builds than the local gcc 11.4 ASan + UBSan (no plain build, no `-O2`), CI results, MSVC, Clang, Windows, Android, any timing assertion, and a mutant run on shuffled case order. The mutants are mechanical, not hand-picked, except the one cost mutant. G8 uses 2000 base words per n and class (all words for n up to 9 are included many times), not every word. G6 is a sample (20000 seeded ranks per n); G9b is a sample. The reference rank and unrank for n above 16 share the walk with the library (see Tests).
