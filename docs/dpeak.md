# dpeak: ranking of the Dyck words with a fixed number of peaks

Code: `core/dpeak/dpeak.cpp` (contract in `core/dpeak/dpeak.h`, untouched). Tests: `tests/dpeak/dpeak_tests.cpp`. Reference: `tools/dpeak_ref.py`. Evidence label: unit tests only. All runs below are local (g++ -O1 with AddressSanitizer and UndefinedBehaviorSanitizer, one core), not CI.

## Layout and order

A word of n pairs has 2n characters, n at most 20. A peak is a '(' directly followed by ')'. The number of peaks k is at most 20. The character '(' is a 0 bit and ')' is a 1 bit, the same layout as core/dyck. Bit 2n - 1 is the first character and bit 0 is the last. A word is valid when no prefix has more ')' than '(', the final height is 0 and the word has exactly k peaks. Ranks follow the numeric order of the masks, the first character dominating. Zero-count pairs (n = 0 with k at least 1, k = 0 with n at least 1, k above n with n at least 1) give BadMask for every mask, not NoNext.

## Method

- One per-call table `u64 w[41][21][21][2]`. w[r][y][q][f] is the number of ways to write the last r characters from height y so that the word ends at height 0 and has exactly q more peaks, where f is 1 when the previous character is '(' (a ')' then completes a peak) and 0 otherwise.
- count = w[2n][0][k][0].
- rank: walk the characters from the first. At each ')' add the words that took '(' there, w[i-1][y+1][q][1].
- unrank: the greedy walk with the same table.
- next: build the prefix height, peaks and previous-character flag before every position. The carry is the rightmost '(' with prefix height at least 1 whose flip to ')' leaves a tail that can hold the missing peaks (the table entry for the tail is not 0). The tail is refilled with the smallest word that has the missing peaks. None gives NoNext.
- Check order is the header order. Nothing is written to `*out` on a failure.

## Table bound, fill area, no shift by 64

- Every entry counts paths of at most 40 steps that end at height 0, so it is at most C(40, 20) = 137,846,528,820. The largest filled entry (n = 20, no peak constraint, measured in a test) is C_20 = 6,564,120,420. Nothing wraps.
- Only reachable cells are filled: y at most min(r, 2n - r), y with the parity of r, q at most k. Reads stay inside the filled area: w[r-1][y+1] is read only when y + 2 is at most r, w[r-1][y-1] only when y is at least 1 and q is at least f.
- Local arrays: the table is 289,296 bytes and the three prefix arrays of next (hy, hp, hf, 41 entries each) are 492 bytes, 289,788 bytes together, below 300,000.
- Bits at 2n or above are checked with a shift by 2n, which is at most 40. Every shift amount in the code is at most 40, so no shift by 64 happens. No unsigned difference is compared with zero.

## Reference and what is shared

`tools/dpeak_ref.py` counts with a run-based DP (blocks of up-steps and down-steps) and the Narayana closed form, and ranks and unranks by memoised completion counts. It has no successor rule (next is unrank(rank + 1)). It uses Python integers and has a brute-force self check (`selfcheck`, n at most 10, every k). Shared with the library: the lexicographic block counting idea. The in-test reachable-peak-set table shares the character DP idea with the library. The digests in the tests were computed once from the reference and are fixed goldens. No library count, rank, unrank or next is used inside any oracle in the tests.

## Extents

Counts are exact and come from the code.

