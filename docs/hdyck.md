# hdyck: ranking of the height-bounded Dyck words

Code: `core/hdyck/hdyck.cpp` (contract in `core/hdyck/hdyck.h`, untouched). Tests: `tests/hdyck/hdyck_tests.cpp`. Reference: `tools/hdyck_ref.py`. Evidence label: unit tests only. All runs below are local (g++ -O1 with AddressSanitizer and UndefinedBehaviorSanitizer, one core), not CI.

## Layout and order

A word of n pairs has 2n characters. The character '(' is a 0 bit and ')' is a 1 bit, the same layout as core/dyck. Bit 2n - 1 is the first character and bit 0 is the last. A word is valid when no prefix has more ')' than '(', the total height ends at 0, and no prefix height is above h. Ranks follow the numeric order of the masks, the first character dominating. The header examples pin it, for n 4 and h 2 the eight masks in rank order are 0x2B, 0x2D, 0x33, 0x35, 0x4B, 0x4D, 0x53, 0x55.

## Method

- One per-call table `u64 w[65][33]`. w[l][y] is the number of ways to finish l characters from height y to height 0 without leaving [0, h]. Rows 0 to 2n, columns 0 to h. w[0][0] = 1, w[0][y] = 0 for y above 0, and w[l][y] = w[l-1][y-1] (if y is at least 1) + w[l-1][y+1] (only if y + 1 is at most h).
- count = w[2n][0].
- rank: walk the characters from the first. At each ')' add w[i-1][y+1] (the words that put '(' there) when y + 1 is at most h.
- unrank: the greedy walk with the same table.
- next: the rightmost '(' whose prefix height is at least 1 becomes ')', then the tail is the smallest one allowed: an up step while y + 1 is at most h and at most the number of characters left. None gives NoNext.
- Check order is the header order. Nothing is written to `*out` on a failure. Zero-count pairs (h = 0 with n at least 1) give BadMask for every mask, not NoNext.

## Table bound, no wrap, no shift by 64

- Every entry counts paths of at most 64 steps that end at height 0, so it is at most C(64, 32) = 1832624140942590534. The largest entry for h = 32 and l at most 64 is 272133314509883568. Nothing wraps.
- The table is read only inside the filled area (rows up to 2n, columns up to h), and w[l][y + 1] is indexed only when y + 1 is at most h and at most 32, so column 33 is never touched.
- Bits at 2n or above are checked only when n is below 32, so no shift by 64 happens. Tests cover (32, 32), (32, 31), (31, 32) and n = 32 with the top bits set. The pair (31, 32) has h at or above n.

## Reference and what is shared

`tools/hdyck_ref.py` counts by the reflection principle, ranks and unranks with closed-form walks, and has no successor rule (next is unrank(rank + 1)). It uses Python integers and has a brute-force self check. Shared with the library: the lexicographic block counting idea. The in-test tables share the path recurrence with the library, so the independent count evidence is the reference digest. The digests (FNV-1a style over whole 64-bit values) were computed once, by the reference, and pasted into the tests. They were not changed afterwards.

## Extents

Counts are exact and come from the code.

- A: all 1,089 pairs (n 0 to 32, h 0 to 32). 1,057 positive, 32 zero (h = 0, n at least 1). 498 distinct counts. 96 pairs with count 1 (33 with n = 0, 32 with h = 1 and n at least 1, 31 with n = 1 and h from 2 to 32). The maximum C_32 = 55534064877048198.
- U: n 0 to 9, h 0 to 32, every mask below 2^(2n + 1): 23,068,650 cases. 321 positive pairs, 200,957 valid words. Exclusive classes by group (high bit set, negative prefix, wrong final height, height above h, valid): n 0 to 6: 180,213 / 138,138 / 35,574 / 583 / 5,918. n 7 to 8: 2,703,360 / 2,165,394 / 476,619 / 6,916 / 54,431. n 9: 8,650,752 / 7,046,292 / 1,444,014 / 19,838 / 140,608.
- B: n at least 10 and 1 <= count <= 300,000: 126 pairs, 9,058,504 words walked by an independent oracle. Groups: n 10 to 11 (64 pairs, 2,149,604 words), n 12 (32 pairs, 5,851,524), n 13 to 32 (30 pairs, 1,057,376). Round trips: 141,720.
- C: n at least 10 and count above 300,000: 610 pairs, 16 ranks each, 9,760 ranks.
- D: 12 pairs (32,32), (32,31), (32,24), (32,20), (32,16), (32,14), (32,12), (32,10), (31,31), (31,16), (30,15), (29,15), 20,000 ranks each, 240,000.
- E: every carry case. 128,216 cells (n, h, p, y) where p is the carry position and y the prefix height. 10,416 cells have the smallest prefix equal to the largest prefix, so 246,016 distinct cases (two per cell, minus one for each such cell: the duplicate is removed by counting that cell once). Expected next masks are built in the test from the carry description, with rank(next) = rank(mask) + 1. h = 1 has 0 cells, h = 2 has 496 cells (961 cases), and the top position 2n - 1 has 0 cells. Tail binding is tallied per case as three "has any step of this kind" flags, not exclusive classes, so one case can be in several columns and the columns do not sum to the case count. A step is h-only when the height cap forces the down step while the length would allow an up step, length-only when the length forces it while the cap would allow an up step, and both when both limits force it. Per h group, cases / has an h-only step / has a length-only step / has a both step: h 1 to 13: 58,942 / 37,284 / 58,942 / 40,742. h 14 to 19: 54,032 / 19,317 / 54,032 / 22,072. h 20 to 24: 50,050 / 8,535 / 50,050 / 10,510. h 25 to 29: 51,750 / 2,260 / 51,750 / 3,410. h 30 to 32: 31,242 / 29 / 31,242 / 146. Every one of the 246,016 cases has a length-only step (the test asserts it), so the number of cases with no binding step is 0. Exclusive per-case classes are not tallied. First and last word of every pair and NoNext at every pair are in F.
- F: errors and null outputs, sentinels, n = 0, h = 0, h = 1, h = 2, h at or above n, bit 2n, first, last and one before last of every positive pair, NoNext at every pair, RankTooLarge at count, 2^64 - 1 and count + 1, all header examples.

