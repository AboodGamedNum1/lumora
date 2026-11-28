# binmod: binomials modulo a small prime

Code: `core/binmod/binmod.cpp` (contract in `core/binmod/binmod.h`). Tests: `tests/binmod/binmod_tests.cpp`. Reference: `tools/binmod_ref.py`. Evidence label: unit tests only.

## Rule

- `binom_mod(n, k, p, out)` gives C(n, k) mod p for u64 n and k and a prime p from 2 to 65521. `binom_pvaluation` gives the exponent of p in C(n, k). Both return `BmResult`.
- Check order for both: a null `out` is NullArgument; then p below 2, above 65521 or not prime is BadPrime; then (valuation only) k above n is ZeroBinomial. Nothing is written to `*out` on a failure. For k above n, `binom_mod` is Ok with 0 (confirmed by the maintainer).
- Pure integer. No heap, recursion, mutable statics, arrays, tables, 128-bit types, builtins or intrinsics in the implementation.

## Method

- Prime check. p below 2 or above 65521 is rejected; 2 is accepted; other even p is rejected; for odd p the odd d from 3 while d * d <= p are tried. At most 127 trial divisions (p = 65521: d runs over 3, 5, ..., 255). d * d is at most 257 * 257, so it never overflows u32.
- `binom_mod` (Lucas). Loop while k is not 0: take the digits nd = n mod p and kd = k mod p; if kd > nd the result is 0 and the loop stops; otherwise multiply the result by C(nd, kd) mod p and divide n and k by p. Once k is 0 the remaining digits are C(n_i, 0) = 1. If k is above n, n runs out first and its digit 0 is below the then nonzero digit of k, so no special case is needed. At most 64 passes (p = 2) and at most 5 passes for p = 65521: 65521^4 = 18429861372428076481 < 2^64 = 18446744073709551616 < 65521^5, so a u64 has at most five base-65521 digits (the fifth is 0 or 1).
- Digit binomial C(a, b), b <= a < p. With c = min(b, a - b) the value is a (a - 1) ... (a - c + 1) / c!. All c factors of the numerator and of c! are in [1, a] and a < p, so none is divisible by p and c! is invertible; the inverse is c!^(p - 2) (Fermat) by square and multiply, at most 16 rounds for p - 2 < 2^16. The product loop runs c <= a / 2 <= 32760 times. (The caller never passes b > a. If it did, the numerator would contain the factor a - a = 0 and the answer would be 0, which is also the right value; see the survivor `m_cmp5`.)
- Products stay below 2^32: every factor is below p <= 65521, and 65520 * 65520 = 4292870400 < 4294967296 = 2^32. This holds for num * (a - i), den * (i + 1), r * a and a * a in the power, and for the Lucas accumulator times a digit result. The code still holds products in u64.
- `binom_pvaluation` (Kummer). m = n - k (k <= n is checked first). Loop while k, m or a carry is left: s = (k mod p) + (m mod p) + carry (at most 2 p - 1 = 131041); carry = s >= p; count += carry. The count is the number of carries adding k and n - k in base p, the exponent of p in C(n, k). At most 65 passes (p = 2: 64 digits plus the carry-only pass; the carry out of the top digit is counted when it is produced). The count is at most 63 because k + m = n < 2^64.
- Worst cost of one call, p = 65521: `binom_mod` with n = 65521^4 - 1 (four digits, each 65520) and k = 32760 (1 + p + p^2 + p^3) (each digit 32760) runs the product loop 4 * 32760 = 131040 times plus four powers. Measured locally: 0.75 ms per call (gcc 11.4.0, -O1, with and without ASan + UBSan, one core, a timing harness outside the repository, 100 calls); `binom_pvaluation` on the same input 0.22 microseconds per call. The prime check for p = 65521 is 127 trial divisions.

## Proofs

