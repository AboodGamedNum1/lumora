# picount: sublinear prime counting

Code: `core/picount/picount.cpp` (contract in `core/picount/picount.h`, untouched). Tests: `tests/picount/picount_tests.cpp`. Reference: `tools/picount_ref.py`. Evidence label: unit tests only. All runs below are local (g++ with AddressSanitizer and UndefinedBehaviorSanitizer, one core), not CI.

## Method

Lucy_Hedgehog over the values floor(x / i), on odd numbers only. After the prime 2 is sieved out, cnt(v) is the number of odd numbers in [3, v] that have no prime factor below the current prime p. The step for an odd prime p is cnt(v) -= cnt(v / p) - cnt(p - 1), for every stored v from p^2 up. cnt(w) equals cnt(w - 1) for even w, so only odd arguments are stored: `small[j] = cnt(2j + 1)` for 2j + 1 <= r, and `large[k] = cnt(floor(x / (2k + 1)))` for 2k + 1 <= r, with r = isqrt(x). pi(x) = cnt(x) + 1 for x >= 2.

- `prime_sum` is the same recurrence with sums: cnt(v) is the sum of the odd numbers in [3, v] (initially ((v + 1) / 2)^2 - 1) and the step multiplies by p. The result adds 2. The largest intermediate value is the initial sum at x = 10^8, about 2.5 * 10^15, so a u64 never wraps, and no product of two values above 2^32 is formed.
- `nth_prime` finds the smallest x with pi(x) >= n. The bracket lo < hi keeps pi(lo) < n <= pi(hi), and the steps alternate between linear interpolation of pi inside the bracket and bisection. The derivation, the two clamps and the bound of 54 pi evaluations are in the next section.
- The integer square root is a binary search on 0..65535 with a 64-bit product. There are no shifts, so no shift by 64 or more exists.
- Choices of this module: it uses only integer arithmetic, no heap, no recursion, no global state and no tables. This is a deliberate design choice and the header's results, limits, error codes, check order and examples are what it implements. The document makes no statement about project-wide rules.
- Alternative not taken: Meissel-Lehmer. It is more code and more cases for no need at this cost. Lucy on all integers (not odd-only) is simpler; no measurement of the difference is kept in this document. A plain bisection for nth_prime is simpler but needs 27 evaluations for every call.
- The small-array update does not divide per value: v / p is constant on each block of p values, so the loop runs over blocks. The large-array update splits at i * p <= r, which reads large[] with no division; beyond it, one division per entry is needed.

## nth_prime search: derivation and bound

`nth_prime(n)` returns the least x with pi(x) >= n, for 1 <= n <= 5,761,455. It keeps a bracket lo < hi with pi(lo) = clo < n <= chi = pi(hi), and loops while hi - lo > 1.

Initial state: lo = 1 with clo = 0, since pi(1) = 0 < n because n >= 1; hi = 99999989 with chi = kMaxNthN = 5,761,455 = pi(99999989), which is the header's own limit; and n <= kMaxNthN = chi. The invariant therefore holds before the first step, and setting it up costs no pi evaluation.

Each step picks a mid strictly inside the bracket, evaluates c = pi(mid) with the pi_count routine, and sets hi = mid, chi = c when c >= n, otherwise lo = mid, clo = c. Both branches restore the invariant: c >= n gives n <= chi, and c < n gives clo < n.

With w = hi - lo >= 2:

- Bisection step: mid = lo + floor(w / 2). Since 1 <= floor(w / 2) <= w - 1, mid is strictly inside, and the new width is max(mid - lo, hi - mid) = ceil(w / 2).
- Interpolation step: mid = lo + floor((n - clo) * w / (chi - clo)). The product is formed in 64 bits: n - clo <= 5,761,455 and w <= 99,999,988, so the product is at most 5.76 * 10^14, inside a u64 and also inside 2^63. The quotient is at most w, so it fits a u32, and adding it to lo cannot overflow because lo + w = hi <= 99,999,989. Nothing else in the step can wrap.
- The two clamps restore lo < mid < hi after the interpolation. The lower clamp cannot fire: mid <= lo would need floor((n - clo) * w / (chi - clo)) = 0, that is (n - clo) * w < chi - clo; with n - clo >= 1 that needs w < chi - clo, but chi - clo counts primes among the w integers of (lo, hi], so chi - clo <= w. It stays in the code as a guard. The upper clamp fires exactly when n == chi: mid >= hi means floor((n - clo) * w / (chi - clo)) >= w, that is n - clo >= chi - clo, that is n >= chi, which with n <= chi is n == chi. mid > hi cannot happen, because the quotient is at most w. When it fires it replaces mid = hi with hi - 1.
- Progress: with mid strictly inside, the new width max(mid - lo, hi - mid) is at most w - 1, so every step removes at least one integer from the bracket. That alone makes the loop finite: at most 99,999,987 steps from the initial width.

Tighter bound on pi evaluations. The steps alternate and the loop starts with an interpolation step, so among t steps there are floor(t / 2) bisection steps (step 1 is an interpolation, step 2 a bisection, and so on). Interpolation steps never widen the bracket, and after k bisection steps the width is at most ceil(w0 / 2^k) with w0 = 99,999,988, because ceil(ceil(x / 2) / 2) = ceil(x / 4). Now ceil(99999988 / 2^26) = 2 and ceil(99999988 / 2^27) = 1, so 27 bisection steps always bring the width to 1 and end the loop. floor(t / 2) >= 27 first holds at t = 54, so the loop ends within 54 steps. An earlier revision of this text said ceil(t / 2); that was an off-by-one, and the conclusion of 54 does not change. The other quantities in this section were rechecked for the same pattern: a bisection step gives the width ceil(w / 2) (mid - lo = floor(w / 2) is the smaller side), the progress bound is w0 - 1 = 99,999,987 steps, and the evaluation count is one per step with none at the endpoints. Each step performs exactly one pi evaluation (`lucy_count(mid)`), the two endpoints cost none, and there is no evaluation after the loop, so:

