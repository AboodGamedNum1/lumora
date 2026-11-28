// Binomial coefficients of u64 arguments modulo a small prime (contract in binmod.h); method and bounds are in docs/binmod.md.
// Lucas: C(n, k) mod p is the product of C(n_i, k_i) mod p over the base-p digits (0 as soon as some k_i is above n_i). Each digit binomial is a short product
// divided by a factorial, by a Fermat inverse. Kummer: the exponent of p in C(n, k) is the number of carries adding k and n - k in base p.
// All intermediate values are below 2 p <= 131042 or are products of two values below p, so below 2^32 (65520 * 65520 = 4292870400 < 4294967296).
// Products are held in u64 anyway.
#include "binmod.h"

namespace lumora::binmod {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;

// p is prime when it lies in [2, kMaxPrime] and has no divisor d with d * d <= p (2, then the odd d; d is at most 257 here, so d * d never overflows).
bool prime_ok(u32 p) {
  if (p < 2u || p > kMaxPrime) return false;
  if (p % 2u == 0u) return p == 2u;
  for (u32 d = 3u; d * d <= p; d += 2u) {
    if (p % d == 0u) return false;
  }
  return true;
}

// a^e mod p by square and multiply, for a < p: at most 16 rounds for e < 2^16.
u64 pow_mod(u64 a, u32 e, u64 p) {
  u64 r = 1u;
  while (e != 0u) {
    if ((e & 1u) != 0u) r = r * a % p;
    a = a * a % p;
    e >>= 1u;
  }
  return r;
}

// C(a, b) mod p for digits a and b with b <= a < p (the caller has already answered 0 when b is above a). With c = min(b, a - b) the coefficient is
// a (a - 1) ... (a - c + 1) / c!; the c factors of the numerator and of c! are all in [1, a] and a < p, so none is divisible by p and c! has an inverse
// (Fermat: c!^(p - 2)). The loop runs c <= a / 2 <= 32760 times; the power takes at most 16 rounds.
u64 digit_binom(u32 a, u32 b, u32 p) {
  const u32 c = (b < a - b) ? b : a - b;
  u64 num = 1u;
  u64 den = 1u;
  for (u32 i = 0u; i < c; ++i) {
    num = num * (a - i) % p;
    den = den * (i + 1u) % p;
  }
  return num * pow_mod(den, p - 2u, p) % p;
}
}  // namespace

BmResult binom_mod(std::uint64_t n, std::uint64_t k, std::uint32_t p, std::uint32_t* out) {
  if (out == nullptr) return BmResult::NullArgument;
  if (!prime_ok(p)) return BmResult::BadPrime;
  u64 r = 1u;
  // Once k is 0 every remaining digit is C(n_i, 0) = 1. If k is above n, n runs out first: its digit 0 is below the then nonzero digit of k.
  while (k != 0u) {
    const u32 nd = static_cast<u32>(n % p);
    const u32 kd = static_cast<u32>(k % p);
    if (kd > nd) {
      r = 0u;
      break;
    }
    r = r * digit_binom(nd, kd, p) % p;
    n /= p;
    k /= p;
  }
  *out = static_cast<u32>(r);
  return BmResult::Ok;
}

BmResult binom_pvaluation(std::uint64_t n, std::uint64_t k, std::uint32_t p, std::uint32_t* out) {
  if (out == nullptr) return BmResult::NullArgument;
  if (!prime_ok(p)) return BmResult::BadPrime;
  if (k > n) return BmResult::ZeroBinomial;
  u64 m = n - k;
  u32 carry = 0u;
  u32 count = 0u;
  // The loop runs while k, m or a carry into the next digit is left, so the carry out of the top digit is counted.
  while (k != 0u || m != 0u || carry != 0u) {
    const u32 s = static_cast<u32>(k % p) + static_cast<u32>(m % p) + carry;
    carry = (s >= p) ? 1u : 0u;
    count += carry;
    k /= p;
    m /= p;
  }
  *out = count;
  return BmResult::Ok;
}
}  // namespace lumora::binmod
