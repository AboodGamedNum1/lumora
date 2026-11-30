# dret: ranking of the Dyck words with a fixed number of returns

Code: `core/dret/dret.cpp` (contract in `core/dret/dret.h`, untouched). Tests: `tests/dret/dret_tests.cpp`. Reference: `tools/dret_ref.py`. Evidence label: unit tests only. All runs below are local (g++ -O1 with AddressSanitizer and UndefinedBehaviorSanitizer, one core), not CI.

## Layout and order

A word of n pairs has 2n characters, n at most 24. A return is a ')' taken from height 1, that is, a return of the path to height 0. The number of returns d is at most 24. The character '(' is a 0 bit and ')' is a 1 bit, the same layout as core/dyck. Bit 2n - 1 is the first character and bit 0 is the last. A word is valid when no prefix has more ')' than '(', the final height is 0 and the word has exactly d returns. Ranks follow the numeric order of the masks, the first character dominating. Zero-count pairs (n = 0 with d at least 1, d = 0 with n at least 1, d above n with n at least 1) give BadMask for every mask, not NoNext.

## Method

- One per-call table `u64 w[49][25][25]`. w[r][y][q] is the number of ways to write the last r characters from height y so that the word ends at height 0 and has exactly q more returns.
- count = w[2n][0][d].
- rank: walk the characters from the first. At each ')' add the words that took '(' there, w[i-1][y+1][q]. A ')' from height 1 decrements q.
- unrank: the greedy walk with the same table.
- next: build the prefix height and the returns so far before every position. The carry is the rightmost '(' with prefix height at least 1 whose flip to ')' leaves a tail that can hold the missing returns (the flip is itself a return when the height is 1, and the table entry for the tail is not 0). The tail is refilled with the smallest word that has the missing returns. None gives NoNext.
- Check order is the header order. Nothing is written to `*out` on a failure.

## Table bound, fill area, no shift by 64

- Every entry counts paths of at most 48 steps that end at height 0, so it is at most C(48, 24) = 32,247,603,683,100. The largest filled entry (n = 24, no return constraint, measured in a test) is C_24 = 1,289,904,147,324. The largest count is C_23 = 343,059,613,650 at (24, 1). Nothing wraps.
- Only reachable cells are filled: y at most min(r, 2n - r), y with the parity of r, q at most d. Reads stay inside the filled area: w[r-1][y+1] is read only when y + 2 is at most r, w[r-1][y-1] only when y is at least 1 and q is at least ret.
- Local arrays: the table is 245,000 bytes and the two prefix arrays of next (hy and hr, 49 entries each) are 392 bytes, 245,392 bytes together, below 300,000.
- Bits at 2n or above are checked with a shift by 2n, which is at most 48. Every shift amount in the code is at most 48, so no shift by 64 happens. No unsigned difference is compared with zero.

## Reference and what is shared

`tools/dret_ref.py` counts with the ballot closed form and the primitive-component convolution, and ranks and unranks with a run-block dynamic program. It has no successor rule (next is unrank(rank + 1)). It uses Python integers and has a brute-force self check (`selfcheck`). Shared with the library: the completion-counting idea. The digests in the tests were computed once from the reference and are fixed goldens. No library count, rank, unrank or next is used inside any oracle in the tests.

## Extents

Counts are exact and come from the code.

- A: all 625 pairs (n 0 to 24, d 0 to 24). 301 positive, 324 zero (24 with n = 0 and d at least 1, 24 with d = 0 and n at least 1, 276 with d above n and n at least 1). 240 distinct counts. 26 pairs with count 1. The maximum is 343,059,613,650 at (24, 1).
- U: n 0 to 9, d 0 to 24, every mask below 2^(2n + 1): 17,476,250 cases. Exclusive classes (high bit set, negative prefix, wrong final height, wrong return count, valid): 8,738,125 / 7,083,200 / 1,481,975 / 166,032 / 6,918. 46 positive pairs. The n = 9 case runs as two cases, d 0 to 12 and d 13 to 24, a time-limit split approved by the maintainer, not a reduction: coverage is unchanged and a tally in the bookkeeping case asserts that the halves add up to the whole n = 9 extent (13,107,200 (mask, d) pairs) and cover all 25 d values with no overlap.
- B: n at least 10 and count from 1 to 300,000: 131 pairs, 3,736,431 words walked by an independent depth-first oracle. 15 pairs have count 1, 71 have count 2 to 10,000, 45 have count above 10,000. Walk groups: n 10 to 12 (33 pairs, 283,594 words), n 13 to 14 (23 pairs, 1,069,776 words), n 15 to 16 (18 pairs, 634,524 words), n 17 to 18 (16 pairs, 515,108 words), n 19 to 20 (14 pairs, 288,420 words), n 21 to 24 (27 pairs, 945,009 words).
- C: 124 pairs with n at least 10 and count above 300,000, 16 ranks each, 1,984 ranks, 0 rejected.
- D: 12 pairs, 20,000 ranks each (20 chunks of 1,000), 240,000 ranks. The pairs are (24, 1), (24, 2), (24, 3), (24, 5), (24, 8), (24, 12), (24, 16), (23, 1), (23, 3), (23, 11), (22, 2), (21, 10). Each sampled rank is unranked, checked against the mask oracle and ranked back. The library next output (not the oracle word) is compared with the library-free carry construction on every sampled word, and its rank is asserted as rank + 1 by a direct call on the last rank of every chunk, so every chunk end is covered (240 direct assertions). Chunk digests are goldens from the reference. The ranks extent C took for the same pair are excluded; rejections are tallied (0 for every pair).
- E: every carry case, see below.
- F: errors and null outputs, n = 0, d = 0, d = 1, d = n, d above n, bits at 2n and above, n = 24 with bits at 48 and above, first, last and last-but-one word of every positive pair, NoNext at every pair, zero-count pairs for every function, the header examples.