- nth_prime performs at most 54 pi evaluations for every n in range, and so at most 54 pi_count-equivalent calls.

The bound is attained by the unclamped variant described in the mutation section (54 calls for n = 5,761,455). The shipped code measured 51 calls at worst over a 7,003-value sample: n = 1..5000, the thirteen header examples, n = 5,761,454 and 5,761,455, and 2,000 uniform draws from 1..5,761,455. The mean over that sample was 15.17 calls.

At exit hi - lo = 1 with pi(lo) < n <= pi(hi), so hi is the least x with pi(x) >= n, which is the n-th prime.

## Local arrays (live at once, including callees)

| function | arrays | bytes |
|---|---|---|
| pi_count | small 15811 u32 and large 15811 u32 (r <= 31622, 15811 odd values 1, 3, ..., 31621) | 126,488 |
| prime_sum | small 5000 u64 and large 5000 u64 (r <= 10000, 5000 odd values 1, 3, ..., 9999) | 80,000 |
| nth_prime | calls the pi_count routine, one live frame | 126,488 |

Each is at most 300,000. The only other locals are scalars.

## Check order

For every function: a null output pointer gives NullArgument, even when the argument is also bad; then x above its limit, or n = 0 or n above 5,761,455 for nth_prime, gives BadArgument. Nothing is written to `*out` on a failure. x = 0 and x = 1 are valid and give 0.

## Reference

`tools/picount_ref.py` is an exact-integer segmented sieve of Eratosthenes (4 MiB segments, standard library only). It shares no logic with the library. Commands: `pi X`, `sum X`, `nth N`, `golden`, `digest`. `golden` prints the C++ tables that sit between the `BEGIN GOLDEN` and `END GOLDEN` lines of the test file. Regenerate with `python3 tools/picount_ref.py golden` (about 65 s). The SHA-256 of that output, which is the text between those two marker lines, is `50e6c9597cf8918e7dbe77b11d1a4c345508a2d61939141de4bb2fa9098e6752` (`python3 tools/picount_ref.py digest`).

## Test extents (exact case counts, all matched)

Test-local oracle: a sieve of Eratosthenes to 5,000,000 inside the test file, with prefix tables of the prime count and prime sum. A test case checks the sieve against the Python golden values at every golden argument up to 5,000,000.

| extent | cases |
|---|---|
| every header example (pi_count 23, prime_sum 15, nth_prime 13) | 51 |
| pi_count at every x in 0..70000 (sieve) | 70,001 |
| pi_count at x = 200000 + 1201 k up to 4,000,000 (sieve) | 3,165 |
| pi_count on 8 runs of 12 consecutive x, all residues mod 6 (sieve) | 96 |
| prime_sum at every x in 0..35000 (sieve) | 35,001 |
| prime_sum at x = 100000 + 3023 k up to 5,000,000 (sieve) | 1,621 |
| prime_sum on 8 runs of 12 consecutive x, all residues mod 6 (sieve) | 96 |
| nth_prime at every index 1..350 with round trip (sieve) | 350 |
| pi_count golden: powers of 10 with offsets -2..+2 | 47 |
| pi_count golden: prime squares p^2 and p^2 +- 1 (every prime to 1000, then every 40th to 31622, and 31607) | 747 |
| pi_count golden: perfect squares near the sqrt boundary (k^2 - 1, k^2, k^2 + k - 1, k^2 + k, k^2 + 2k for k in 2..300 and 31600..31622) | 1,289 |
| pi_count golden: floor(x / i) transition points (x in 10^9, 999999937, 123456789, 777777777; i in 1..20 and within -10..+2 of isqrt(x); value +- 1) | 278 |
| pi_count golden: largest prime below 10^9, 999999937 +- 3 | 7 |
| pi_count golden: k^2 - 1, k^2, k^2 + 1 for k in 31593..31622, the top 30 values where isqrt changes | 90 |
| pi_count golden: random x in [5 * 10^8, 10^9] (seeded Random(20261130)) | 150 |
| prime_sum golden: powers of 10 to 10^8 with offsets | 42 |
| prime_sum golden: prime squares (every prime to 300, every 7th to 10000, and 9973) | 690 |
| prime_sum golden: perfect squares near the sqrt boundary (k in 2..300 and 9960..10000) | 1,359 |
| prime_sum golden: floor(x / i) transition points (x in 10^8, 99999989, 12345678, 77777777) | 252 |
| prime_sum golden: 99999989 +- 3 and 99999997..100000000 | 11 |
| prime_sum golden: k^2 - 1, k^2, k^2 + 1 for k in 9971..10000 (those at most 10^8) | 89 |
| prime_sum golden: random x in [5 * 10^7, 10^8] | 60 |
| nth_prime golden: 20 consecutive indices around each of 664579, 1000000, 3000000, 5000000 and the last 20 | 100 |
| nth_prime golden: indices 1, 2 and the last three | 5 |
| nth_prime golden: random indices | 20 |

