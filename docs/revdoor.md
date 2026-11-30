# revdoor: revolving door ranking of k-subsets

Code: `core/revdoor/revdoor.cpp` (contract in `core/revdoor/revdoor.h`). Tests: `tests/revdoor/revdoor_tests.cpp`. Reference: `tools/revdoor_ref.py`. Evidence label: unit tests only. Runs below are local (g++ -O1 with AddressSanitizer and UndefinedBehaviorSanitizer), not hardware.

## Order

k-subsets of n elements (n at most 64) are u64 masks (bit i set when element i is chosen). R(n, 0) is the empty set. R(n, k) is R(n - 1, k) followed by the reverse of R(n - 1, k - 1) with element n - 1 added. Neighbours differ by one element swapped out and one in (Knuth, TAOCP 7.2.1.3). Functions: count, rank, unrank, next, with the check order of core/combrank.

## Method

- One per-call Pascal table (65 x 65 u64, 33,800 bytes). Every entry is at most C(64, 32), so nothing wraps.
- rank: for the chosen elements c_1 < ... < c_t, rank_j = C(c_j + 1, j) - 1 - rank_(j-1). Unrank walks down with the largest c such that C(c, t) is at most the remaining rank.
- next: Knuth's Algorithm R directly on the element positions with a sentinel, not rank and unrank. k = 0 and the last mask give NoNext.
- No shift by 64 (every shift amount is at most 63), no recursion, no heap, no builtins.

## Reference and what is shared

`tools/revdoor_ref.py` builds the order from its recursive definition and uses Python integers for rank and unrank (checked against the list for every n up to 12). The C++ tests build the same recursion independently and use a gcd binomial, not the library table. The rank and unrank formulas are the same idea in the library and the reference. Golden values in the header were produced by the Python model and are checked by script.

## Extents

- Exhaustive: every n up to 16, every k, every rank (rank, unrank, next, Gray step, RankTooLarge at the count).
- Every (n, k) up to 64: count against the gcd binomial; first, second, last and last-but-one words; 25 random ranks for n from 17 to 64 with round trip, next against unrank(rank + 1) and the Gray step.
- Errors: null, BadArgument, BadMask (including bit 63 at n = 63), RankTooLarge, outputs untouched on failure.

## Mutation check

11 own source mutants (changed Algorithm R conditions, rank offset, rank bound, unrank comparison, NoNext bound, mask popcount and bit-range checks). All were detected by the suite (one by a crash, the rest by assertion failures) after one test was added for the bit-63 range check at n = 63, which the first run missed.