## What is checked inside B

Policy constants: kNextAllMax = 10,000, kNextStride = 32, kRtStride = 64. In a B walk, next is checked on the successor of every word when the count is at most 10,000, otherwise on every 32nd word, on every word whose carry is in the top 8 characters, and on the last-but-one word. On every checked successor the library next output is compared with the carry construction and ranked by a direct call, asserting rank(next) = rank + 1. Rank and unrank are checked (round trip) on every 64th word, the first, the last and the last-but-one. The NoNext answer is checked on the last word of all 131 pairs.

B is not checked in full. Exact counts:

- Round trips (rank and unrank each): 58,686 words checked, 3,677,745 unchecked.
- Next on the 3,736,300 successor cases: 236,665 checked, 3,499,635 unchecked. 2,720 of the checked cases are top-8 carries beyond the stride, the count rule and the last-but-one rule.
- Distinct words used by any of next, rank or unrank (including the 131 NoNext last words): 236,796. Distinct words used by none: 3,499,635. 236,796 + 3,499,635 = 3,736,431. The 58,686 round-trip words are all inside the next set.
- The first, last and last-but-one word of every pair are in the checked sets for next (the last as a NoNext check), rank and unrank. The unchecked words are strictly inside the walks.

The union count was computed once by a separate small program (not committed) that replays the policy against the library. Its next and round-trip counts equal the test constants.

D runs full: all 240,000 ranks, with next compared against the carry construction on every rank.

## E: carry classes

The carry class of a successor case is one ordered partition, first match wins: A0 (the first candidate is accepted), MIXED, MORE-only, FEW-only. A skipped candidate is FEW when its return budget is too small (used above d, or the missing returns below the lowest feasible count) and MORE when the missing returns are above the highest feasible count. NoNext is separate. In every extent MIXED and MORE-only are EMPTY. The flags any-MORE, any-FEW and both are overlapping flags, "at least one", and not a partition. Gaps (a skipped candidate whose missing returns are inside the feasible range but not feasible) are 0 in every extent.

- U: 6,872 successor cases and 46 NoNext. A0 4,853, MIXED 0, MORE-only 0, FEW-only 2,019. Flags: any-MORE 0, any-FEW 2,019, both 0. Top-8 carries 852, second-from-left 28.
- B: 3,736,300 successor cases and 131 NoNext. MIXED 0 and MORE-only 0 in every group. A0 and FEW-only per group: n 10 to 12: 203,147 and 80,414; n 13 to 14: 774,552 and 295,201; n 15 to 16: 476,575 and 157,931; n 17 to 18: 399,529 and 115,563; n 19 to 20: 231,746 and 56,660; n 21 to 24: 775,890 and 169,092. Top-8 carries per group: 1,326 / 1,009 / 720 / 582 / 444 / 820. Second-from-left: 27 / 20 / 16 / 14 / 12 / 23.
- Over all positive pairs 301 have a NoNext: 275 with count at least 2 and 26 singletons. A test checks that the classes add up to the successor cases.

## Local run (g++ -O1, ASan and UBSan, serial, declaration order)

23 test cases, 390 assertions, all passed, 32.6 s in total. The slowest cases: extent U n 9, d 0 to 12 8.916 s, extent U n 9, d 13 to 24 8.301 s, extent U n 7 to 8 5.320 s, extent D (24, 8) to (23, 3) 2.388 s, extent B n 21 to 24 1.989 s. The limits are 60 s total and 15 s per case. At the D measured rate (about 30 us per sampled rank including unrank, next and a rank round trip), full next checks on every B successor (about 110 s) and full B round trips do not fit the limits, which is why B is a checked subset.