- A: all 441 pairs (n 0 to 20, k 0 to 20). 211 positive, 230 zero (20 with n = 0 and k at least 1, 20 with k = 0 and n at least 1, 190 with k above n and n at least 1). 90 distinct counts. 40 pairs with count 1. The maximum is 1,551,580,888 at (20, 10) and (20, 11).
- U: n 0 to 9, k 0 to 20, every mask below 2^(2n + 1): 14,680,050 cases. Exclusive classes (high bit set, negative prefix, wrong final height, wrong peak count, valid): 7,340,025 / 5,949,888 / 1,244,859 / 138,360 / 6,918. 46 positive pairs.
- B: n at least 10 and count from 1 to 300,000: 106 pairs, 3,622,412 words walked by an independent oracle. 22 pairs have count 1, 84 have count at least 2 (50 with count at most 10,000, 34 above). Walk groups: n 10 to 12 (33 pairs, 283,594 words), n 13 (13 pairs, 742,900), n 14 to 15 (20 pairs, 979,192), n 16 to 18 (24 pairs, 629,216), n 19 to 20 (16 pairs, 987,510).
- C: 59 pairs with n at least 10 and count above 300,000, 16 ranks each, 944 ranks, 0 rejected.
- D: 12 pairs, 20,000 ranks each (kDChunks = 20), 240,000 ranks.
- E: every carry case, see below.
- F: errors and null outputs, n = 0, k = 0, k = 1, k = n, k above n, bit 2n and above, n = 20 with top bits set, first, last and last-but-one word of every positive pair, NoNext at every pair, zero-count pairs for every function, the header examples.

## What is checked inside B

Policy constants: kNextAllMax = 10,000, kNextStride = 32, kRtStride = 64. In a B walk, next is checked on the successor of every word when the count is at most 10,000, otherwise on every 32nd word, on every word whose carry is in the top 8 characters, and on the last-but-one word. Rank and unrank are checked (round trip) on every 64th word, the first, the last and the last-but-one. The NoNext answer is checked on the last word of all 106 pairs.

B is not checked in full. Exact counts:

- Round trips (rank and unrank each): 56,822 words checked, 3,565,590 unchecked.
- Next on the 3,622,306 successor cases: 227,959 checked, 3,394,347 unchecked. 2,027 of the checked cases are top-8 carries beyond the stride, the count rule and the last-but-one rule.
- Distinct words used by any of next, rank or unrank (including the 106 NoNext last words): 228,065. Distinct words used by none: 3,394,347. 228,065 + 3,394,347 = 3,622,412. The 56,822 round-trip words are all inside the next set.
- The first, last and last-but-one word of every pair are in the checked sets for next (the last as a NoNext check), rank and unrank. The unchecked words are strictly inside the walks.

The union count was computed once by a separate small program (not committed) that replays the policy against the library. Its next and round-trip counts equal the test constants.

D runs full: all 240,000 ranks, with next compared against an all-successor DFS.

## E: carry classes

The carry class of a successor case is one ordered partition, first match wins: A0 (the first candidate is accepted), MIXED, MORE-only, FEW-only. NoNext is separate. In every extent MIXED and MORE-only are EMPTY. The flags any-MORE, any-FEW and both are overlapping flags, "at least one", and not a partition.

- U: 6,872 successor cases and 46 NoNext. A0 4,853, MIXED 0, MORE-only 0, FEW-only 2,019. Flags: any-MORE 0, any-FEW 2,019, both 0. Gaps 0. Top-8 carries 776, second-from-left 28.
- B: 3,622,306 successor cases and 106 NoNext. MIXED 0 and MORE-only 0 in every group, gaps 0. A0 and FEW-only per group: n 10 to 12: 203,147 and 80,414; n 13: 534,887 and 208,000; n 14 to 15: 673,244 and 305,928; n 16 to 18: 402,530 and 226,662; n 19 to 20: 619,146 and 368,348.
- Over all positive pairs 211 have a NoNext: 171 with count at least 2 and 40 singletons. A test checks that the classes add up to the successor cases.

## Local run (g++ -O1, ASan and UBSan, serial, declaration order)

21 test cases, 360 assertions, all passed, 39.87 s in total. The slowest cases: extent D (20, 13) to (19, 11) 10.0 s, extent D (20, 10) to (20, 8) 8.7 s, extent U n 9 5.4 s, extent D (19, 8) to (18, 9) 5.4 s, extent B n 19 to 20 3.2 s. The limits are 60 s total and 15 s per case. The per-call sanitized cost at (20, 10) is 31 us. Full next on every B word (about 125 s) and full B round trips (about 220 s) do not fit, which is why B is a checked subset.

## Mutation report

