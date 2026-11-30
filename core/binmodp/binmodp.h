// Binomial coefficient C(n, k) modulo a small prime p for ANY u64 n and k, by Lucas' theorem: C(n, k) = product over the base-p digits of C(n_i, k_i) mod p, and the product is 0 as soon as one
// digit k_i exceeds n_i. k above n gives 0. p must be a prime with 2 <= p <= 2039 (the largest prime below 2048); any other p (0, 1, a composite, above 2039) is BadModulus.
// Pure integer: no floating point, no libm, no 128-bit types, no compiler builtins, no recursion, no global state, no heap. Per-call local arrays (at most 2 x 2039 u32) are allowed. A shift by 64 is not
// allowed anywhere. Cost: at most 64 digit steps. Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::binmodp {
enum class BmResult : std::uint8_t { Ok = 0, NullArgument = 1, BadModulus = 2 };
// Check order: a null out pointer gives NullArgument; then a bad p gives BadModulus. Nothing is written to *out on a failure. Never fails otherwise.
// Examples: (n 10, k 3, p 7) = 1 (C = 120); (5, 2, 2) = 0 (C = 10); (0, 0, 2) = 1; (6, 7, 5) = 0 (k above n); (1000, 500, 2039) = 2007; (18446744073709551615, 9223372036854775808, 3) = 0;
// (18446744073709551615, 18446744073709551615, 2) = 1; (4712128852136459333, 4058114217618639728, 3) = 1; (397900185494973936, 19874777453243140, 7) = 1;
// (17987411994110927358, 11049070653954057602, 31) = 2; (13055835522087669495, 5523831025443636375, 1009) = 997; (6544779409611747418, 3333807989887903370, 2039) = 951;
// (5457723940104629591, 2956615776502538938, 1999) = 1960. BadModulus: p = 0, 1, 4, 2041 (= 13 * 157), 2048, 2053 (a prime above 2039), 4294967295.
BmResult binom_mod_prime(std::uint64_t n, std::uint64_t k, std::uint32_t p, std::uint32_t* out);
}  // namespace lumora::binmodp