## Local run (g++ -O1, ASan and UBSan, serial)

25 test cases, 4,131 assertions, all passed, about 13 s in total. The slowest cases: extent D (32,32) to (32,20) 2.1 s, extent B n 12 1.6 s, extent D (31,31) to (29,15) 1.5 s. The limits are 60 s total and 15 s per case. No extent was cut.

## Mutation report

Harness: single-site mechanical edits of the code part of `hdyck.cpp` (operators, constants, result codes, statement removal), 346 mutants, and 54 handwritten mutants (mask checks, h comparison, height test in next, the y + 1 table index, the 2n = 64 high-bit check, the h = 0 and h = 1 paths, tail fill, write on failure, and two cost variants). Whole suite per mutant, serial, one core. Each mutant is in one class:

- Mechanical: 27 do not compile, 57 crash under the sanitizers or abort a test run, 247 killed by a failed check, 0 step-limited, 15 survived.
- Handwritten: 3 crashed, 42 killed, 9 survived (7 equivalent, 2 cost variants).

All 24 survivors were rerun solo on the whole suite and survived again.

Equivalence arguments:

- `== 0` or `!= 0` replaced by `<= 0` or `> 0` on unsigned values (8 mechanical survivors) are the same predicate.
- The rank loop skipping the last character: it is always ')' and adds w[0][y] with y above 0, which is 0.
- The next scan skipping the last character: it is never a carry.
- Copying the carry bit: it is 0. The shifted copy that misses bit 2n - 1 (always 0 in a valid word) and bit cand - 1 (the carry bit, 0).
- `y += ycand - 1`: y is 0 after the scan.
- Two comparisons in the tail fill: parity makes y = i - 1 and y + 1 = i unreachable.
- Handwritten: dropping the n at most 32 guard on the mask check, dropping the negative-prefix check and loosening the final height to at most 1 (a first ')' is rejected anyway, the final height is even, and an unsigned wrap or a later '(' at height h catches the rest). The h = 1 count shortcut gives 1 for every n, which is the real value. The next fill with `y + 1 <= i` is the parity case. The `cand <= 1` NoNext test: a candidate at index 0 would be the first character, always '(' at height 0, so never a candidate. `*out = 0` in rank after mask_ok: the last failure is behind it and rank then overwrites it.

Cost variants (own class, not counted as killed or equivalent): filling the whole 65 x 33 table in the table builder, and building a second table in next. Neither changes any result, and the tests have no timing assertion, so both survive. Paired back-to-back timing of extent D (two rounds): baseline 4.25 s and 4.33 s, full table 6.21 s and 6.23 s (about 46 percent more), second table in next 5.61 s and 5.63 s (about 31 percent more). The variants are separable from the baseline.

## Frozen files (md5)

- core/hdyck/hdyck.cpp eefc8f5d447e57e8e4b1af87842198bc
- tests/hdyck/hdyck_tests.cpp a2d565e8e1d57c28d6b21fa160125fef
- tools/hdyck_ref.py dd09b5026c6ad39261fdd281bc594905

## Not run

CI (13 checks), MSVC, Clang, Windows, Android, a release-mode (-O2) local run, and non-sanitized timings. The mutation harness script is not committed.