The total is 115,617 value checks, in 26 test cases. Each nth_prime check also requires pi_count(p) = n and pi_count(p - 1) = n - 1 (a round trip). A separate test case checks every null output and bad argument at the limits, with a sentinel left untouched.

### Replaced extent, agreed with the maintainer

The first gate asked for every x up to a few million. A per-call cost in the range of 0.1 to 1 ms (see the timing section) makes every x up to a few million not possible within the limits. The agreed plan was a dense range plus an odd stride coprime to small primes, and the offset sweep. For CI runtime the dense and stride counts were then cut by about 3 times. This reduction was agreed with the maintainer for CI-runtime reasons, with every structured set unchanged:

| extent | first agreed count | shipped count |
|---|---|---|
| pi_count dense 0..N | 200,001 (N = 200000) | 70,001 (N = 70000) |
| pi_count stride from 200000 to 4,000,000 | 9,477 (stride 401) | 3,165 (stride 1201) |
| prime_sum dense 0..N | 100,001 (N = 100000) | 35,001 (N = 35000) |
| prime_sum stride from 100000 to 5,000,000 | 4,857 (stride 1009) | 1,621 (stride 3023) |
| nth_prime dense indices | 1,000 | 350 |

Both new strides are primes, so they are coprime to 2, 3 and 5, and the runs of 12 consecutive values cover every residue mod 6 twice.

## Cost and time

Each figure below is labelled measured, recorded or inherited, and names its host. The CPU model of every run is stated where it is known; where it was not recorded, that is said. No cross-host comparison is made except where both sides were measured with the same library revision and procedure.

Labels. Measured: a command run for this document revision, output seen. Recorded: taken from an earlier run of the same session, output seen at that time, not re-run. Inherited: an earlier-revision or prototype figure, kept only as history and not a statement about the final head.

Hosts. Host A: AMD EPYC 9655 (1 core visible). Host B: Intel Xeon Platinum 8259CL 2.5 GHz, the slow reference host the maintainer picked. Host C: Intel Xeon Platinum 8375C 2.9 GHz. Host D: Intel Xeon 6975P-C (core count and clock not recorded), used for the paired cost-variant runs below. The sandbox host changed between sandbox restarts. All of these are our own sandbox hosts. None is a host the maintainer measured on or agreed a figure for; the 8259CL is only the CPU model he named as the slow reference. The maintainer will measure the published head on his own review host, and his numbers are the ones that count. Compiler for every run: GCC 11.4 (it has no `-std=c++23` switch, so `c++2b` stands for C++23). Catch2 v3.9.1. The test file for every suite run below is `tests/picount/picount_tests.cpp` md5 73aad0be185cd752ffb60fb91530f295: 26 test cases, 106 Catch2 assertions, all passed whenever a pass line is stated.

### Final head (core/picount/picount.cpp md5 fe325165bbdcfb6ac0375842231e1947)

Library flags for the sanitizer suite runs: `-std=<c++17|c++2b> -O1 -Wall -Wextra -Wconversion -Wpedantic -Wshadow -fsanitize=address,undefined -fno-sanitize-recover=all`, tests and Catch2 linked with `-fsanitize=address,undefined`. Run: `./binary` with no filter and no options (so no `-a`), Catch2 default order, all 26 cases run to the end. Timing method: shell `time`, wall-clock `real`, whole process including start-up. One core.

| set | host | standard | suite runs (s) | status |
|---|---|---|---|---|
| A | Host A, EPYC 9655 | c++17 | 3.109, 3.122, 3.137 | measured, pass line seen each run |
| A | Host A, EPYC 9655 | c++2b | 3.122, 3.110, 3.141 | measured, pass line seen each run |
| B | Host C, Xeon 8375C | c++17 | 6.853, 6.886, 6.900 | measured after the commit, pass line seen |
| B | Host C, Xeon 8375C | c++2b | 7.063, 7.660, 6.883 | measured after the commit, pass line seen |
| C | Host C, Xeon 8375C | c++17 | 5.438 (one run with the pass line seen); 5.45, 5.46, 5.49 | recorded earlier the same session |
| C | Host C, Xeon 8375C | c++2b | 5.38, 5.38, 5.40 | recorded earlier the same session, same procedure |

Sets B and C ran the same CPU model with the same sources and differ by about 25 per cent; the cause is not established (shared host load is a possibility, not a finding). The final head has not been run on Host B, the reference host, so no final-head suite time on the reference host exists. That is a gap, not a pass. The target of 15 s sanitized and the cap of 20 s are met by every final-head figure above and by the 40 s limit, on the hosts listed only.

Per call, final head, best of 7 (`bench.cpp`, not committed), ms. Host A measured: sanitizer build as above, and a no-sanitizer build with `-O2`.

| call | Host A sanitizer c++17 | Host A sanitizer c++2b | Host A no sanitizer c++17 | Host A no sanitizer c++2b |
|---|---|---|---|---|
| pi_count(1e9) | 3.00 | 3.01 | 1.63 | 1.63 |
| pi_count(1e8) | 0.60 | 0.60 | 0.32 | 0.31 |
| pi_count(1e7) | 0.12 | 0.12 | 0.06 | 0.06 |
| prime_sum(1e8) | 0.53 | 0.54 | 0.32 | 0.31 |
| nth_prime(5761455) | 0.6 | 0.6 | 0.3 | 0.3 |
| nth_prime(3000000) | 6.8 | 6.8 | 3.5 | 3.5 |

