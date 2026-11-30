// Prime counting without a sieve of size x: the number of primes up to x, the sum of the primes up to x, and the n-th prime. The counts must come from a sublinear method (for example the Lucy_Hedgehog
// recurrence over the O(sqrt(x)) distinct values floor(x / i), or Meissel-Lehmer); a sieve of x bytes or bits, a loop over all integers up to x, trial division of every integer, and a precomputed
// table of results are not acceptable. A sieve up to sqrt(x) is fine. Limits: pi_count takes x up to 1,000,000,000 (u32); prime_sum takes x up to 100,000,000 (the sum 279209790387276 fits a u64 with
// room, and the intermediate x (x + 1) / 2 never wraps); nth_prime takes n from 1 to 5,761,455 (the 5,761,455-th prime is 99,999,989, the largest prime below 10^8). Larger arguments are BadArgument.
// Pure integer: no floating point, no libm (no sqrt from <cmath>: take integer square roots by integer arithmetic), no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no
// allocation, no recursion, no global state, no static or constexpr tables (a per-call local array is allowed, at most 300000 bytes in total). A shift by 64 or more is not allowed anywhere.
// Cost: at most about 10^8 elementary steps for one pi_count or prime_sum call (x^(3/4) is about 5.6 million at 10^9 for the Lucy method) and about 30 times that for nth_prime (a search on pi_count);
// the whole test suite must finish within 40 seconds on the sanitizer build, 10 seconds per case. Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::picount {
constexpr std::uint32_t kMaxPiX = 1000000000u;
constexpr std::uint32_t kMaxSumX = 100000000u;
constexpr std::uint32_t kMaxNthN = 5761455u;
enum class PcResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2 };
// Check order for every function: a null output pointer gives NullArgument; then an argument above its limit (or n = 0 for nth_prime) gives BadArgument. Nothing is written to *out on a failure. x = 0
// and x = 1 are valid (no primes).
//
// pi_count: *out = the number of primes p with p <= x. Examples: x 0 gives 0; 1 gives 0; 2 gives 1; 3 gives 2; 4 gives 2; 10 gives 4; 100 gives 25; 1000 gives 168; 9999 gives 1229; 10000 gives 1229;
// 31622 gives 3401; 65536 gives 6542; 99999 gives 9592; 1000000 gives 78498; 12345678 gives 809227; 99999999 gives 5761455; 100000000 gives 5761455; 123456789 gives 7027260; 500000000 gives
// 26355867; 777777777 gives 40061056; 999999937 gives 50847534 (999999937 is the largest prime below 10^9); 999999999 gives 50847534; 1000000000 gives 50847534. x = 1000000001 and x = 4294967295
// are BadArgument.
PcResult pi_count(std::uint32_t x, std::uint64_t* out);
// prime_sum: *out = the sum of the primes p <= x. Examples: x 0 gives 0; 1 gives 0; 2 gives 2; 3 gives 5; 10 gives 17; 100 gives 1060; 1000 gives 76127; 9999 gives 5736396; 31622 gives 50481978;
// 65536 gives 202288087; 99999 gives 454396537; 1000000 gives 37550402023; 12345678 gives 4819033002832; 99999999 gives 279209790387276; 100000000 gives 279209790387276. x = 100000001 and
// x = 1000000000 are BadArgument.
PcResult prime_sum(std::uint32_t x, std::uint64_t* out);
// nth_prime: *out = the n-th prime (the first is 2). Examples: n 1 gives 2; 2 gives 3; 4 gives 7; 25 gives 97; 168 gives 997; 1229 gives 9973; 9592 gives 99991; 78498 gives 999983; 664579 gives
// 9999991; 1000000 gives 15485863; 3000000 gives 49979687; 5761454 gives 99999971; 5761455 gives 99999989. n = 0 and n = 5761456 are BadArgument.
PcResult nth_prime(std::uint32_t n, std::uint32_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::picount
