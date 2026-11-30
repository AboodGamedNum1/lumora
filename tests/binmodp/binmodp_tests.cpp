// Tests for core/binmodp. Oracles: Pascal's triangle mod p (exhaustive for n up to 400, every prime up to 2039 for n up to 60 and a spread of primes beyond), and exact goldens from a Python
// model (exact integer binomials of the base-p digits). Neither shares code with the library.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

#include "binmodp.h"

using namespace lumora::binmodp;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

namespace {
bool is_prime(u32 p) {
  if (p < 2u) return false;
  for (u32 d = 2u; d * d <= p; ++d) {
    if (p % d == 0u) return false;
  }
  return true;
}
std::vector<std::vector<u32>> pascal_mod(u32 nmax, u32 p) {
  std::vector<std::vector<u32>> t(nmax + 1u);
  for (u32 n = 0; n <= nmax; ++n) {
    t[n].assign(n + 1u, 1u % p);
    for (u32 k = 1; k < n; ++k) t[n][k] = (t[n - 1u][k - 1u] + t[n - 1u][k]) % p;
  }
  return t;
}
u32 call(u64 n, u64 k, u32 p) {
  u32 v = 0xDEADu;
  REQUIRE(binom_mod_prime(n, k, p, &v) == BmResult::Ok);
  return v;
}
}  // namespace

TEST_CASE("binmodp: header examples", "[binmodp]") {
  struct E { u64 n, k; u32 p, v; };
  const E ex[] = {{10, 3, 7, 1}, {5, 2, 2, 0}, {0, 0, 2, 1}, {6, 7, 5, 0}, {1000, 500, 2039, 2007}, {18446744073709551615ull, 9223372036854775808ull, 3, 0},
                  {18446744073709551615ull, 18446744073709551615ull, 2, 1}, {4712128852136459333ull, 4058114217618639728ull, 3, 1}, {397900185494973936ull, 19874777453243140ull, 7, 1},
                  {17987411994110927358ull, 11049070653954057602ull, 31, 2}, {13055835522087669495ull, 5523831025443636375ull, 1009, 997},
                  {6544779409611747418ull, 3333807989887903370ull, 2039, 951}, {5457723940104629591ull, 2956615776502538938ull, 1999, 1960}};
  for (const E& e : ex) CHECK(call(e.n, e.k, e.p) == e.v);
}

TEST_CASE("binmodp: exhaustive against Pascal mod p", "[binmodp]") {
  for (u32 p = 2; p <= 2039u; ++p) {
    if (!is_prime(p)) continue;
    const u32 nmax = p <= 53u ? 400u : (p % 97u == 1u || p > 2000u ? 120u : 60u);
    const auto t = pascal_mod(nmax, p);
    for (u32 n = 0; n <= nmax; ++n) {
      for (u32 k = 0; k <= n; ++k) {
        REQUIRE(call(n, k, p) == t[n][k]);
      }
      REQUIRE(call(n, n + 1u, p) == 0u);
    }
  }
}

TEST_CASE("binmodp: structure checks at huge n", "[binmodp]") {
  for (u32 p : {2u, 3u, 5u, 1009u, 2039u}) {
    const u64 mx = ~u64{0};
    CHECK(call(mx, 0, p) == 1u);
    CHECK(call(mx, mx, p) == 1u);
    CHECK(call(mx, 1, p) == static_cast<u32>(mx % p));
    CHECK(call(mx, mx - 1u, p) == static_cast<u32>(mx % p));
    CHECK(call(mx, 2, p) == call(mx, mx - 2u, p));
    CHECK(call(mx - 1u, mx, p) == 0u);
  }
  // p^j boundaries: C(p^j, k) is 0 mod p for 0 < k < p^j
  for (u32 p : {2u, 3u, 7u}) {
    u64 q = p;
    for (int j = 1; j < 30 && q < (u64{1} << 62) / p; ++j, q *= p) {
      CHECK(call(q, 1, p) == 0u);
      CHECK(call(q, q / p, p) == 0u);
      CHECK(call(q, 0, p) == 1u);
      CHECK(call(q, q, p) == 1u);
      CHECK(call(q - 1u, q / 2u, p) == call(q - 1u, q - 1u - q / 2u, p));
    }
  }
}

TEST_CASE("binmodp: errors", "[binmodp]") {
  u32 v = 77;
  CHECK(binom_mod_prime(1, 1, 2, nullptr) == BmResult::NullArgument);
  CHECK(binom_mod_prime(1, 1, 4, nullptr) == BmResult::NullArgument);
  for (u32 p : {0u, 1u, 4u, 9u, 2041u, 2048u, 2053u, 4294967295u, 2040u, 2047u}) {
    CHECK(binom_mod_prime(5, 2, p, &v) == BmResult::BadModulus);
    CHECK(v == 77u);
  }
  for (u32 p = 0; p <= 2100u; ++p) {
    const bool ok = is_prime(p) && p <= 2039u;
    CHECK((binom_mod_prime(3, 1, p, &v) == BmResult::Ok) == ok);
  }
}