Host C, recorded earlier, final head, sanitizer c++17: pi_count(1e9) 5.2 ms, pi_count(1e8) 1.04, pi_count(1e7) 0.21, prime_sum(1e8) 0.97, nth_prime(5761455) 1.0, nth_prime(3000000) 11.7; no sanitizer c++17 at `-O2`: 2.2, 0.41, 0.08, 0.43, 0.4, 4.7. The c++2b figures matched to within 0.1 ms.

### Earlier revisions and prototypes (inherited, not final head)

- Host B, suite 12.36, 13.05, 12.38 s (c++17) and 12.84, 13.16, 12.93 s (c++2b). Library: the revision of that time, odd-only with the interpolation search but with one spare array slot (arrays `[15811 + 1]` and `[5000 + 1]`); its md5 was not recorded and it is not the final head. Tests: md5 73aad0be185cd752ffb60fb91530f295, the same file. Library flags `-O1` with `-fsanitize=address,undefined -fno-sanitize-recover=all` and link `-fsanitize=address,undefined`; the compile flags of the test object were not recorded. Run `./binary`, no filter, no `-a`, shell `time` real. The output of those six runs was filtered to the `real` line, so completed case and assertion totals were not captured for them; the one full pass line of that session on Host B (106 assertions in 26 test cases) is from a run at 15.839 s with the older bisection-only search.
- Host B, per call, before the final search, sanitizer: pi_count(1e9) 12.28 ms (c++17) and 13.33 ms (c++2b), pi_count(1e8) 2.44 and 2.57, pi_count(1e7) 0.49 and 0.51, prime_sum(1e8) 1.89 and 1.98. With the interpolation search and spare slots: nth_prime(5761455) 2.5 ms and nth_prime(3000000) 28.0 ms (c++17). The worst case in a per-test listing on Host B at that revision was the nth_prime golden windows test at 2.8 s, far below the 10 s per-case limit.
- Host A, gate plan prototype (not odd-only, plain bisection): pi_count(1e9) 6.3 ms, prime_sum(1e8) 1.2 ms, nth_prime(5761455) 31.9 ms, sanitizer build. These are not final-head figures and are not compared with the Host A final-head table above.

### Withdrawn: the old mutation baselines and the old ratios

The earlier baselines are historical and unverified only. They prove neither final runtime compliance nor the old cost ratios, and no ratio in this document depends on them any more.

- 3.87 s (three runs 3.86, 3.87, 3.92 s, Python wall clock, `./base.bin -a`). The script recorded neither the CPU nor the exit code. It cannot support the old ratios (1.26 to 1.78 and 0.98 to 1.24).
- 5.4 to 5.5 s (first mutation sets, Host C, no `-a`): used only to set the 27 s timeout.
- 12.4 to 13.2 s on Host B: see the earlier-revision list above; not final head.

What replaces them is the paired run in the Mutation section, taken on one host in one session with every item recorded.

### What explains the historical 3.87 s against 12.4 to 13.2 s

Not established, and not needed any more. The sets differ in host, library revision, harness and options. Of the final-head figures, Host A (3.1 s), Host D (3.86 s) and Host C (5.4 to 7.1 s) differ by more than 2 times, and Host C differs by about 25 per cent from itself across two sessions. No claim is made that runner speed explains the Host B figures, because the final head was never run on Host B.

Selecting the full suite is not the same as completing every case. Every mutant run selected the whole suite (no filter, 26 cases), but under `-a` (fail-fast) a run that hits a failing assertion stops there and does not reach the later cases. Every wall-clock figure for a mutant classed as an assertion kill is therefore a partial run and not a suite time, and no killed run is described as completing cases. Only runs that exited 0 with the pass line (26 cases, 106 assertions) completed every case: the survivor solo reruns, the cost-variant paired runs, and the baselines below. Timeouts did not finish.

Both builds, `-std=c++17` and `-std=c++2b`, are free of warnings with `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`, for the library and for the tests (measured on Hosts A and C with GCC 11.4 only).

## Mutation

Tooling: a script (not committed) writes each mutant of `core/picount/picount.cpp`, compiles it with the sanitizer flags above, links it with the final tests (revision md5 below) and runs the whole suite once, serially, with Catch2 `-a` (abort after the first failing assertion: the whole suite is selected, but a killed run stops early and does not complete the later cases). Timeout is 5 times the unmutated suite time on the same host, measured at the start of each batch (27 s with the 5.4 s baseline). Whole sets ran on the FINAL tests only: tests/picount/picount_tests.cpp md5 73aad0be185cd752ffb60fb91530f295 and core/picount/picount.cpp md5 fe325165bbdcfb6ac0375842231e1947. Two earlier sets run on earlier revisions of the library were discarded.

