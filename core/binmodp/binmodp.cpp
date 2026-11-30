// Lucas' theorem binomial modulo a small prime (contract in binmodp.h, notes in docs/binmodp.md). Per digit: C(a, b) = a! / (b! (a - b)!) from a factorial table and its inverse table, both local.
#include "binmodp.h"
namespace lumora::binmodp {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
bool prime_ok(u32 p) {
  if (p < 2u || p > 2039u) return false;
  for (u32 d = 2u; d * d <= p; ++d) {
    if (p % d == 0u) return false;
  }
  return true;
}
u32 powmod(u32 b, u32 e, u32 p) {
  u64 r = 1u, x = b % p;
  while (e != 0u) {
    if ((e & 1u) != 0u) r = r * x % p;
    x = x * x % p;
    e >>= 1;
  }
  return static_cast<u32>(r);
}
}  // namespace
BmResult binom_mod_prime(std::uint64_t n, std::uint64_t k, std::uint32_t p, std::uint32_t* out) {
  if (out == nullptr) return BmResult::NullArgument;
  if (!prime_ok(p)) return BmResult::BadModulus;
  if (k > n) {
    *out = 0u;
    return BmResult::Ok;
  }
  u32 fact[2039];
  u32 inv[2039];
  fact[0] = 1u;
  for (u32 i = 1u; i < p; ++i) fact[i] = static_cast<u32>(static_cast<u64>(fact[i - 1u]) * i % p);
  inv[p - 1u] = powmod(fact[p - 1u], p - 2u, p);
  for (u32 i = p - 1u; i >= 1u; --i) inv[i - 1u] = static_cast<u32>(static_cast<u64>(inv[i]) * i % p);
  u64 r = 1u;
  while (n != 0u || k != 0u) {
    const u32 a = static_cast<u32>(n % p);
    const u32 b = static_cast<u32>(k % p);
    if (b > a) {
      *out = 0u;
      return BmResult::Ok;
    }
    r = r * fact[a] % p * inv[b] % p * inv[a - b] % p;
    n /= p;
    k /= p;
  }
  *out = static_cast<u32>(r);
  return BmResult::Ok;
}
}  // namespace lumora::binmodp