- Lucas' theorem and Kummer's theorem are used as stated in the header; the library does not prove them. The tests check the results against methods that do not use them (exact binomials, Pascal's rule, Legendre's digit-sum formula, closed forms).
- Check on the claim that C(a, b) with b <= a < p is the product over its inverse factorial: the numerator is a! / (a - c)! and the denominator is c!; a < p means no factor in either is a multiple of p; the equality is the identity C(a, c) = a! / ((a - c)! c!) and C(a, b) = C(a, a - b).

## Tests

Expected values come from the header examples, from FNV-1a 64-bit digests made by `tools/binmod_ref.py` (Python standard library only, no code shared with the library), and from test-only oracles of a different method than the library.

**The reference** returns, for each (n, k, p), the mod value and the exponent. For C(n, k') with k' = min(k, n - k): when k' * bitlen(n) <= 20000 (the coefficient has at most about 20000 bits) it uses the exact big integer `math.comb`, reduced mod p, and the exponent by repeated exact division. Otherwise it uses Lucas with digits taken from the most significant end (the library goes from the least significant end) and each digit binomial from a factorial table with inverse factorials (the library uses a short product and a Fermat inverse; the only shared idea is Lucas itself), and the exponent by Legendre's digit-sum formula (s(k) + s(n - k) - s(n)) / (p - 1) (the library counts carries, Kummer's form). The `check` command cross-checks exact against Lucas/Legendre on 1491 random pairs at exact size (0 mismatches), on 300 larger coefficients with k up to 3000 (up to about 190000 bits; 0 mismatches), and Pascal's rule on 2871 large pairs; `header` checks the header examples. Digest: fold(h, w) = (h ^ w) * 0x100000001b3 mod 2^64 from 0xcbf29ce484222325; one call is the word mv | mc << 20 | vv << 24 | vc << 32 (codes 0 Ok, 3 ZeroBinomial; value 0 when the code is not Ok); the sets G6b, G6c, G7, G7x and G8 fold n, k and p first.

**Oracles in the test** (a different method than the library): (A) exact u64 Pascal rows for n <= 67 (C(67, 33) = 14226520737620288370 < 2^64) with the exponent by exact division; (B) Pascal's rule mod p row by row; (C) Legendre's digit sums for the exponent; (D) p = 2 by bit tests (C(n, k) is odd iff k & ~n = 0; exponent = popcount(k) + popcount(n - k) - popcount(n)); (E) closed forms: C(p^m - 1, k) = (-1)^s(k) mod p with exponent 0, and for 0 < k < p^m the exponent of p in C(p^m, k) is m - v_p(k) (mod 0, and 1 for k = 0 or k = p^m); plus Lucas with a Pascal digit table for p <= 7 (no inverse involved), and Pascal's rule on large inputs (C(n, k) = C(n - 1, k - 1) + C(n - 1, k) mod p, three library calls).

Sets (G1 header examples with all BadPrime examples, G2 prime check, G3 check-order matrix, G9 invariants are in the cases below; the counts are from the reference and the test asserts them). Each call below is one `binom_mod` and one `binom_pvaluation`; ZeroBinomial is the number of k above n:

| set | what | calls | ZeroBinomial | exponent Ok | nonzero mod | largest exponent | digest |
| --- | --- | --- | --- | --- | --- | --- | --- |
| G4 | every prime (6542) x n = 0..67 x k = 0..n+2 | 16237244 | 889712 | 15347532 | 15331198 | 6 | `0x46112CEB5F66287A` |
| G5 | 62 primes below 300 with n <= 1200, and 307, 1009, 4093, 32749, 40009, 65519, 65521 with n <= 400; k = 0..n+1 | 45393138 | 77269 | 45315869 | 22861525 | 10 | `0xEBF042FD8CD0D7AF` |
| G6a | p = 2, all n, k in 0..2047 | 4194304 | 2096128 | 2098176 | 177147 | 10 | `0xBA22B1CCE3289A52` |
| G6b | p = 2, 3, 5, 7 x 196 structured values squared | 153664 | 76440 | 77224 | 13249 | 63 | `0x385E22BE06A129EA` |
| G6c | p = 2, 3, 5, 7 x 20000 seeded pairs | 80000 | 19942 | 60058 | 8654 | 48 | `0x359E39E48DC8586F` |
| G7 | 67 primes, powers of p, neighbours, k families (2358 n values) | 86212 | 4710 | 81502 | 31784 | 63 | `0x34D64EA8695C8005` |
| G7x | 23 primes, n = p^m - 1 and p^m, 400 seeded k each (707 n values) | 282800 | 2756 | 280044 | 141435 | 63 | `0x446E0C9639A0565C` |
| G8a | 60000 seeded triples, prime from the 448-prime pool | 60000 | 15044 | 44956 | 24980 | 35 | `0x07EBC7A8A587899E` |
| G8b | 20000 seeded triples, k <= 3000 | 20000 | 0 | 20000 | 16708 | 13 | `0xD95DB9E46A6BC130` |
| G8c | 20000 seeded triples, n - k <= 3000 | 20000 | 0 | 20000 | 16726 | 15 | `0x73C078479827231D` |
| G8d | structured pairs, p = 2, 3, 5, 7, 13, 251, 1009 | 268912 | 133770 | 135142 | 31702 | 63 | `0xBC8BEC580123431C` |
| G8e | digit boundaries t p^a +-1 for ten primes | 102027 | 323 | 101704 | 37075 | 63 | `0x6590E80FDA051729` |

- G1: the nine header examples (mod and exponent), (5, 7, 11), the four BadPrime examples, (n, 0, p) and (n, n, p).
- G2: p from 0 to 70000 exhaustively against a sieve (6542 primes up to 65521, digest of the sieve list checked), 200000 seeded p above 70000 (half in 70001 .. 2^32 - 1, half in 70001 .. 2^20), and 0xFFFFFFFF, 0xFFFFFFFE, 0x80000000, 65536: all BadPrime for both functions.
- G3: null out against valid, bad and 65537 primes and against k above n (NullArgument first); bad prime before k above n; k above n for a valid p; (2^64 - 1, 2^64 - 1, 5). A guard cell next to each output is checked, and `*out` untouched on every failure.
- G4 oracle A, G5 oracles B and C, G6a oracle D, G6b and G6c Lucas-with-Pascal-digits plus Legendre (and D for p = 2), G7 Legendre plus Pascal's rule plus k = 0 and k = n give 1, G7x oracle E, G8d and G8e Legendre, G8a to G8c digests.
- G7 (maintainer ruling): the 62 primes below 300 and 997, 4093, 32749, 65519, 65521 (67). For each prime, n in p^a - 1, p^a, p^a + 1 for every a with p^a below 2^64 (those that fit), and for p = 2 and 3 also 2^64 - 1 and 2^64 - 2; duplicate n values are removed (2358 distinct n in all). For each n the distinct k in 0, 1, n, n - 1, p^b - 1, p^b, p^b + 1, n - p^b for every p^b up to n, plus n + 1 (when it fits) and u64 max (the invalid k for the mod API; the exponent API is called on them too and gives ZeroBinomial). Values that do not fit u64 are dropped. 86212 calls.
- G7x (an extra I added to the ruling, kept as agreed with Main): the 23 primes 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 251, 1009, 4093, 32749, 65519, 65521; for m from 1: n = p^m - 1 for every p^m <= 2^64 (354 values of n; for p = 2 this includes 2^64 - 1) and n = p^m for every p^m <= 2^64 - 1 (353 values; for p = 2 up to m = 63); 400 seeded k per n drawn from [0, n + 2] (clamped to the full u64 range when n is within 2 of 2^64 - 1). 707 n values, 282800 calls.
- G8: (a) 60000 seeded triples with p from a pool of 448 primes (the 62 primes below 300, every 17th prime from the sieve, and 997, 4093, 32749, 65519, 65521); (b) 20000 with k <= 3000; (c) 20000 with n - k <= 3000; (d) every pair of the 196 structured values (0..3, 2^i - 1, 2^i, 2^i + 1, 2^64 - 1, six bit patterns) for p = 2, 3, 5, 7, 13, 251, 1009; (e) digit boundaries t p^a - 1, t p^a, t p^a + 1 for t in 1, 2, p - 1 and ten primes, with k near n / 2 and near p^b. The pool is a deviation from "any prime": the reference builds factorial tables per prime, which is too slow for all 6542 primes (the primes 2 to 65521 are covered fully by G4, and sparsely by G5).
- G9: symmetry C(n, k) = C(n, n - k), mod is 0 exactly when the exponent is positive, exponent at most 64, and Pascal's rule, on all of G6c and on the first 4000 triples of G8a.
- The seeded draws use splitmix at fixed stream positions (see the test and the reference; both are written out in full, the digests include n, k and p).

Local runtimes (gcc 11.4.0, `-O1`, ASan + UBSan, one core; base 1393ba3; 16 test cases and 77 assertions; whole binary about 18 s to 21 s; every case under 10 s):
- 7.878 s: G5: Pascal's rule mod p and Legendre
- 6.692 s: G4: every prime, n <= 67, k <= n + 2, against exact u64 Pascal rows
- 1.107 s: G7x: 400 seeded k for n = p^m - 1 and n = p^m, against closed forms
- 0.685 s: G8a: 60000 seeded triples with a prime from the pool
- 0.398 s: G6a: p = 2, all n and k below 2^11, against bit tests
- 0.157 s: G9: invariants on the first 4000 G8a triples
- 0.126 s: G8c: 20000 seeded triples with n - k <= 3000
- 0.120 s: G8b: 20000 seeded triples with k <= 3000
- 0.098 s: G8e: digit boundaries t p^a +- 1 for ten primes
- 0.098 s: G6b: p = 2, 3, 5, 7 on structured u64 pairs
- 0.091 s: G8d: structured pairs for p = 2, 3, 5, 7, 13, 251, 1009
- 0.089 s: G7: powers of p, their neighbours and the k families
- 0.079 s: G6c: p = 2, 3, 5, 7 on seeded u64 pairs, with invariants
- 0.007 s: G2: the prime check against a sieve
- 0.000 s: G3: the check order
- 0.000 s: G1: the header examples

The result checks are collected in counters, so a loop over millions of calls is one assertion. There are no timing assertions.

The reference commands, all run: `header` (under 1 s), `check` (under 1 minute) and `emit` (about 9 minutes, the longest sets are G4, G5 and G8).

## Mutation testing

340 real source mutants of `binmod.cpp` (prime check constants and order, power, digit binomial, Lucas loop and digit order, early zero, accumulate, carry, count, loop conditions, type shortcuts, check order and codes), each run against the whole final test file (md5 of `binmod.cpp` dcf90e9bfb23b808b92d91abeef949b9, `binmod_tests.cpp` c3a0b24fde0f394490a67d85f64fcf41, `binmod_ref.py` 9f8c1e0ec2a9f6e4a27af9f7ef8eb611), first pass one at a time (single core). The limit was 60 s for the first 100 mutants and 30 s for the other 240 (the whole suite takes about 18 s; the limit changed because timeouts dominated the run; no mutant was classified differently by it).

- 255 killed by a failed assertion and 2 by an abnormal end (the null output write in `m_null` and `v_null`).
- 31 hit the limit. A timeout is not a kill. Each was rerun with a trip counter in every loop (abort at 300000 passes of one loop instance; the real loops never pass 32760): 21 stopped at the counter (step-limited, non-termination not proven; a digit or a value that stops shrinking, a prime check that accepts p = 0 or 1, a shift by 0): `p_min1`, `p_nolo`, `p_norange`, `w_sh1`, `w_sh4`, `d_c12`, `d_c14`, `d_loop3`, `m_zero3`, `m_kdiv`, `m_kdiv4`, `m_primec2`, `v_carry2`, `v_carry3`, `v_carry7`, `v_carry8`, `v_loop8`, `v_kdiv`, `v_mdiv`, `v_kdiv4`, `v_mdiv4`. The other 10 are cost mutants or slow-to-pass mutants and were run alone with a longer limit (below).
- 52 survived the first pass; each also survived alone (the same suite, run again on its own, limit 40 s). Of these 52, 44 have an equivalence argument below and 8 are cost-only (`d_c0`, `d_c1`, `d_c2`, `d_c6`, `d_c7`, `d_c8`, `d_loop6`, `cm_nosym`); see the final accounting. Of the 10 reruns after the timeout, 5 passed alone (3 cost-only and 2 equivalent: `m_cmp5`, `m_zero7`; `cm_antisym` 36.8 s, `cm_digit_loop2` 37.9 s, `cm_dig_fact` 38.2 s, `m_cmp5` 38.8 s, `m_zero7` 40.1 s; limit 50 s) and 5 did not finish (`p_dd5` in 100 s; `p_dd10`, `cm_pow_naive`, `cm_trial_p` and `cm_pow_twice` in 50 s).
- Final accounting, each mutant in exactly one class: 257 killed (255 by a failed assertion, 2 by an abnormal end) + 21 step-limited + 46 passed the whole suite with an equivalence argument + 11 passed the whole suite as cost-only regressions + 5 did not finish = 340. The 57 that passed are the 52 first-pass survivors (each also alone) plus 5 first-pass timeouts that passed on a longer rerun (`cm_antisym`, `cm_digit_loop2`, `cm_dig_fact`, `m_cmp5`, `m_zero7`); no name is in both sets. The 5 that did not finish are separate from every passed mutant, cost or not.
- Cost-only class (11 mutants; the result is always right, the call is slower; they are argued as cost, not as equivalent; exact mutation and observed alone runtime of the whole suite, baseline 18.2 s): `c = b`, no min symmetry (`d_c0`, `d_c7`, `cm_nosym`) 27.8, 27.9 and 27.9 s; the product loop bound `i < b` (`d_loop6`) 27.9 s; `c = a - b` (`d_c1`, `d_c8`) 27.1 and 27.2 s; `c = max(b, a - b)` (`d_c2`, `d_c6`, `cm_antisym`) 36.8 s each; 64 extra no-op multiplications per digit (`cm_digit_loop2`) 37.9 s; product loop to `a` instead of `c` (`cm_dig_fact`) 38.2 s.
- Did not finish (5, their own class; limit 50 s, 100 s for the first): trial division up to p - 1 with `d < p` (`p_dd5`), the same with odd d (`cm_trial_p`), trial division up to p / 2 (`p_dd10`), the Fermat power as p - 2 multiplications (`cm_pow_naive`) and 2000 extra powers per digit (`cm_pow_twice`). The test suite asserts no time, so the cost-only mutants pass: that is a cost question for review, not an equivalence claim.
- Equivalent mutants that are also slower (4; they are in the equivalent list below with their slowdown, and not in the cost-only class): `p_step0` 23.0 s, `cm_trial_all` 23.1 s, `m_cmp5` 38.8 s, `m_zero7` 40.1 s. The other 42 equivalent mutants ran at about the baseline (18 to 19 s).
- Source, test and reference files as mutated and as committed (full md5): `core/binmod/binmod.cpp` dcf90e9bfb23b808b92d91abeef949b9, `tests/binmod/binmod_tests.cpp` c3a0b24fde0f394490a67d85f64fcf41, `tools/binmod_ref.py` 9f8c1e0ec2a9f6e4a27af9f7ef8eb611.

Survivors that are equivalent (value-identical), with the argument:

- `p_max0`, `p_max3`, `p_max4`, `p_max7` (the bound 65536, 65522, 65535, 65536 instead of 65521): 65522 to 65536 are all composite (65521 is the largest prime below 2^16) and the trial division rejects each, so the bound 65521 versus 65536 changes nothing for p up to 65536; 65537 is rejected by every one of these bounds and by the library (tested). The mutants `p > 65537` and `p >= kMaxPrime`, `p > 65520` are killed.
- `p_even4` (`p <= 2` instead of `p == 2` for even p): p is at least 2 there.
- `p_dd1`, `p_dd2`, `p_dd9` (`d * d <= p + 1`, `p + 2`, `< p + 1`), `p_ret3` (`return p == d`), `p_step0` (`d += 1`, slower: 23.0 s) and `cm_trial_all` (every d from 2 with `d += 1`, slower: 23.1 s): for odd p, d * d = p + 1 is impossible (d is odd, d^2 - 1 is even), a divisor d of a prime p with d * d <= p + 2 is 1 or p and p * p <= p + 2 only for p <= 2, and even d never divide odd p.
- `d_c3`, `d_c13` (`<=` instead of `<`, `2 b < a` as the test): they differ from min only at ties, where both choices give the same c; `d_c10`, `d_c11` (`b < a / 2`, `b <= a / 2` as the test) give a - b or b, both valid and within one step of the minimum.
- `d_den5` (den times (c - i)): the product of (c - i) for i < c is c!.
- `d_ret7` (no `% p` on the digit result): the caller reduces the product mod p, and r * digit is below p^3 < 2^48.
- `m_loop0` (loop also while n is not 0): the extra digits have kd = 0 and C(nd, 0) = 1. `m_loop5` (stop when k = n): the remaining digits are C(a, a) = 1.
- `m_cmp1` (`kd > nd + 1`) and `m_cmp5` (`kd == nd + 1`, slower: 38.8 s because the digit loop runs for digits that the shortcut would stop at): for kd above nd the digit binomial still returns 0, because its numerator is the product of a - i for i < b and contains the factor a - a = 0 (the u32 wrap of a - i for i above a happens after the product is 0). The early exit `kd > nd` is only a shortcut. `m_zero6`, `m_zero7` (keep scanning with r = 0; `m_zero7` is slower, 40.1 s): r stays 0.
- `m_dig7` (a syntactic no-op), `m_acc4` (C(nd, nd - kd) = C(nd, kd)), `m_acc9` (r = 1 makes r * digit equal digit), `m_order` (nd and kd are computed before the divisions), `m_sym`, `m_sym2` and `v_sym` (C(n, k) = C(n, n - k); the exponent is symmetric in k and n - k).
- `v_carry9` (`s > p - 1`), `v_carry10` (`s / p`, with s below 2 p), `v_carry13` (clears the carry only when k and m are both 0 and s = p; there s is at most 1), `v_count2`, `v_count5` (the same value as carry), `v_count4` (fires only in the carry-only pass, where the carry is already 0), `v_count9` (count at most 63), `v_out3`, `v_out4`, `v_out6` (count below 64), `v_s3` (k and m swapped in a symmetric sum).
- `v_loop0` (no carry term in the loop condition): a carry out of the top digit is counted when it is produced, and the carry-only pass has s = 1, below p. `v_loop4`, `v_loop5` (no m, respectively no k, term): once one operand is 0 only a chain of carries through digits p - 1 can go on, and the carry term keeps the loop alive for it; no new chain starts. `v_loop6` (`count < 64`): count is at most 63. `v_loop9` (`k + m != 0`): k + m = n does not overflow.

The mutation script is a local, resumable program outside the repository (the mutation text is as in this list). Each pass ran serially: the box has one core.

## Not run

Other builds than the local gcc 11.4 ASan + UBSan, MSVC, Clang, Windows, Android, any timing assertion, and a mutant run on shuffled case order. G8 uses a prime pool of 448 primes (not all 6542). The k = n + 1 and u64-max invalid values are in G7 only; G4 and G5 cover k up to n + 2 and n + 1. The reference uses exact binomials only up to about 20000 bits, and for the larger coefficients agrees with them only through the `check` cross-check on 300 samples (an exact binomial of about 190000 bits was computed for those). The mutant pass limits changed once (60 s then 30 s). The worst-case call time is a measurement on one machine.