Generated set: every single-site edit of these kinds, over the whole library body (comments excluded): each relational operator (`<`, `<=`, `>`, `>=`, `==`, `!=`) swapped for its neighbour, each `+`, `-`, `*`, `/` swapped (`+` with `-`, `*` with `+`, `/` with `*`), every integer literal plus 1 and minus 1 (array sizes, the initial values, isqrt bounds, the search bounds), every single-line statement removed, and the return codes swapped. Hand-written set: 20 edits, listed below. Classes: compile failure; crash (an AddressSanitizer or UndefinedBehaviorSanitizer report, or a fatal signal); assertion kill (a failing Catch2 check); timeout (no result within the timeout; never counted as a kill, and non-termination is not proven); cost mutant (all checks pass and the suite takes at least 1.25 times the baseline; listed separately; the 1.25 is this project's own classification threshold for sorting passing runs, not a correctness boundary and not a header limit); survivor (all checks pass at about the baseline time).

| class | generated (392) | hand-written (20) | total (412) |
|---|---|---|---|
| assertion kill | 221 | 12 | 233 |
| crash | 93 | 1 | 94 |
| compile failure | 15 | 0 | 15 |
| timeout | 19 | 0 | 19 |
| cost mutant | 8 | 1 | 9 |
| survivor | 36 | 6 | 42 |

The classes add up: 233 + 94 + 15 + 19 + 9 + 42 = 412. Killed (assertion kill plus crash) is 327 of 412; with timeouts counted separately and not as kills.

Generated set by kind: 177 literal, 167 operator, 39 statement removal and 9 return code edits (the 9 return-code swaps are all assertion kills).

Hand-written mutants (class): composite skip removed in the count routine (assertion kill) and in the sum routine (assertion kill); x / p^2 bound dropped in each routine (assertion kill, two); isqrt hi 65535 to 46340 (survivor, argument 1) and to 31621 (survivor, argument 1); nth_prime search hi 99999989 to 99999988 (assertion kill) and lo 1 to 2 (assertion kill); both interpolation clamps removed (survivor, argument 6); interpolation never used, bisection only (cost mutant); interpolation always, no bisection (survivor, argument 7); block loop `q >= p` to `q > p` in each routine (assertion kill, two); large-loop split `<= r` to `< r` (crash); the `n == 0` check removed (assertion kill); the `n > kMaxNthN` check removed (assertion kill); null check after the limit check in pi_count (assertion kill); prime_sum limit set to kMaxPiX (assertion kill); isqrt product in 32 bits (survivor, argument 1); p^2 in 32 bits in the count routine (survivor, argument 3).

Timeouts (19): all are in the isqrt binary search (the loop condition, the mid computation, the two branch assignments) and in the nth_prime loop (the loop condition, the bisection mid, the two bracket updates); each makes a loop stop shrinking its range, so the suite does not finish. Non-termination is not proven for them; they are not counted as kills.

Cost mutants (9, separate): six operator edits of the interpolation formula on line 124, the removal of line 124, the removal of `clo = c` (line 135), and the hand-written bisection-only mutant. All nine pass every check. They are a class of their own because the tests cannot tell them from the original by value. Equivalence in the sense below is argued, and a 1,000-value comparison is measurement, not proof.

Why each guess stays inside the bracket, and why the invariant and the progress argument survive. The step after the guess does not depend on how the guess was made: the clamps force lo < mid < hi (a guess at or below lo becomes lo + 1, at or above hi becomes hi - 1), and both branches restore pi(lo) < n <= pi(hi) from the evaluation alone. The bound of 54 steps needs only that every mid is strictly inside and that every second step is a bisection, so it holds for each mutant below. The divisor chi - clo stays positive in every one (chi >= n > clo, and the `chi + clo` edit makes it larger), so no division by zero occurs.

1. `*` to `+` in `(n - clo) * (hi - lo)` : the guess is lo plus (n - clo) + w / (chi - clo), up to about 5.8 million more than lo; it may exceed hi, and then the upper clamp repairs it. No wrap (the sum stays below 2^32).
2. `n - clo` to `n + clo`: the product is at most 1.2 * 10^15, inside u64; the quotient may exceed w, and the upper clamp repairs it.
3. `/` to `*`: the 64-bit product can reach about 3 * 10^21 and wraps modulo 2^64 (defined for unsigned types, not flagged by UndefinedBehaviorSanitizer), then is cut to 32 bits; the guess is lo plus an arbitrary value modulo 2^32. Any such value is inside the bracket, at or below lo, or at or above hi, and the clamps repair the last two. Termination does not depend on the guess.
4. `hi - lo` to `hi + lo`: the product is larger by at most a factor of 2; the quotient may exceed w and the upper clamp repairs it.
5. `+` to `-` in `lo + ...`: the guess is lo minus the quotient. If the quotient is above lo the unsigned value wraps to a large number at or above hi and the upper clamp repairs it; otherwise it is at or below lo and the lower clamp repairs it (a lower clamp that is unreachable in the original is reachable here).
6. `chi - clo` to `chi + clo`: the divisor is larger, the quotient smaller, possibly 0, and the lower clamp repairs it.
7. Removal of line 124: mid is initialised on line 122 to lo + floor(w / 2), so every step is a bisection, at most 27 evaluations (argued in the deletion arguments below).
8. Removal of `clo = c` (line 135): clo stays 0, so clo = pi(lo) no longer holds; the weakened invariant 0 = clo <= pi(lo) < n <= pi(hi) = chi applies and is argued in the deletion arguments below.
9. Hand-written bisection-only: as 7.

Contractual cost. The header allows about 30 times 10^8 elementary steps for nth_prime. With at most 54 evaluations and every evaluation at x of at most 99,999,989 (about 10^6 steps for the Lucy method there, an estimate and not a measured step count), the bound still holds with a wide margin for each mutant. Measured time shows only that the suite stays within 1.78 times the paired baseline on Host D. The 1.25 factor is our own classification threshold for sorting passing runs; it is not a correctness boundary.

Paired measurement, our own evidence and not independent verification. This replaces the withdrawn baseline and ratios. All runs: Host D (Intel Xeon 6975P-C, 1 core visible), GCC 11.4, `-std=c++17 -O1 -Wall -Wextra -Wconversion -Wpedantic -Wshadow -fsanitize=address,undefined -fno-sanitize-recover=all` for the tests and each library variant, link with `-fsanitize=address,undefined`, test file md5 73aad0be185cd752ffb60fb91530f295 (compiled once for all runs), unmutated library md5 fe325165bbdcfb6ac0375842231e1947, Catch2 v3.9.1 with no options and no filter (so not `-a`), shell-level process run, wall-clock time of the whole process. Three rounds; in each round the baseline and the nine variants ran one after the other in the order below. Every run exited 0 and printed "All tests passed (106 assertions in 26 test cases)". Ratio is the median of the three elapsed times over the median of the three baseline times (3.864 s).

| variant | elapsed per round (s) | ratio | exit, completion |
|---|---|---|---|
| unmutated baseline | 3.859, 3.864, 3.865 | 1.00 | 0, 26 cases, 106 assertions |
| hand-written bisection only | 4.892, 4.907, 4.942 | 1.27 | 0, 26 cases, 106 assertions |
| removal of line 124 (interpolation assignment) | 4.950, 4.947, 4.920 | 1.28 | 0, 26 cases, 106 assertions |
| removal of `clo = c` (line 135) | 5.291, 5.301, 5.301 | 1.37 | 0, 26 cases, 106 assertions |
| `n + clo` | 5.345, 5.363, 5.347 | 1.38 | 0, 26 cases, 106 assertions |
| `hi + lo` | 5.389, 5.376, 5.369 | 1.39 | 0, 26 cases, 106 assertions |
| `chi + clo` | 5.359, 5.364, 5.362 | 1.39 | 0, 26 cases, 106 assertions |
| product changed to a sum | 5.871, 5.854, 5.849 | 1.52 | 0, 26 cases, 106 assertions |
| product changed to a division | 6.881, 6.886, 6.863 | 1.78 | 0, 26 cases, 106 assertions |
| `lo -` instead of `lo +` | 6.876, 6.902, 6.870 | 1.78 | 0, 26 cases, 106 assertions |

All nine are still at or above 1.25 (lowest 1.27), so no classification changes: nine cost mutants. The 1.25 factor is our own classification threshold, not a correctness boundary. The earlier ratios are withdrawn; two moved slightly (the line 124 removal from 1.26 to 1.28, bisection only from 1.28 to 1.27). The same session also ran two survivors paired against the same baseline, three rounds each: `chi = c` removed (line 132) 4.766, 4.844, 4.829 s, ratio 1.24; the upper-clamp removal (line 126) 4.742, 4.756, 4.731 s, ratio 1.21 (baseline in that pass 3.860, 3.924, 3.907 s). Both stay survivors under our threshold; the `chi = c` removal is close to it.

Value check, a measurement and not a proof: each variant also returned the same value as the unmutated library for all 1,000 sampled values (n = 1..300, the header examples, 5,761,454, 5,761,455 and 986 uniform draws from 1..5,761,455), from an earlier run. The proof is the argument above and the deletion arguments below. A proven-unreachable or proven value-equivalent edit does not need a test written only to kill it, and none is added. Timeouts stay in their own class.

The 42 survivors are retained, not rerun: their solo reruns against the entire final suite (two runs each, all exit 0, all 26 cases completed) ran on the same library and test hashes, which are unchanged. Their timing ratios in the table further below were taken against the withdrawn 3.87 s baseline and are historical and unverified; only the exit-0 records are relied on.

### Deletion edits: exact arguments

Facts about the code (lines 116 to 139 of `core/picount/picount.cpp`): lo = 1, hi = 99999989, clo = 0, chi = kMaxNthN = 5,761,455, interpolate = true initially. Every step: mid is initialised to lo + floor(w / 2) with w = hi - lo >= 2 (line 122); if the flag is set the guess is assigned (line 124) and clamped (lines 125 and 126); the flag toggles; c = pi(mid); c >= n sets hi = mid and chi = c, otherwise lo = mid and clo = c. In every variant the invariant that decides the answer, pi(lo) < n <= pi(hi), is restored by the branch alone, because c is the exact pi(mid): lo only takes values whose count is below n, and hi only values whose count is at least n. At exit hi - lo = 1, so pi(hi - 1) < n <= pi(hi), which means hi is a prime and is the n-th prime. Nothing below changes that.

Edit `clo = c` removed (line 135). clo stays 0. Weakened invariant: lo < hi and 0 = clo <= pi(lo) < n <= pi(hi) = chi (chi is still exact, because `chi = c` is intact, and equals the count at the initial hi). The equality clo = pi(lo) no longer holds. Denominator: chi - clo = chi >= n >= 1, positive. The guess is lo + floor(n * w / chi); the product is at most 5,761,455 * 99,999,988, inside u64, and the quotient is at most w because n <= chi, so the guess is at most hi. It equals hi exactly when n = chi, and then the upper clamp gives hi - 1. It is at most lo when n * w < chi, now reachable, and then the lower clamp gives lo + 1. So after the clamps lo < mid < hi on every interpolation step; bisection steps are unchanged and are inside. Strict progress: the new width is at most w - 1 on every step. Alternation: the flag toggles independently of clo, so a bisection step occurs every second step and the loop ends within 54 steps (27 bisections). Return: as above, hi is the requested prime.

Edit `chi = c` removed (line 132, a survivor). chi stays 5,761,455. Weakened invariant: lo < hi, clo = pi(lo) < n <= pi(hi) <= chi = 5,761,455, where pi(hi) <= chi because pi is monotone and hi <= 99999989. The equality chi = pi(hi) no longer holds. Denominator: chi - clo >= n - clo >= 1, positive. The guess is lo + floor((n - clo) * w / (chi - clo)); the product has the same bound as before; n - clo <= chi - clo, so the guess is at most hi, with equality only if n - clo = chi - clo, that is n = chi = 5,761,455 (upper clamp, hi - 1). The guess is at most lo whenever (n - clo) * w < chi - clo, now reachable because chi - clo can exceed w (for example when the bracket is narrow and chi is stale); the lower clamp gives lo + 1. So lo < mid < hi after the clamps. Progress and alternation: as for the first edit. Return: as above.

Edit line 124 removed (the interpolation assignment, the line becomes an empty statement). The candidate is initialised: mid is declared and initialised on line 122 as lo + floor(w / 2), before the `if (interpolate)` block, so no uninitialised read exists. On an interpolation step the block then holds only the two clamps. mid = lo + floor(w / 2) with w >= 2 satisfies lo < mid < hi, so both clamps are no-ops. The step is therefore a bisection whatever the flag says. clo and chi are still updated but never read, so there is no division at all. Every step halves: the width after k steps is at most ceil(99,999,988 / 2^k), which is 1 at k = 27, so at most 27 evaluations. The hand-written bisection-only mutant (the flag starts false and is forced false) behaves the same: the guess code is never entered.

Survivors (42), each with its argument:

1. isqrt starts and bounds (`lo = 0` to 1, `hi = 65535` to 65534 and 65536, hi to 46340 and 31621, `mid` rounding `+ 1` to `+ 2`, the 32-bit product): the root is only ever needed for 2 <= x <= 10^9, so r is at most 31622, and any hi of 31622 or more gives the same r; hi = 31621 returns 31621 for x in 31622^2..10^9, and sieving by the odd primes up to 31621 gives the same counts because the largest prime at most 31622 is 31607. The rounded mid reaches the same fixed point; the product mid * mid is at most 4,294,836,225 so it fits 32 bits.
2. Array sizes plus one (4 survivors: `small[15812]`, `large[15812]`, `small[5001]`, `large[5001]`): a larger array is not read or written beyond the used index range, so results are the same (the live total stays at most 300,000 bytes). The matching edits that make an array one smaller are killed by AddressSanitizer.
3. Equivalent index and bound edits (`jp = (p - 0) / 2` in each routine, `((2k + 1) p - 0) / 2` in each routine, `lim <= r` in each routine, `top >= r` in each routine, `(2j + 3) / 2` for the initial sum term, the p^2 in 32 bits): p is odd, so (p - 1) / 2 equals p / 2, and (2k + 1) p is odd, so subtracting 1 or 0 before halving gives the same index; at lim = r both branches pick r; at top = r the assignment keeps r; (2j + 3) / 2 equals j + 1 equals (2j + 2) / 2 in integer arithmetic; p is at most 31622 so p^2 at most 999,950,884 fits 32 bits.
4. `if (p2 > x) break;` removed in each routine: p runs only to r = isqrt(x), so p^2 <= x always, and the break is never taken.
5. `lo = 1` to 0, `hi = 99999989` to 99999990, `clo = 0` to 1 in nth_prime: pi(0) = 0 and pi(99999990) = 5,761,455 keep the invariant true, so the answer is the same. A wrong clo only changes the interpolation guess (a cost effect too small to cross the 1.25 limit).
6. The interpolation clamps (5 edits of the lower clamp, 4 edits of the upper clamp including its removal). The lower clamp cannot fire: mid <= lo would need floor((n - clo) * w / (chi - clo)) = 0, that is (n - clo) * w < chi - clo, which with n - clo >= 1 needs w < chi - clo, impossible because chi - clo counts primes among the w integers of (lo, hi]. Every edit of it is therefore equivalent.
   The upper clamp fires exactly when n == chi, which happens as soon as the upper endpoint of the bracket reaches the answer. Its edits keep the answer exact: after a fire, pi(mid) = pi(hi) = chi >= n, so the invariant is restored with hi and chi unchanged, and the next step is a bisection, which still shrinks the bracket; the edit to hi + 1 keeps pi(mid) >= n for the same reason. Value equivalence for the removal was checked by running both variants over 7,003 values of n (n = 1..5000, the thirteen header examples, n = 5,761,454 and 5,761,455, and 2,000 uniform draws from 1..5,761,455): every result was identical.
   The clamp is not redundant for cost. Removing it raises the pi evaluations per call from 1 to 54 for n = 5,761,455, from 19 to 52 for n = 3,000,000, and over the 7,003-value sample from a mean of 15.17 to 20.66, 36 per cent more. Instrumented copies, sanitizer build, 100 repeated calls: 0.083 s against 4.102 s for n = 5,761,455, and 0.879 s against 2.442 s for n = 3,000,000. The suite time does not cross the 1.25 limit for this mutant (paired measurement on Host D: 1.21 times the baseline; the earlier 1.22 against the withdrawn baseline is historical and unverified), because nth_prime is only part of the suite, so it stays in this class. In the 412 totals it is one of the 42 survivors (a generated statement-removal at line 126, not one of the nine cost mutants), even though its cost effect on nth_prime is large; the 1.25 factor is our own classification threshold, not a correctness boundary. Value equivalence is argued above and cross-checked on 7,003 values (a measurement); the cost impact is measured, and no test is added only to kill it.
7. Bisection mid `/ 2` to `/ 1` and `/ 3`, `interpolate = !interpolate` removed, `chi = c` removed (weakened invariant argued in the deletion arguments in the cost mutant part) (hand-written 'interpolation always' included): the result is exact in all of them because the bracket invariant is kept and interpolation steps still shrink the bracket; the bisection guarantee (at most 54 evaluations) is lost for the first three, so these are cost-class changes that the suite does not cross the 1.25 time limit for (6.4 and 5.7 s against 5.4 s, first set, Host C). The worst-case bound is argued in the Method section, not shown by a test.

Solo rerun of every survivor, against the entire final suite. Same revision as the sets above (tests/picount/picount_tests.cpp md5 73aad0be185cd752ffb60fb91530f295, core/picount/picount.cpp md5 fe325165bbdcfb6ac0375842231e1947), same sandbox session and flags, two runs per mutant, Catch2 `-a`. These reruns are our own reported evidence, not independent verification. The unmutated baseline in that session was 3.87 s (median of three), whose host and exit code were not recorded: the ratio column is therefore historical and unverified, and only the exit code 0 and the completed 26 cases of each run are relied on. These runs are retained, not rerun. All 42 passed with exit code 0 and stayed in the survivor class; the ratio column is the median suite time over that baseline, and it stays under the 1.25 cost limit for every one of them, the highest being 1.24.

| edit | historical ratio to the withdrawn 3.87 s baseline (unverified) | outcome |
|---|---|---|
| isqrt product in 32 bits | 1.01 | pass |
| p2 in 32 bits (count) | 1.02 | pass |
| isqrt hi 65535 -> 31621 | 1.01 | pass |
| line 128 statement removed | 0.98 | pass |
| nth clamps both removed | 1.22 | pass |
| isqrt hi 65535 -> 46340 | 1.02 | pass |
| nth interpolation always (no bisection) | 0.98 | pass |
| line 64: std::uint64_t small[5001]; | 1.02 | pass |
| line 118: std::uint32_t clo = 1; | 1.02 | pass |
| line 80: const std::uint32_t imax = lim <= r ? lim : r; | 1.01 | pass |
| line 9: const std::uint32_t mid = lo + (hi - lo + 2) / 2; | 1.01 | pass |
| line 34: const std::uint32_t jp = (p - 0) / 2; | 1.01 | pass |
| line 126: if (mid >= hi) mid = hi + 1; | 1.19 | pass |
| line 7: std::uint32_t hi = 65534; | 1.00 | pass |
| line 84: large[k] -= p * (large[((2u * k + 1u) * p - 0u) / 2u] - sp); | 1.02 | pass |
| line 91: if (top >= r) top = r; | 1.02 | pass |
| line 126: if (mid > hi) mid = hi - 1; | 1.22 | pass |
| line 125 statement removed | 1.01 | pass |
| line 122: std::uint32_t mid = lo + (hi - lo) / 1; | 1.17 | pass |
| line 126: if (mid >= hi) mid = hi - 0; | 1.22 | pass |
| line 6: std::uint32_t lo = 1; | 1.01 | pass |
| line 125: if (mid < lo) mid = lo + 1; | 1.01 | pass |
| line 53: if (top >= r) top = r; | 0.99 | pass |
| line 125: if (mid <= lo) mid = lo + 0; | 1.01 | pass |
| line 40: const std::uint32_t imax = lim <= r ? lim : r; | 1.02 | pass |
| line 7: std::uint32_t hi = 65536; | 1.01 | pass |
| line 126: if (mid >= hi) mid = hi - 2; | 0.98 | pass |
| line 67: const std::uint64_t a = (2ull * j + 3ull) / 2ull;  // (v + ... | 1.01 | pass |
| line 27: std::uint32_t small[15812]; | 1.01 | pass |
| line 125: if (mid <= lo) mid = lo - 1; | 1.02 | pass |
| line 78 statement removed | 1.00 | pass |
| line 65: std::uint64_t large[5001]; | 1.00 | pass |
| line 117: std::uint32_t hi = 99999990u; | 1.01 | pass |
| line 132 statement removed | 1.24 | pass |
| line 122: std::uint32_t mid = lo + (hi - lo) / 3; | 1.04 | pass |
| line 74: const std::uint32_t jp = (p - 0) / 2; | 1.01 | pass |
| line 116: std::uint32_t lo = 0; | 1.01 | pass |
| line 125: if (mid <= lo) mid = lo + 2; | 1.01 | pass |
| line 126 statement removed | 1.22 | pass |
| line 28: std::uint32_t large[15812]; | 1.01 | pass |
| line 43: for (; k <= kmax && (2u * k + 1u) * p <= r; ++k) large[k] -... | 0.99 | pass |
| line 38 statement removed | 1.01 | pass |

## Frozen files (md5)

- core/picount/picount.cpp fe325165bbdcfb6ac0375842231e1947
- tests/picount/picount_tests.cpp 73aad0be185cd752ffb60fb91530f295
- tools/picount_ref.py c7c790e88962da06e90b6c83b217c978

## Not run

CI, MSVC, Clang, Windows, Android, GCC 13 (host has GCC 11.4 only), a release-mode (-O2) local run of the suite, a memory sanitizer run, and a final-head suite run on the Xeon 8259CL reference host (only the earlier revision was run there; the final head was run on our sandbox Hosts A, C and D). The maintainer will measure the published head on his review host. The mutation harness is not committed.
