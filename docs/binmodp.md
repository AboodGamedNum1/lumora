# binmodp: binomial modulo a small prime

Code: `core/binmodp/binmodp.cpp` (contract in `core/binmodp/binmodp.h`). Tests: `tests/binmodp/binmodp_tests.cpp`. Reference: `tools/binmodp_ref.py`. Evidence label: unit tests only. Runs are local (g++ -O1 with AddressSanitizer and UndefinedBehaviorSanitizer), not hardware.

## Method

C(n, k) mod p for any u64 n and k and a prime p from 2 to 2039. Lucas' theorem: multiply C(n_i, k_i) over the base-p digits; 0 as soon as a digit of k exceeds the digit of n; k above n gives 0. Each digit binomial comes from local factorial and inverse-factorial tables (Fermat inverse of (p-1)!). At most 64 digit steps. p is checked by trial division and must be at most 2039, so the tables stay at 2 x 2039 u32. No shift by 64, no 128-bit, no heap.

## Tests

- Exhaustive against Pascal's triangle mod p: every prime up to 2039, n up to 400 for p up to 53, 120 or 60 for larger primes, every k, plus k = n + 1.
- Header examples and huge-n goldens from the Python reference (a different method: exact integer binomials of the digits).
- Structure checks at n = 2^64 - 1 and at powers of p (C(p^j, k) is 0 mod p for 0 < k < p^j).
- Errors: null before modulus, BadModulus for every non-prime or too large p from 0 to 2100 and a few large values, output untouched.

## Mutation check

8 own mutants. Detected: digit comparison, k versus n comparison, trial-division bound, digit loop, p = 1 accepted (timeout class, not a proven kill). Not detected, equivalent: a limit change from 2039 to 2040 (2040 is not prime, so rejected anyway), a no-op edit, and a different exponent for the inverse of (p-1)! that scales every inverse by the same sign, which cancels in the product of two inverses.