Harness: single-site mechanical edits of the code part of `dpeak.cpp` (operators, constants, result codes, statement removal), 444 mutants, and 95 handwritten mutants (the peak-decrement last-character test, the y + 1 table index, the next tail refill, the 2n high-bit check, the k = 0 and n = 0 paths, the table fill bounds, flag handling, two cost variants). Whole suite per mutant, serial, one core. Loops carry a trip counter.

- Mechanical: 45 do not compile, 71 crash under the sanitizers or abort a test run, 298 killed by a failed check, 0 step-limited (non-termination not proven), 30 survived.
- Handwritten: 16 crashed, 63 killed, 0 step-limited, 16 survived. The fill bound mutants: a table fill that is too small is killed, a fill that is too large survives and is a cost variant (see below) or an equivalent one.

All 46 survivors were rerun solo on the whole suite and survived again. Each survivor is in exactly one class: 41 equivalent, 5 cost, 0 unchecked-extent. No survivor differs from the library only outside the checked sets, so there is no unchecked-extent survivor and no example word.

Equivalence arguments:

- `== 0` or `!= 0` replaced by `<= 0` or `> 0` on unsigned values, and `<` replaced by `<=` between equal-parity bounds (the tie r = 2n - r gives the same bound): the same predicate.
- Reads and writes of w[0][0][q][1]: that cell is never read (row 0 with the flag 1 would be read only by the up branch at r = 1, which needs y + 2 at most 1, false). Changing it, or adding to it, changes nothing. The count with the flag 1 at the start, the rank with the start flag 1, and the n = 0 shortcut give the same results (the first character at height 0 is always '(').
- `y + 1 <= r` instead of `y + 2 <= r` (four sites): y and r have the same parity, so y + 1 = r is impossible.
- Rank and next prefix loops that stop before the last character: the last character is always ')' and adds 0, or is never a carry.
- `used >= k` instead of `used > k` and removing the `used > k` test: a valid word has at least one peak after any '(' it flips, so used is at most k, and need = 0 leaves no completable tail (the tail must hold at least one peak when it is longer than the height).
- The feasibility test reading w[i + 1] instead of w[i - 1], or the flag 1 entry: the answers agree on every reachable state. Checked by an exhaustive replay over all valid words with n at most 10 (168,454 candidates, 0 differences) and over the reachable (r, h, need) superset for r up to 38 (2,831 states, 0 differences). Row i + 1 stays inside the table because a carry is never at i = 2n (the prefix height there is 0).
- `cand += i`, `qneed += need`: the loop assigns once and breaks, from 0.
- Keeping bit cand - 1 in the copy: it is 0 and the next line sets it.
- Tail refill with the flag f never reset, or started at 1: over all 2,700 feasible tail states (r up to 39, every height and q up to 20) the refill output is identical, and q is never read after the flag could matter. Uninitialised prefix entries are never read (the last character is always ')').
- A fill bound or loop bound one too large, `ymax + 1`: ymax and y have the same parity, so the stepped loop never reaches it.

Cost variants (own class, not counted as killed or equivalent): `y += 1` (wrong parity cells filled), q filled up to 20 instead of k, a second table built in next, and building the full (20, 20) table in count. None changes a result, and the tests have no timing assertion, so they survive. Paired back-to-back timing of extent D (20, 13) to (19, 11), three rounds against a baseline built the same way (about 3.3 s): wrong parity cells 5.7 to 5.9 s, q to 20 5.8 to 5.9 s, `y += 1` 5.6 to 7.1 s, second table in next 4.3 to 4.4 s. The count variant is invisible in D (3.3 s) and costs 0.024 s against 0.015 s on the count case.

## Frozen files (md5)

- core/dpeak/dpeak.cpp a34acf29de6ed2e9ea7dec81fc9c8328
- tests/dpeak/dpeak_tests.cpp b16ee1daebec421d2e58c580726e5a60
- tools/dpeak_ref.py c40adee329519e084c3351dfbdfa0772

## Not run

CI (13 checks), MSVC, Clang, Windows, Android, a release-mode (-O2) local run of the suite, a memory sanitizer run, and non-sanitized timings. The mutation harness, the union counting program and the exhaustive equivalence replays are not committed.