## Mutation report

Harness: single-site mechanical edits of the code part of `dret.cpp` (operators, constants, result codes, statement removal), 436 mutants, and 81 handwritten mutants (the return-decrement condition, the y + 1 table index, the next tail refill, the 2n high-bit check, the d = 0 and n = 0 paths, the table fill bounds, flag and budget handling, two cost variants). Whole suite per mutant, serial, one core. Loops carry a trip counter.

- Mechanical: 40 do not compile, 80 crash under the sanitizers or abort a test run, 284 killed by a failed check, 0 step-limited (non-termination not proven), 32 survived.
- Handwritten: 14 crashed, 58 killed, 0 step-limited, 9 survived. The fill bound mutants: a table fill that is too small is killed, a fill that is too large survives and is a cost variant (see below) or an equivalent one.

All 41 survivors were rerun solo on the whole suite and survived again. Each survivor is in exactly one class: 36 equivalent, 5 cost, 0 unchecked-extent. No survivor differs from the library only outside the checked sets, so there is no unchecked-extent survivor and no example word.

Equivalence arguments:

- `!= 0` replaced by `> 0` and `== 0` replaced by `<= 0` on unsigned values: the same predicate.
- `== 1` replaced by `<= 1` on a height or the return flag: at a ')' the height is at least 1 (the word passed mask_ok, or the code returned false at height 0 one line earlier), so y at most 1 is y equal 1. The return flag in the fill at y = 0 is never read (the down branch needs y at least 1). The candidate flag `(hy[i] <= 1)` is read only after `hy[i] < 1` continues, so it is `hy[i] == 1`.
- `<` replaced by `<=` between equal-parity bounds (the tie r = 2n - r gives the same bound): the same predicate.
- `y + 1 <= r` or `y + 1 <= i` instead of `y + 2 <= r` or `y + 2 <= i` (four sites): y and r (or i) have the same parity, so y + 1 = r is impossible.
- Rank and next prefix loops that stop before the last character: at i = 1 the up-add needs y + 2 at most 1 (impossible) and q and y do not feed the sum afterwards; the prefix entries at i = 1 are never read because the last character is always ')' and the carry scan skips set bits. The carry scan stopping before i = 2n: the prefix height at i = 2n is 0, never a candidate.
- `used >= d` instead of `used > d` and removing the `used > d` test: for a valid word used is at most d (a '(' at height 1 forces a later return, so the returns so far are at most d - 1 there), and used equal d leaves need = 0, which fails the feasibility test (a nonempty tail that ends at height 0 has at least one return).
- `cand += i`, `qneed += need`: the loop assigns once and breaks, from 0.
- Keeping bit cand - 1 in the copy: it is 0 at the candidate and the next line sets it.
- The d above n shortcut in count: a word of semilength n has at most n returns, so the table entry is already 0.
- A fill bound one too large, `ymax + 1`: ymax and y have the same parity, so the stepped loop never reaches it.
- The feasibility test reading w[i + 1] instead of w[i - 1], or the w[hy[i] + 1] entry: the answers agree in zero-ness on every reachable state, because hy[i] - 1 and hy[i] + 1 both have the parity of i + 1, so all three reads are filled cells. Checked by an exhaustive replay over all valid words with n at most 12 (290,511 words, 2,627,130 candidate states, 0 differences for each mutant). Row i + 1 stays inside the table because a carry is never at i = 2n (the prefix height there is 0).

Cost variants (own class, not counted as killed or equivalent): `y += 1` in the fill (wrong-parity cells filled), the fill loop from 0 with step 1 (the same), q filled up to 24 instead of d, a second table built in next, and building the full (24, 24) table in count. None changes a result, and the tests have no timing assertion, so they survive. Paired back-to-back timing of extent D (24, 8) to (23, 3), three rounds against a baseline built the same way (about 3.7 s): `y += 1` 7.0 to 7.5 s, fill from 0 step 1 6.5 to 7.0 s, q to 24 7.7 s, second table in next 4.9 to 5.0 s. The count variant is invisible in D (3.7 to 3.9 s) and costs 0.025 s against 0.004 s on the count case.

## Frozen files (md5)

- core/dret/dret.cpp 81699ebf4f11dc13c494402c2f0e486e
- tests/dret/dret_tests.cpp 7fb7f91536e6c2ba6a42511426842911
- tools/dret_ref.py 9e38c6272682c96a95f51e34ecad2b33

## Not run

CI (13 checks), MSVC, Clang, Windows, Android, a release-mode (-O2) local run of the suite, a memory sanitizer run, and non-sanitized timings. The mutation harness, the union counting program and the exhaustive equivalence replay are not committed.
